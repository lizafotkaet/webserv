import unittest
from support import raw, request, server


class HTTP(unittest.TestCase):
    def test_routes(self):
        with server() as (ports, www):
            port = ports[0]
            for other in ports:
                self.assertEqual(request(other)[2], (www / "index.html").read_bytes())
            code, headers, _ = request(port, "/redirect")
            self.assertEqual((code, headers["Location"]), (301, "/"))
            code, headers, _ = request(port, "/index.html", "DELETE")
            self.assertEqual((code, headers["Allow"]), (405, "GET"))
            self.assertEqual(request(port, "/missing")[2], (www / "errors/404.html").read_bytes())
            self.assertEqual(request(port, "/missing")[0], 404)

    def test_wire_statuses(self):
        cases = [
            (400, b"GET / HTTP/1.1"),
            (411, b"POST /uploads/ HTTP/1.0"),
            (413, b"POST /uploads/ HTTP/1.0\r\nContent-Length: 1000001"),
            (400, b"POST /uploads/ HTTP/1.0\r\nContent-Length: 1\r\nTransfer-Encoding: chunked"),
            (501, b"PATCH / HTTP/1.0"),
            (505, b"GET / HTTP/2.0"),
        ]
        with server() as (ports, www):
            for expected, line in cases:
                with self.subTest(line=line):
                    self.assertEqual(raw(ports[0], line + b"\r\n\r\n"), expected)
            self.assertFalse(list((www / "uploads").iterdir()))
