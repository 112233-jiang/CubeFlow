# -*- coding: utf-8 -*-
"""Generate ui/CubeFlowMain.hml for the CubeFlow (2D Rubik's cube) project.

Run:  python scripts/gen_ui.py
"""
import os
import sys
from xml.sax.saxutils import quoteattr

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
UI_PATH = os.path.join(ROOT, "ui", "CubeFlowMain.hml")

F_CN = "/font/NotoSansSC-Medium.ttf"
F_SB = "/font/Inter24pt-SemiBold.ttf"


def attrs(d):
    parts = []
    for k, v in d.items():
        if v is None:
            continue
        parts.append(" %s=%s" % (k, quoteattr(str(v))))
    return "".join(parts)


def rect(id_, x, y, w, h, r, fill, z=None, **kw):
    d = {"id": id_, "x": x, "y": y, "width": w, "height": h,
         "borderRadius": r, "fillColor": fill}
    if z is not None:
        d["zIndex"] = z
    d.update(kw)
    return "        <hg_rect%s />" % attrs(d)


def label(id_, x, y, w, h, text, size, color, font=F_CN, align="CENTER",
          z=None, **kw):
    d = {"id": id_, "x": x, "y": y, "width": w, "height": h,
         "hAlign": align, "vAlign": "MID", "color": color,
         "text": text, "fontFile": font, "fontSize": size, "fontType": "vector"}
    if z is not None:
        d["zIndex"] = z
    d.update(kw)
    return "        <hg_label%s />" % attrs(d)


def hit_rect(id_, x, y, w, h, r, func, z=60):
    return ("""        <hg_rect%s>
            <events>
                <event type="onClick">
                    <action type="callFunction" functionName="%s" />
                </event>
            </events>
        </hg_rect>""" % (attrs({"id": id_, "x": x, "y": y, "width": w, "height": h,
                                 "borderRadius": r, "fillColor": "#000000",
                                 "opacity": "1", "zIndex": z}), func))


def build():
    lines = []
    lines.append('<?xml version="1.0" encoding="UTF-8"?>')
    lines.append("<hml>")
    lines.append("    <meta>")
    lines.append('        <project name="CubeFlow" appId="com.example.NewProject" resolution="410X502" minSdk="API 2: HoneyGUI V1.1.0" pixelMode="ARGB8888" />')
    lines.append('        <author name="CubeFlow" />')
    lines.append("    </meta>")
    lines.append("    <view>")
    lines.append('        <hg_view id="CubeFlowMainView" x="0" y="0" width="410" height="502" backgroundColor="#081713" entry="true" switchInFunctionName="cubeflow_show" zIndex="0">')

    # header
    lines.append(label("cv_title", 22, 12, 200, 26, "2D 魔方", 19, "#ECF7F2",
                       align="LEFT", z=5))
    lines.append(label("cv_sub", 22, 40, 250, 14, "3×3 · 九种转动 · 逐帧旋转动画", 10.5,
                       "#88A29A", align="LEFT", z=5))
    lines.append(rect("cv_step_bg", 296, 18, 92, 26, 13, "#143029", z=4,
                      strokeWidth="1", strokeColor="#2A4A42"))
    lines.append(label("cv_step", 296, 18, 92, 26, "步数 0", 10.5, "#FFC48B", z=5))

    # 魔方本体由 cubeflow_show() 创建：一张 290x290 的内存画布，每帧由
    # CubeFlowMain_user.c 的软件投影器重绘，不再需要固定角色槽或临时图。

    # move buttons: U R F D L B
    faces = [("U", "cubeflow_u"), ("R", "cubeflow_r"), ("F", "cubeflow_f"),
             ("D", "cubeflow_d"), ("L", "cubeflow_l"), ("B", "cubeflow_b")]
    bx, by, bw, bh, gap = 22, 352, 55, 34, 6
    for i, (fk, fn) in enumerate(faces):
        x = bx + i * (bw + gap)
        lines.append(rect("cv_mv%d_bg" % i, x, by, bw, bh, 12, "#143029", z=20,
                          strokeWidth="1", strokeColor="#2A4A42"))
        lines.append(label("cv_mv%d_lb" % i, x, by, bw, bh, fk, 14, "#D6E8E1",
                           font=F_SB, z=21))
        lines.append(hit_rect("cv_mv%d_hit" % i, x, by, bw, bh, 12, fn, z=60))

    # middle slices: M / E / S, three wider buttons below the face row
    slices = [("M", "cubeflow_m"), ("E", "cubeflow_e"), ("S", "cubeflow_s")]
    mx, my, mw, mh, mgap = 31, 392, 112, 34, 6
    for i, (fk, fn) in enumerate(slices):
        idx = 6 + i
        x = mx + i * (mw + mgap)
        lines.append(rect("cv_mv%d_bg" % idx, x, my, mw, mh, 12, "#143029", z=20,
                          strokeWidth="1", strokeColor="#2A4A42"))
        lines.append(label("cv_mv%d_lb" % idx, x, my, mw, mh, fk, 14, "#FFC48B",
                           font=F_SB, z=21))
        lines.append(hit_rect("cv_mv%d_hit" % idx, x, my, mw, mh, 12, fn, z=60))

    # ops row: direction toggle / scramble / reset
    oy, oh = 434, 38
    lines.append(rect("cv_dir_bg", 22, oy, 112, oh, 12, "#143029", z=20,
                      strokeWidth="1", strokeColor="#2A4A42"))
    lines.append(label("cv_dir_lb", 22, oy, 112, oh, "顺时针", 12.5, "#D6E8E1", z=21))
    lines.append(hit_rect("cv_dir_hit", 22, oy, 112, oh, 12, "cubeflow_dir", z=60))

    lines.append(rect("cv_scr_bg", 142, oy, 116, oh, 12, "#FF9A4D", z=20,
                      useGradient="true", gradientDirection="diagonal_tl_br",
                      gradientStops='[{"position":0,"color":"#FFB565"},{"position":1,"color":"#FF8A3D"}]',
                      strokeWidth="1", strokeColor="#FFD0A0"))
    lines.append(label("cv_scr_lb", 142, oy, 116, oh, "打乱", 11.5, "#2A1405", z=21))
    lines.append(hit_rect("cv_scr_hit", 142, oy, 116, oh, 12, "cubeflow_scramble", z=60))

    lines.append(rect("cv_rst_bg", 266, oy, 116, oh, 12, "#143029", z=20,
                      strokeWidth="1", strokeColor="#2A4A42"))
    lines.append(label("cv_rst_lb", 266, oy, 116, oh, "复原", 11.5, "#D6E8E1", z=21))
    lines.append(hit_rect("cv_rst_hit", 266, oy, 116, oh, 12, "cubeflow_reset", z=60))

    lines.append("        </hg_view>")
    lines.append("    </view>")
    lines.append("</hml>")
    lines.append("")
    d = os.path.dirname(UI_PATH)
    if not os.path.isdir(d):
        os.makedirs(d)
    with open(UI_PATH, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(lines))
    print("wrote", UI_PATH, "components: 9 move buttons")


if __name__ == "__main__":
    build()
