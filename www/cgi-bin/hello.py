import html
import os
import sys

lines = [
    "<!DOCTYPE html>",
    "<html><body>",
    "<h1>Hello from CGI</h1>",
    "<ul>",
]
for key in (
    "REQUEST_METHOD",
    "QUERY_STRING",
    "PATH_INFO",
    "SCRIPT_NAME",
    "SERVER_NAME",
    "SERVER_PORT",
    "CONTENT_TYPE",
    "CONTENT_LENGTH",
):
    lines.append("<li>%s=%s</li>" % (key, html.escape(os.environ.get(key, ""))))

for key in sorted(os.environ):
    if key.startswith("HTTP_"):
        lines.append("<li>%s=%s</li>" % (key, html.escape(os.environ[key])))

lines.append("</ul></body></html>\n")
body = "\n".join(lines).encode("utf-8")

sys.stdout.buffer.write(b"Status: 200 OK\r\n")
sys.stdout.buffer.write(b"Content-Type: text/html; charset=utf-8\r\n")
sys.stdout.buffer.write(("Content-Length: %d\r\n\r\n" % len(body)).encode("ascii"))
sys.stdout.buffer.write(body)
