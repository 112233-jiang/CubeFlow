#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Tiny client for the HoneyGUI simulator inspect server (build/hd_inspect.port).

Examples:
  python scripts/sim_http.py state
  python scripts/sim_http.py state home_value,home_value_unit
  python scripts/sim_http.py tap home_nav_tab_hit_1
  python scripts/sim_http.py drag 263 104 301 150 400
  python scripts/sim_http.py wait 500
  python scripts/sim_http.py shot tmp/out.png
"""
import json
import os
import sys
import time
import urllib.error
import urllib.request

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PORT_FILE = os.path.join(ROOT, "build", "hd_inspect.port")


def get_port():
    with open(PORT_FILE, "r", encoding="utf-8") as f:
        return f.read().strip()


def request(path, payload=None, timeout=60):
    url = "http://127.0.0.1:%s%s" % (get_port(), path)
    data = None
    headers = {}
    if payload is not None:
        data = json.dumps(payload).encode("utf-8")
        headers["Content-Type"] = "application/json"
    req = urllib.request.Request(url, data=data, headers=headers,
                                 method="POST" if data is not None else "GET")
    with urllib.request.urlopen(req, timeout=timeout) as resp:
        return resp.read(), resp.headers


def jrequest(path, payload=None, timeout=60):
    body, _headers = request(path, payload, timeout)
    return json.loads(body.decode("utf-8"))


def walk(node):
    yield node
    for child in node.get("children", []):
        yield from walk(child)


def print_state(state, ids=None):
    print("view=%s frame=%s stable=%s" % (state.get("view"), state.get("frame"),
                                          state.get("stable")))
    nodes = list(walk(state.get("root", {})))
    if ids:
        wanted = set(ids.split(","))
        nodes = [n for n in nodes if n.get("id") in wanted]
        for n in nodes:
            print("%-28s rect=%-24s hidden=%-5s opacity=%-3s text=%r" % (
                n.get("id"), n.get("rect"), n.get("hidden"), n.get("opacity"),
                n.get("text")))
    else:
        for n in nodes:
            if n.get("text") is not None:
                print("%-28s rect=%-24s hidden=%-5s opacity=%-3s text=%r" % (
                    n.get("id"), n.get("rect"), n.get("hidden"), n.get("opacity"),
                    n.get("text")))


def main():
    args = sys.argv[1:]
    if not args:
        print(__doc__)
        return 1
    cmd = args[0]

    if cmd == "state":
        ids = args[1] if len(args) > 1 else None
        print_state(jrequest("/state"), ids)
        return 0

    if cmd == "health":
        print(json.dumps(jrequest("/health"), ensure_ascii=False))
        return 0

    if cmd == "tap":
        if len(args) < 2:
            print("usage: tap <id> | tap x y")
            return 2
        if len(args) == 2:
            payload = {"id": args[1], "holdMs": 90}
        else:
            payload = {"x": int(args[1]), "y": int(args[2]), "holdMs": 90}
        print(json.dumps(jrequest("/tap", payload), ensure_ascii=False))
        # A click is delivered after a few GUI frames; the gesture call can
        # return before the target's action has run.
        time.sleep(0.7)
        print_state(jrequest("/state"), None)
        return 0

    if cmd == "press":
        if len(args) < 2:
            print("usage: press <id> | press x y")
            return 2
        if len(args) == 2:
            payload = {"id": args[1], "holdMs": 90}
        else:
            payload = {"x": int(args[1]), "y": int(args[2]), "holdMs": 90}
        print(json.dumps(jrequest("/tap", payload), ensure_ascii=False))
        time.sleep(0.7)
        return 0

    if cmd == "drag":
        if len(args) != 6:
            print("usage: drag x1 y1 x2 y2 durationMs")
            return 2
        payload = {
            "from": {"x": int(args[1]), "y": int(args[2])},
            "to": {"x": int(args[3]), "y": int(args[4])},
            "durationMs": int(args[5]),
        }
        print(json.dumps(jrequest("/drag", payload), ensure_ascii=False))
        time.sleep(0.7)
        print_state(jrequest("/state"),
                    "home_value,home_value_unit,home_pill_text,home_knob")
        return 0

    if cmd == "wait":
        if len(args) == 1 or args[1] == "settle":
            payload = {"settle": True, "timeoutMs": 2000}
        else:
            payload = {"ms": int(args[1])}
        print(json.dumps(jrequest("/wait", payload), ensure_ascii=False))
        return 0

    if cmd == "shot":
        out = args[1] if len(args) > 1 else os.path.join(ROOT, "shot.png")
        query = ""
        if len(args) > 2:
            query = "?rect=" + args[2]
        body, headers = request("/screenshot" + query)
        w = int(headers.get("X-Width", "0"))
        h = int(headers.get("X-Height", "0"))
        from PIL import Image
        img = Image.frombytes("RGBA", (w, h), body)
        os.makedirs(os.path.dirname(os.path.abspath(out)), exist_ok=True)
        img.save(out)
        print("saved", out, img.size)
        return 0

    print("unknown command", cmd)
    return 2


if __name__ == "__main__":
    sys.exit(main())
