# -*- coding: utf-8 -*-
"""Verify the actual mid-turn frame against an independent cube/geometry model.

Run with the simulator built with a deliberately long CF_TURN_MS so that the
inspect /tap call returns while the 45-degree frame is still on screen.  The
normal build uses CF_TURN_MS=190.

For every view (0..3), handedness (CW/CCW) and face button (U R F D L B), check:
  * hidden/visible static sticker slots;
  * visible temporary frame slots, their dimensions and exact integer positions;
  * unused temporary slots are hidden;
  * centre pixel colours of every visible transformed sticker match its sprite.
"""
import math
import os
import sys
import time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "scripts"))
sys.path.insert(0, os.path.join(ROOT, "preview"))
from sim_http import jrequest, walk
from PIL import Image
from decode_cube import decode
from rubik_common import (AX, LAYER, SIGN, FACES, COLOR_KEYS, S, SQ2, SQ6,
                          screen_vec, mid_frame_table, vrot, rot, view_axis)

OUT = os.path.join(ROOT, "preview", "mid_verify")
os.makedirs(OUT, exist_ok=True)
WHITE = (245, 244, 238)
CX, CY = 205.0, 201.0
BUTTONS = [("U", 0, 2), ("R", 1, 0), ("F", 2, 4), ("D", 3, 3), ("L", 4, 1), ("B", 5, 5)]
SHAPES, COMBOS, MAX_VISIBLE = mid_frame_table()
assert MAX_VISIBLE == 12


def build():
    st = []
    for f, (n, u, v) in enumerate(FACES):
        for a in (-1, 0, 1):
            for b in (-1, 0, 1):
                p = [n[i] + a * u[i] + b * v[i] for i in range(3)]
                st.append([p, list(n), f])
    return st


def proj(x, y, z):
    return (CX + S * (x - z) / SQ2, CY + S * (x - 2.0 * y + z) / SQ6)


def round_away(v):
    return int(math.floor(v + 0.5)) if v >= 0 else int(math.ceil(v - 0.5))


def static_slots(st, view, skip_ax=-1, skip_layer=0):
    cols = {}
    for p, n, c in st:
        pr = vrot(p, view)
        nr = vrot(n, view)
        if sum(nr) <= 0.5:
            continue
        if skip_ax >= 0 and p[skip_ax] == skip_layer:
            continue
        if nr[1] > 0.5:
            role, a, b = 0, pr[0], pr[2]
        elif nr[0] > 0.5:
            role, a, b = 1, pr[1], pr[2]
        else:
            role, a, b = 2, pr[0], pr[1]
        cols[role * 9 + (int(a) + 1) * 3 + (int(b) + 1)] = c
    return cols


def visible_view(st, view):
    grid = {}
    for p, n, c in st:
        pr, nr = vrot(p, view), vrot(n, view)
        if sum(nr) <= 0.5:
            continue
        if nr[1] > 0.5:
            role, a, b = "t", pr[0], pr[2]
        elif nr[0] > 0.5:
            role, a, b = "r", pr[1], pr[2]
        else:
            role, a, b = "l", pr[0], pr[1]
        grid.setdefault(role, {})[(a, b)] = COLOR_KEYS[c]
    out = {}
    for role in "trl":
        rows = []
        for a in (-1, 0, 1):
            rows.append("".join(grid[role][(a, b)] for b in (-1, 0, 1)))
        out[role] = rows
    return out


def sprite_size(sid):
    u, v = SHAPES[sid]
    ax, ay = screen_vec(u)
    bx, by = screen_vec(v)
    return (int(math.ceil(abs(ax) + abs(bx))), int(math.ceil(abs(ay) + abs(by))))


def expected_mid(st, view, face, prime):
    col = AX.index(0)  # placeholder, only used to keep names short
    col = [2, 0, 4, 3, 1, 5]["URFDLB".index(face)]
    ax, layer = AX[col], LAYER[col]
    sign = SIGN[col] * (-1 if prime else 1)
    k, flip = view_axis(ax, view)
    theta = 45.0 * sign * flip
    out = []
    for p, n, c in st:
        if p[ax] != layer:
            continue
        nv = vrot(n, view)
        if sum(rot(nv, k, theta)) <= 0.05:
            continue
        sid = COMBOS[(view, ax, sign, c)]
        if sid is None:
            continue
        cw = [p[i] + 0.5 * n[i] for i in range(3)]
        cp = rot(vrot(cw, view), k, theta)
        sx, sy = proj(*cp)
        w, h = sprite_size(sid)
        out.append({"sid": sid, "color": COLOR_KEYS[c], "rect": [round_away(sx - w / 2.0), round_away(sy - h / 2.0), w, h]})
    return out


