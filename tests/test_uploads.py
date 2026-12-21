import unittest
from support import request, server, raw


class Uploads(unittest.TestCase):
    def test_binary_round_trip(self):
        payload = bytes(range(256)) * 80
        with server() as (ports, _):
            for multipart in (True, False):
                with self.subTest(multipart=multipart):
                    body = payload
                    headers = {}
                    if multipart:
                        body = (b'--Example42\r\nContent-Disposition: form-data; name="file"; filename="demo.bin"\r\n'
                                b'Content-Type: application/octet-stream\r\n\r\n' + payload + b'\r\n--Example42--\r\n')
                        headers["Content-Type"] = "multipart/form-data; boundary=Example42"
                    code, h, _ = request(ports[0], "/uploads/", "POST", body, headers)
                    self.assertEqual(code, 201)
                    path = h["Location"]
                    self.assertTrue(path.startswith("/uploads/"))
                    self.assertEqual(request(ports[0], path)[2], payload)
                    self.assertEqual(request(ports[0], path, "DELETE")[0], 204)
                    self.assertEqual(request(ports[0], path)[0], 404)

    def test_limits(self):
        with server("body-limits") as (ports, www):
            port = ports[0]
            self.assertEqual(request(port, "/small/", "POST", b"x"*200)[0], 413)
            # Only send the second chunk's size. An early 413 must not wait for its data.
            msg = b"POST /small/ HTTP/1.1\r\nHost: localhost\r\nTransfer-Encoding: chunked\r\n\r\n1\r\nx\r\n64\r\n"
            self.assertEqual(raw(port, msg), 413)
            self.assertFalse(list((www / "small").iterdir()))
            self.assertEqual(request(port, "/small/", "POST", b"x"*100)[0], 201)
            self.assertEqual(request(port, "/large/", "POST", b"x"*200)[0], 201)
