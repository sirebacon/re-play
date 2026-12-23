"""The review page: this computer only (it shows the player's own game and pack). Files are asked for by item
number, never by path."""
import json
import os
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from threading import Lock
from . import kinds, mapfile

PAGE = os.path.join(os.path.dirname(__file__), "review.html")


def make_server(project, port=0):
    items = project.matches()["items"]
    originals = {(k, key): path for k in project.kinds for key, path in project.original_files(kinds.get(k))}
    lock = Lock()

    def row(i):
        item = items[i]
        choice = project.decisions.get(f"{item['kind']}/{item['key']}")
        return {**item, "id": i, "label": kinds.get(item["kind"]).label(item["key"]), "decision": choice, "result": project.result(item)}

    class Handler(BaseHTTPRequestHandler):
        def log_message(self, *_):
            pass

        def reply(self, code, mime, data):
            self.send_response(code)
            self.send_header("Content-Type", mime)
            self.send_header("Content-Length", str(len(data)))
            self.send_header("X-Content-Type-Options", "nosniff")
            self.send_header("Cache-Control", "no-store")
            self.end_headers()
            self.wfile.write(data)

        def json(self, value, code=200):
            self.reply(code, "application/json", json.dumps(value).encode())

        def ours(self):
            """Another site's page can't reach this one through a name of its own, or post to it."""
            here = {f"{h}:{self.server.server_port}" for h in ("127.0.0.1", "localhost")}
            origin = self.headers.get("Origin")
            if self.headers.get("Host") in here and (not origin or origin.split("://")[-1] in here):
                return True
            self.json({"error": "not from this page"}, 403)
            return False

        def do_GET(self):
            if not self.ours():
                return
            try:
                parts = self.path.split("?")[0].strip("/").split("/")
                if parts == [""]:
                    with open(PAGE, "rb") as f:
                        self.reply(200, "text/html; charset=utf-8", f.read())
                elif parts == ["items"]:
                    with lock:
                        self.json({"name": project.info.get("name", project.info["id"]),
                                   "items": [row(i) for i in range(len(items))]})
                elif len(parts) == 3 and parts[0] == "file" and parts[1].isdigit():
                    item = items[int(parts[1])]
                    if parts[2] != "original" and not parts[2].isdigit():
                        raise ValueError("no such choice")
                    path = originals[item["kind"], item["key"]] if parts[2] == "original" else \
                        project.pack_path(item["candidates"][int(parts[2])]["path"])
                    self.reply(200, *kinds.get(item["kind"]).preview(path))
                else:
                    self.json({"error": "not here"}, 404)
            except (IndexError, KeyError, ValueError, OSError) as e:
                self.json({"error": str(e)}, 404)

        def do_POST(self):
            if not self.ours():
                return
            try:
                size = int(self.headers.get("Content-Length") or 0)
                if self.headers.get("Content-Type") != "application/json" or not 0 < size < 4096:
                    raise ValueError("bad request")
                body = json.loads(self.rfile.read(size))
                with lock:
                    if self.path == "/decide":
                        i = body["id"]
                        if type(i) is not int or not 0 <= i < len(items):
                            raise ValueError("no such item")
                        project.decide(items[i], body["choice"])
                        self.json(row(i))
                    elif self.path == "/map":
                        self.json(dict(zip(("mapped", "kept", "waiting"), mapfile.write(project, items))))
                    else:
                        self.json({"error": "not here"}, 404)
            except (KeyError, TypeError, ValueError, OSError) as e:
                self.json({"error": str(e)}, 400)

    return ThreadingHTTPServer(("127.0.0.1", port), Handler)
