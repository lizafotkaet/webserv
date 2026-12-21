"""Shared fixtures. Each test owns a temporary server and disposable website."""
import contextlib
import http.client
import os
from pathlib import Path
import re
import signal
import socket
import subprocess
import tempfile
import time

ROOT = Path(__file__).resolve().parents[1]
BINARY = Path(os.environ.get("WEBSERV_TEST_BINARY", ROOT / "webserv"))


def free_port():
    with socket.socket() as sock:
        sock.bind(("127.0.0.1", 0))
        return sock.getsockname()[1]


def request(port, path="/", method="GET", body=None, headers=None, timeout=10):
    conn = http.client.HTTPConnection("127.0.0.1", port, timeout=timeout)
    try:
        conn.request(method, path, body, headers or {}, encode_chunked=hasattr(body, "__next__"))
        response = conn.getresponse()
        return response.status, response.headers, response.read()
    finally:
        conn.close()


def raw(port, data):
    with socket.create_connection(("127.0.0.1", port), timeout=5) as conn:
        conn.sendall(data)
        with conn.makefile("rb") as stream:
            return int(stream.readline().split()[1])


def wait_for(predicate, proc, seconds=8):
    deadline = time.monotonic() + seconds
    while not predicate():
        if proc.poll() is not None:
            raise RuntimeError(f"server exited early: {proc.returncode}")
        if time.monotonic() > deadline:
            raise TimeoutError("timed out waiting for server or CGI")
        time.sleep(.025)


@contextlib.contextmanager
def site(example=None):
    """Keep the original relative paths, including example-specific upload stores."""
    with tempfile.TemporaryDirectory() as temp:
        base = Path(temp)
        relative = Path("examples", example or "default")
        source = ROOT / relative
        target = base / relative
        www = target / "www"
        www.mkdir(parents=True)
        for file in (source / "www").rglob("*"):
            rel = file.relative_to(source / "www")
            if rel.parts[0] in ("uploads", "small", "large") and len(rel.parts) > 1:
                continue
            if file.is_dir():
                (www / rel).mkdir(exist_ok=True)
            elif file.is_file() and os.access(file, os.R_OK):
                (www / rel).write_bytes(file.read_bytes())
        ports = []

        def replace(match):
            port = free_port()
            while port in ports:
                port = free_port()
            ports.append(port)
            return f"listen 127.0.0.1:{port};"

        config = re.sub(r"listen 127\.0\.0\.1:\d+;", replace, (source / "config.conf").read_text())
        default_config = base / "examples/default/config.conf"
        default_config.parent.mkdir(exist_ok=True)
        default_config.write_text(config)
        yield base, ports, www


@contextlib.contextmanager
def running(base, port, prefix=(), stop=signal.SIGINT):
    def ready():
        try:
            with socket.create_connection(("127.0.0.1", port), timeout=.2):
                return True
        except OSError:
            return False

    proc = subprocess.Popen([*prefix, BINARY], cwd=base, stdout=subprocess.DEVNULL,
                            start_new_session=True)
    try:
        wait_for(ready, proc)
        yield proc
    finally:
        if proc.poll() is None:
            proc.send_signal(stop)
        try:
            status = proc.wait(timeout=10)
        except subprocess.TimeoutExpired:
            os.killpg(proc.pid, signal.SIGKILL)
            proc.wait()
            raise
        if status:
            raise RuntimeError(f"server exited with status {status}")


@contextlib.contextmanager
def server(example=None):
    with site(example) as (base, ports, www):
        with running(base, ports[0]):
            yield ports, www
