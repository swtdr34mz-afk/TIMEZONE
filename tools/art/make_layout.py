#!/usr/bin/env python3
"""Writes src/Layout.h from the art's JSON files (art/<era>.json, written by tz_art.py with each picture): where the
knobs' caps are in each era (each knob a little different in height, so its cap sits a little differently), the LEDs,
the display, the buttons, the footswitches, the ERA switch, the section names.   make_layout.py [repo root]"""
import json, os, sys

root = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(__file__), "..", "..")
ERAS = ["klar", "neon", "konfetti", "chrom", "sternstaub"]
STYLE = {"black": 0, "chrome": 1, "plastic": 2, "frost": 3, "pearl": 4}
data = [json.load(open(os.path.join(root, "art", e + ".json"))) for e in ERAS]

o = []
w = o.append
w("/* SPDX-License-Identifier: MPL-2.0\n * Copyright (C) 2026 swtdr34mz (TIMEZONE) */")
w("/* Made by tools/art/make_layout.py from the art's own record (the JSON beside each picture in art/): do not edit by hand. Panel units (1800 x 1120). */")
w("#pragma once\n\nnamespace tz_layout {\n")
w("constexpr int ERAS = 5, KNOBS = 10;")
w("enum { ST_BLACK, ST_CHROME, ST_PLASTIC, ST_FROST, ST_PEARL };")
w("/* a knob: its place on the panel, its cap's centre (seen a little from the front: up by its height), the cap's radius")
w("   and its chamfer, what it is made of */")
w("struct KnobCap { float cx, cy, r, capx, capy, rc, e; int style; bool big; };")
w("/* the knobs in the order DECAY, PRE-DELAY, TRAVEL, BREATHE, LOW, HIGH, MOD, MIX, MORPH, X */")
w("static const KnobCap KNOB[ERAS][KNOBS] = {")
for d in data:
    w("    {")
    for k in d["knobs"]:
        w("        { %.2ff, %.2ff, %.2ff, %.2ff, %.3ff, %.3ff, %.3ff, %d, %s }," % (k["cx"], k["cy"], k["r"], k["capx"], k["capy"], k["Rc"], k["e"],
                                                                         STYLE[k["style"]], "true" if k["big"] else "false"))
    w("    },")
w("};\n")
d0 = data[0]
w("struct Spot { float x, y, r; };")
w("/* the LEDs: IN, OUT, then over the footswitches BYPASS, SWELL / FREEZE, DIVE; their colours in each era */")
w("static const Spot LED[5] = { " + ", ".join("{ %.1ff, %.1ff, 7.2f }" % (l["x"], l["y"]) for l in d0["leds"]) + " };")
w("static const float LED_COL[ERAS][5][3] = {")
for d in data:
    w("    { " + ", ".join("{ %.3ff, %.3ff, %.3ff }" % tuple(l["col"]) for l in d["leds"]) + " },")
w("};")
w("static const Spot BUTTON[3] = { " + ", ".join("{ %.1ff, %.1ff, %.1ff }" % (b["x"], b["y"], b["r"]) for b in d0["buttons"]) + " };   /* PREV, NEXT, SAVE */")
w("static const Spot FOOT[3] = { " + ", ".join("{ %.1ff, %.1ff, %.1ff }" % (b["x"], b["y"], b["r"]) for b in d0["foot"]) + " };      /* BYPASS, SWELL / FREEZE, DIVE */")
s = d0["studio"]
w("static const Spot STUDIO = { %.1ff, %.1ff, %.1ff };" % (s["x"], s["y"], s["r"]))
m = d0["modesw"]
w("static const Spot ERA_SWITCH = { %.1ff, %.1ff, %.1ff };" % (m["x"], m["y"], m["r"]))
w("/* the ERA switch's positions (its dots), KLAR .. STERNSTAUB */")
w("static const Spot ERA_DOT[ERAS] = { " + ", ".join("{ %.1ff, %.1ff, 3.0f }" % (l[1], l[2]) for l in m["labels"]) + " };")
dp = d0["display"]
w("struct Box { float x, y, w, h; };")
w("static const Box DISPLAY = { %.1ff, %.1ff, %.1ff, %.1ff };" % (dp["x0"], dp["y0"], dp["x1"] - dp["x0"], dp["y1"] - dp["y0"]))
w("static const float DISPLAY_COL[ERAS][3] = { " + ", ".join("{ %.3ff, %.3ff, %.3ff }" % tuple(d["display"]["col"]) for d in data) + " };")
t = d0["tabs"]
w("/* the sections' names (a click zooms) */")
for k in ("SPACE", "MORPH", "TONE"):
    w("static const Box TAB_%s = { %.1ff, %.1ff, %.1ff, %.1ff };" % (k, *t[k]))
w("\n} // namespace tz_layout")
open(os.path.join(root, "src", "Layout.h"), "w").write("\n".join(o) + "\n")
print("wrote src/Layout.h")
