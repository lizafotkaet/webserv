import os
import sys
from pathlib import Path

body = sys.stdin.buffer.read()
print("Content-Type: text/plain; charset=utf-8")
print()
print(Path("message.txt").read_text().strip())
for key in ("REQUEST_METHOD", "QUERY_STRING", "SERVER_PORT", "CONTENT_LENGTH", "HTTP_X_DEMO"):
    print(f"{key}={os.getenv(key, '')}")
print("Body:", body.decode("utf-8", errors="replace"))
