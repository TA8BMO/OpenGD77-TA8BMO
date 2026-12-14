"""Run the local Web CPS and forward filtered queries to the official RadioID API."""

import argparse
import json
from functools import partial
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
import re
from urllib.error import URLError
from urllib.parse import parse_qs, urlencode, urlsplit
from urllib.request import Request, urlopen


RADIOID_URL = "https://radioid.net/api/users"
MAX_RESPONSE = 512 * 1024


class CpsHandler(SimpleHTTPRequestHandler):
    def do_GET(self):
        target = urlsplit(self.path)
        if target.path != "/api/radioid":
            return super().do_GET()
        params = parse_qs(target.query)
        prefix = params.get("prefix", [""])[0]
        page = params.get("page", ["1"])[0]
        if not re.fullmatch(r"[0-9]{3,8}", prefix) or not re.fullmatch(r"[1-9][0-9]?", page):
            return self.send_error(400, "Invalid DMR ID prefix or page")

        query = urlencode({"id": prefix, "id_sel": "B", "page": page, "per_page": 200})
        request = Request(f"{RADIOID_URL}?{query}", headers={
            "Accept": "application/json",
            "User-Agent": "TA8BMO-Web-CPS (https://github.com/TA8BMO/OpenGD77-TA8BMO)",
        })
        try:
            with urlopen(request, timeout=15) as upstream:
                if upstream.headers.get_content_type() != "application/json":
                    raise ValueError("Expected JSON")
                data = upstream.read(MAX_RESPONSE + 1)
                if len(data) > MAX_RESPONSE:
                    raise ValueError("RadioID response too large")
                json.loads(data)
        except (URLError, OSError, ValueError):
            return self.send_error(502, "RadioID did not return a usable response")

        self.send_response(200)
        self.send_header("Content-Type", "application/json")
        self.send_header("Cache-Control", "no-store")
        self.send_header("Content-Length", str(len(data)))
        self.end_headers()
        self.wfile.write(data)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", type=int, default=8768)
    args = parser.parse_args()
    handler = partial(CpsHandler, directory=str(Path(__file__).resolve().parent))
    with ThreadingHTTPServer(("127.0.0.1", args.port), handler) as server:
        print(f"Web CPS: http://127.0.0.1:{args.port}/cps.html", flush=True)
        try:
            server.serve_forever()
        except KeyboardInterrupt:
            pass


if __name__ == "__main__":
    main()