def tap(payload):
    t0 = time.perf_counter()
    r = jrequest("/tap", payload)
    return r, (time.perf_counter() - t0) * 1000.0


def get_nodes():
    return {n.get("id"): n for n in walk(jrequest("/state").get("root", {}))}


def rgb_close(a, b, tol):
    return all(abs(a[i] - b[i]) <= tol for i in range(3))


def save_shot(path):
    body, headers = __import__("sim_http").request("/screenshot")
    w, h = int(headers["X-Width"]), int(headers["X-Height"])
    img = Image.frombytes("RGBA", (w, h), body)
    img.save(path)
    return img


def main():
    lines = []
    failures = []

    def log(s):
        print(s, flush=True)
        lines.append(s)

    st = build()
    r, dt = tap({"id": "cv_rst_hit", "holdMs": 30})
    assert r.get("ok"), r
    before = save_shot(os.path.join(OUT, "start.png"))
    got = decode(os.path.join(OUT, "start.png"))
    exp = visible_view(st, 0)
    # Reset returns the cube to solved without forcing the saved view back to 0.
    # A second run inherits the previous run's view, so normalize it by dragging.
    for _ in range(3):
        if got == exp:
            break
        jrequest("/drag", {"from": {"x": 170, "y": 230}, "to": {"x": 250, "y": 230}, "durationMs": 320})
        time.sleep(0.25)
        before = save_shot(os.path.join(OUT, "start.png"))
        got = decode(os.path.join(OUT, "start.png"))
    if got != exp:
        failures.append(("start", got, exp))
    log("start view0 rest: %s (%.0fms)" % ("OK" if got == exp else "FAIL", dt))

    inverse = False
    for view in range(4):
        for want_prime in (False, True):
            if inverse != want_prime:
                r, dt = tap({"id": "cv_dir_hit", "holdMs": 30})
                inverse = not inverse
                label = get_nodes()["cv_dir_lb"].get("text")
                good = label == ("逆时针" if inverse else "顺时针")
                log("view%d toggle direction -> %s: %s" % (view, label, "OK" if good else "FAIL"))
                if not good:
                    failures.append(("direction label", view, label))
            for face, button, col in BUTTONS:
                r, dt = tap({"id": "cv_mv%d_hit" % button, "holdMs": 30})
                if not r.get("ok"):
                    failures.append(("tap", view, face, r))
                    continue
                nodes = get_nodes()
                name = "mid_v%d_%s_%s.png" % (view, "ccw" if inverse else "cw", face)
                path = os.path.join(OUT, name)
                shot = save_shot(path)
                exp_static = static_slots(st, view, AX[col], LAYER[col])
                exp_mids = expected_mid(st, view, face, inverse)
                problems = []
                for i in range(27):
                    want_hidden = i not in exp_static
                    if bool(nodes["st_%02d" % i].get("hidden")) != want_hidden:
                        problems.append("st_%02d hidden=%s want %s" % (i, nodes["st_%02d" % i].get("hidden"), want_hidden))
                for i in range(12):
                    n = nodes["fm_%02d" % i]
                    if i < len(exp_mids):
                        want = exp_mids[i]
                        if bool(n.get("hidden")):
                            problems.append("fm_%02d unexpectedly hidden" % i)
                        if list(n.get("rect")) != want["rect"]:
                            problems.append("fm_%02d rect=%s want %s" % (i, n.get("rect"), want["rect"]))
                    elif not bool(n.get("hidden")):
                        problems.append("extra fm_%02d visible" % i)
                # Pixel colour at each temporary sprite's centre must be the
                # source face colour, not a neighbour's or the old placeholder.
                diffs = []
                for i, want in enumerate(exp_mids):
                    x, y, w, h = want["rect"]
                    sp = Image.open(os.path.join(ROOT, "assets", "rubik", "mid_%02d_%s.png" % (want["sid"], want["color"]))).convert("RGB")
                    exp_rgb = sp.getpixel((w // 2, h // 2))
                    got_rgb = shot.convert("RGB").getpixel((x + w // 2, y + h // 2))
                    d = max(abs(a - b) for a, b in zip(exp_rgb, got_rgb))
                    diffs.append(d)
                    # The GUI screenshot path loses a few levels per channel;
                    # classify colour with 8-level tolerance and log max diff.
                    if not rgb_close(exp_rgb, got_rgb, 8):
                        problems.append("fm_%02d centre rgb %s want %s" % (i, got_rgb, exp_rgb))
                # All temporary slot sources should be unique per visible
                # sticker; colours plus distinct rects are checked above.
                ok = not problems
                log("view%d %-3s %s: %s  frames=%2d shapes=%s maxRGBdiff=%s (%.0fms)" %
                    (view, "CCW" if inverse else "CW", face, "OK" if ok else "FAIL",
                     len(exp_mids), [m["sid"] for m in exp_mids], max(diffs) if diffs else "-", dt))
                if problems:
                    for p in problems[:8]:
                        log("    " + p)
                    failures.append((view, inverse, face, problems))
                # Reset cancels the slow animation and hides every temp slot.
                r, rdt = tap({"id": "cv_rst_hit", "holdMs": 30})
                after = get_nodes()
                leftover = [i for i in range(12) if not after["fm_%02d" % i].get("hidden")]
                if leftover or after.get("cv_step", {}).get("text") != "步数 0":
                    problems.append("after reset: leftover=%s step=%r" % (leftover, after.get("cv_step", {}).get("text")))
                    failures.append(("reset", view, inverse, face, leftover))
                    log("    reset FAIL leftover=%s step=%r" % (leftover, after.get("cv_step", {}).get("text")))
        if view < 3:
            r = jrequest("/drag", {"from": {"x": 170, "y": 230}, "to": {"x": 250, "y": 230}, "durationMs": 320})
            time.sleep(0.25)
            shot = save_shot(os.path.join(OUT, "view%d.png" % (view + 1)))
            got = decode(os.path.join(OUT, "view%d.png" % (view + 1)))
            exp = visible_view(st, view + 1)
            good = got == exp
            log("right drag -> view%d rest: %s  %s" % (view + 1, "OK" if good else "FAIL", got))
            if not good:
                failures.append(("drag->view", view + 1, got, exp))

    # Leave direction at clockwise and return to view 0 if possible, then reset.
    if inverse:
        tap({"id": "cv_dir_hit", "holdMs": 30})

    # Three left drags must decrement the view exactly one step each.
    for i, want_view in enumerate((2, 1, 0)):
        jrequest("/drag", {"from": {"x": 250, "y": 230}, "to": {"x": 170, "y": 230}, "durationMs": 320})
        time.sleep(0.25)
        shot = save_shot(os.path.join(OUT, "left_view%d.png" % want_view))
        got = decode(os.path.join(OUT, "left_view%d.png" % want_view))
        good = got == visible_view(st, want_view)
        log("left drag %d -> view%d rest: %s  %s" % (i + 1, want_view, "OK" if good else "FAIL", got))
        if not good:
            failures.append(("left drag", want_view, got, visible_view(st, want_view)))

    # From view 0, eight right drags must each advance exactly one view step.
    for i in range(8):
        want_view = (i + 1) % 4
        jrequest("/drag", {"from": {"x": 170, "y": 230}, "to": {"x": 250, "y": 230}, "durationMs": 320})
        time.sleep(0.25)
        name = "drag_%d.png" % (i + 1)
        shot = save_shot(os.path.join(OUT, name))
        got = decode(os.path.join(OUT, name))
        want = visible_view(st, want_view)
        good = got == want
        log("right drag %d -> view%d: %s" % (i + 1, want_view, "OK" if good else "FAIL %s" % (got,)))
        if not good:
            failures.append(("drag +1", i + 1, want_view, got, want))

    # A short horizontal drag (past the 12px click slop, below one 46px view
    # step) and a vertical drag must neither change view nor trigger a click.
    for name, a, b in (("short horizontal", {"x": 170, "y": 230}, {"x": 190, "y": 230}),
                       ("vertical", {"x": 200, "y": 180}, {"x": 200, "y": 250})):
        jrequest("/drag", {"from": a, "to": b, "durationMs": 320})
        # Touch must first repaint the buttons before the simulator's
        # screenshot is stable; a 250ms sample can still be a stale frame.
        time.sleep(0.60)
        shot = save_shot(os.path.join(OUT, "drag_%s.png" % name.replace(" ", "_")))
        got = decode(os.path.join(OUT, "drag_%s.png" % name.replace(" ", "_")))
        good = got == visible_view(st, 0)
        log("%s drag keeps view0: %s" % (name, "OK" if good else "FAIL %s" % (got,)))
        if not good:
            failures.append((name, got))
    tap({"id": "cv_rst_hit", "holdMs": 30})
    log("RESULT: %s (%d failures)" % ("ALL OK" if not failures else "FAILED", len(failures)))
    with open(os.path.join(OUT, "report.txt"), "w", encoding="utf-8") as f:
        f.write("\n".join(lines) + "\n")
    if failures:
        for f in failures:
            print("FAILURE", f)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
