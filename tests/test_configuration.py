import subprocess
import tempfile
import unittest
from pathlib import Path
from support import ROOT, BINARY, request, server


class Configuration(unittest.TestCase):
    def test_invalid_fixtures(self):
        fixtures = list((ROOT / "tests/invalid").glob("*.conf"))
        self.assertGreaterEqual(len(fixtures), 3)
        with tempfile.TemporaryDirectory() as tmp:
            for fixture in fixtures:
                with self.subTest(config=fixture.name):
                    run = subprocess.run([BINARY, fixture], cwd=tmp, capture_output=True, timeout=3)
                    self.assertEqual(run.returncode, 1)
                    self.assertIn(b"config error", run.stderr)

    def test_two_sites(self):
        with server("two-sites") as (ports, www):
            self.assertEqual(len(ports), 2)
            for port, folder in zip(ports, ("day", "night")):
                for url, name in (("/", "index.html"), ("/style.css", "style.css")):
                    code, _, data = request(port, url)
                    self.assertEqual(code, 200)
                    self.assertEqual(data, (www / folder / name).read_bytes())

    def test_location_roots(self):
        with server("location-roots") as (ports, www):
            for url, folder in (("north", "observatory"), ("south", "harbour")):
                path = "/" + url + "/report.txt"
                self.assertEqual(request(ports[0], path)[2], (www / folder / "report.txt").read_bytes())
                code, _, body = request(ports[0], path, "HEAD")
                self.assertEqual((code, body), (200, b""))

    def test_listing(self):
        with server("directory-listing") as (ports, www):
            port = ports[0]
            self.assertIn(b"note.txt", request(port, "/open/")[2])
            self.assertIn(b"old.txt", request(port, "/open/archive/")[2])
            self.assertEqual(request(port, "/closed/")[0], 404)
            self.assertEqual(request(port, "/closed/note.txt")[0], 200)
            self.assertEqual(request(port, "/indexed/")[2], (www / "indexed/welcome.html").read_bytes())
