import sys

with open("data.txt", "rb") as f:
    body = f.read()

sys.stdout.buffer.write(b"Content-Type: text/plain\r\n")
sys.stdout.buffer.write(("Content-Length: %d\r\n\r\n" % len(body)).encode("ascii"))
sys.stdout.buffer.write(body)
