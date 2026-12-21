"""Inspect parent-process leaks, descriptors, exit codes and CGI reaping."""
import shutil
import signal
import socket
import subprocess
import unittest
from pathlib import Path
from support import BINARY, ROOT, request, running, site, wait_for


@unittest.skipUnless(shutil.which("valgrind"), "Valgrind is not installed")
class Valgrind(unittest.TestCase):
    def options(self, base):
        return ["valgrind", "--leak-check=full", "--show-leak-kinds=all",
                "--errors-for-leak-kinds=definite,indirect,possible", "--error-exitcode=97",
                "--track-fds=yes", "--trace-children=no", f"--log-file={base}/vg-%p.log"]

    def verify(self, base, pid):
        path = base / f"vg-{pid}.log"
        log = path.read_text()
        self.assertIn("ERROR SUMMARY: 0 errors", log, log)
        self.assertIn("in use at exit: 0 bytes in 0 blocks", log, log)
        self.assertIn("FILE DESCRIPTORS:", log, log)
        for line in log.splitlines():
            if "== Open " in line and str(path) not in line:
                self.fail(log)

    def test_shutdown(self):
        for case in ("sigint", "sigterm", "partial", "cgi"):
            with self.subTest(case=case), site("cgi") as (base, ports, www):
                stop = signal.SIGTERM if case in ("sigterm", "cgi") else signal.SIGINT
                marker = www / "scripts/child.pid"
                (www / "scripts/wait.py").write_text(
                    "import os, time, pathlib\npathlib.Path('child.pid').write_text(str(os.getpid()))\ntime.sleep(12)\n")
                with running(base, ports[0], self.options(base), stop) as proc:
                    if case in ("partial", "cgi"):
                        client = socket.create_connection(("127.0.0.1", ports[0]), 3)
                        self.addCleanup(client.close)
                        if case == "partial":
                            client.sendall(b"POST /scripts/echo.py HTTP/1.0\r\nContent-Length: 100\r\n\r\nabc")
                        else:
                            client.sendall(b"GET /scripts/wait.py HTTP/1.0\r\n\r\n")
                            wait_for(lambda: marker.exists() and marker.stat().st_size, proc)
                            child = Path("/proc") / marker.read_text()
                            self.assertTrue(child.exists())
                    self.assertEqual(request(ports[0])[0], 200)
                if case == "cgi":
                    self.assertFalse(child.exists())
                self.verify(base, proc.pid)

    def test_failed_startup(self):
        for case in ("invalid", "bind"):
            with self.subTest(case=case), site("two-sites") as (base, ports, _), socket.socket() as busy:
                if case == "bind":
                    busy.bind(("127.0.0.1", ports[1]))
                    busy.listen()
                else:
                    shutil.copy(ROOT / "tests/invalid/unknown.conf", base / "examples/default/config.conf")
                proc = subprocess.Popen([*self.options(base), BINARY], cwd=base,
                                        stdout=subprocess.DEVNULL, stderr=subprocess.PIPE)
                try:
                    _, err = proc.communicate(timeout=10)
                except subprocess.TimeoutExpired:
                    proc.kill()
                    proc.wait()
                    raise
                self.assertEqual(proc.returncode, 1)
                self.assertIn(b"bind()" if case == "bind" else b"config error", err)
                self.verify(base, proc.pid)
