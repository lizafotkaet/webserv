import os
import time
import unittest
from concurrent.futures import ThreadPoolExecutor
from support import request, server


class CGI(unittest.TestCase):
    def test_request_and_working_directory(self):
        with server("cgi") as (ports, _):
            code, _, data = request(ports[0], "/scripts/echo.py?name=Mika", "POST",
                                    iter([b"abc", b"def"]), {"X-Demo": "hello"})
            self.assertEqual(code, 200)
            for value in ("Read from the CGI working directory.", "REQUEST_METHOD=POST",
                          "QUERY_STRING=name=Mika", "CONTENT_LENGTH=6", "Body: abcdef",
                          "HTTP_X_DEMO=hello", f"SERVER_PORT={ports[0]}"):
                self.assertIn(value, data.decode().splitlines())

    def test_local_redirect(self):
        with server() as (ports, _):
            code, _, data = request(ports[0], "/cgi-bin/local_redirect.py")
            self.assertEqual(code, 200)
            self.assertIn(b"via=local_redirect.py", data)

    def test_deadlines_and_parallel_get(self):
        idle, maximum = (60, 120) if os.getenv("WEBSERV_FULL_TIMEOUTS", "1") == "1" else (2, 4)
        with server("cgi") as (ports, www):
            scripts = www / "scripts"
            for name in ("silent", "active"):
                (scripts / (name + ".py")).write_text(
                    "import time, pathlib\n"
                    f"pathlib.Path('{name}.ready').touch()\n"
                    f"end = time.monotonic() + {maximum + 6}\n"
                    "while time.monotonic() < end:\n"
                    + ("    print('tick', flush=True)\n" if name == "active" else "")
                    + "    time.sleep(.25)\n")
            def check(name):
                start = time.monotonic()
                status = request(ports[0], f"/scripts/{name}.py", timeout=maximum+10)[0]
                return status, time.monotonic() - start

            with ThreadPoolExecutor(2) as pool:
                tasks = {name: pool.submit(check, name) for name in ("silent", "active")}
                deadline = time.monotonic() + 1.5
                while not all((scripts / (name+".ready")).exists() for name in tasks):
                    self.assertLess(time.monotonic(), deadline, "CGI did not start")
                    time.sleep(.01)
                self.assertEqual(request(ports[0], timeout=1)[0], 200)
                for name, limit in (("silent", idle), ("active", maximum)):
                    status, elapsed = tasks[name].result()
                    self.assertEqual(status, 504)
                    self.assertGreaterEqual(elapsed, limit - .05)
                    self.assertLess(elapsed, limit + 3)
