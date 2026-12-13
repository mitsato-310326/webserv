import os
import sys

data = sys.stdin.buffer.read()
content_type = os.environ.get("CONTENT_TYPE", "application/octet-stream")

sys.stdout.buffer.write(b"Status: 200 OK\r\n")
sys.stdout.buffer.write(("Content-Type: %s\r\n" % content_type).encode("ascii"))
sys.stdout.buffer.write(("Content-Length: %d\r\n\r\n" % len(data)).encode("ascii"))
sys.stdout.buffer.write(data)
