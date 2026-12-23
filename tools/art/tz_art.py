#!/usr/bin/env python3
"""TIMEZONE's panel pictures, one per era. A heightfield renderer: every part is a height and a material (lacquer,
powder coat, chrome, coloured plastic, frosted plastic, mother of pearl, glass, ink), lit by one desk lamp above the
panel's top left, seen from the player's eye, the shiny parts mirroring a room; dust and smudges only on the bare
panel. The knobs are seen a little from the front (their knurled sides show), each one its own.
  python3 tz_art.py ERA OUT.png [scale]                 a preview (1800 x 1120, made at the scale and averaged down)
  TZ_PLUGIN=1 python3 tz_art.py ERA art/era.jpg 2.5      for the plugin: no pointers, no lit LEDs, no display text (the
                                                         plugin draws those), at 2.5 x, with art/era.json beside it
then  python3 tools/art/make_layout.py  (src/Layout.h from the JSON files).
ERA: KLAR, NEON, KONFETTI, CHROM, STERNSTAUB. Needs numpy, scipy, opencv, pillow, scikit-image; about 5 GB of memory
at 2.5 x (the lighting is done in strips)."""
import sys, math, os, json
import numpy as np
import cv2
from PIL import Image, ImageDraw, ImageFont

MODE = sys.argv[1] if len(sys.argv) > 1 else "NEON"
OUT = sys.argv[2] if len(sys.argv) > 2 else f"{MODE.lower()}.png"
S = float(sys.argv[3]) if len(sys.argv) > 3 else 2.0
W0, H0 = 1800, 1120
PLUGIN = os.environ.get("TZ_PLUGIN") == "1"   # (for the plugin: no pointers, no lit LEDs, no display text)
LAYOUT = {"knobs": [], "mode": MODE}
W, H = int(W0 * S), int(H0 * S)
rng = np.random.default_rng({"KLAR": 5, "NEON": 7, "KONFETTI": 9, "CHROM": 13, "STERNSTAUB": 11}[MODE])

HERE = os.path.dirname(os.path.abspath(__file__))
FS = os.path.join(HERE, "..", "..", "fonts") + "/"
F_BOLD = FS + "SpaceGrotesk-Bold.ttf"
F_MED = FS + "SpaceGrotesk-Medium.ttf"
F_MONO = FS + "JetBrainsMono-Bold.ttf"
F_MONT = os.path.join(HERE, "fonts", "Montserrat-wght.ttf")

yy, xx = np.mgrid[0:H, 0:W].astype(np.float32)
xx /= S; yy /= S                                    # all geometry in design units (1800 x 1120)


def font(path, size, var=None):
    f = ImageFont.truetype(path, int(size * S))
    if var:
        try:
            f.set_variation_by_name(var)
        except Exception:
            pass
    return f


def blur(a, sig):
    sig = sig * S
    if sig <= 0.01:
        return a
    return cv2.GaussianBlur(a, (0, 0), sig)


def noise(sig, seed=0, amp=1.0):
    r = np.random.default_rng(seed).standard_normal((H, W)).astype(np.float32)
    n = blur(r, sig)
    return n / (n.std() + 1e-6) * amp


def smooth(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


# ---------------------------------------------------------------- the maps
Hm = np.zeros((H, W), np.float32)                   # height (design units)
alb = np.zeros((H, W, 3), np.float32)
metal = np.zeros((H, W), np.float32)                # 1: chrome
ks = np.zeros((H, W), np.float32)                   # lamp highlight strength
gl = np.full((H, W), 30.0, np.float32)              # highlight exponent
coat = np.zeros((H, W), np.float32)                 # clear coat reflection of the room
emis = np.zeros((H, W, 3), np.float32)
free = np.zeros((H, W), np.float32)                 # bare panel (dust, smudges allowed)
flake = np.zeros((H, W), np.float32)                # metallic flakes
onrm = np.zeros((H, W, 3), np.float32)              # normals given by a part (its true shape)
ow = np.zeros((H, W), np.float32)
aniso = np.zeros((H, W), np.float32)                # spun metal: its rings' direction
tang = np.zeros((H, W, 2), np.float32)


def put(mask, h=None, a=None, m=None, k=None, g=None, c=None):
    """write a part where mask (0..1, soft) - height takes the max"""
    sel = mask > 0.001
    mk = mask[..., None]
    if h is not None:
        Hm[sel] = np.maximum(Hm[sel], h[sel] if np.ndim(h) else h)
    if a is not None:
        aa = np.broadcast_to(np.asarray(a, np.float32), alb.shape) if np.ndim(a) <= 1 else a
        alb[:] = alb * (1 - mk) + aa * mk
    for arr, v in ((metal, m), (ks, k), (gl, g), (coat, c)):
        if v is not None:
            vv = v if np.ndim(v) else np.float32(v)
            arr[:] = arr * (1 - mask) + vv * mask


# ---------------------------------------------------------------- the box
X0, Y0, X1, Y1, RAD = 40, 34, 1760, 1086, 46


def rrect_sd(x0, y0, x1, y1, r):
    cx, cy = (x0 + x1) / 2, (y0 + y1) / 2
    qx = np.abs(xx - cx) - ((x1 - x0) / 2 - r)
    qy = np.abs(yy - cy) - ((y1 - y0) / 2 - r)
    return np.hypot(np.maximum(qx, 0), np.maximum(qy, 0)) + np.minimum(np.maximum(qx, qy), 0) - r


sd_box = rrect_sd(X0, Y0, X1, Y1, RAD)
inside = smooth(1.0 / S, -1.0 / S, sd_box)
BEV = 16.0
din = np.clip(-sd_box / BEV, 0, 1)
box_h = 40 * np.sqrt(np.clip(1 - (1 - din) ** 2, 0, 1)) * inside
# the pedalboard: the loop side of the velcro
velc = noise(0.6, 3) * 0.5 + noise(2.0, 4) * 0.4
Hm[:] = velc * 0.6
alb[:] = (0.020 + 0.006 * velc)[..., None] * np.array([1, 1, 1.05], np.float32)
ks[:] = 0.05; gl[:] = 6
Hm[:] = np.maximum(Hm, box_h)

# the panel's paint
if MODE in ("NEON", "KLAR", "KONFETTI"):
    tex = noise(0.7, 21, 0.10) + noise(3, 22, 0.05)            # fine powder-coat grain
    base = {"NEON": [0.020, 0.019, 0.022], "KLAR": [0.021, 0.023, 0.026], "KONFETTI": [0.030, 0.028, 0.034]}[MODE]
    put(inside, h=box_h + tex, a=np.array(base, np.float32), m=0, k=0.16, g=14, c=0.0)
elif MODE == "CHROM":
    # holographic liquid chrome: a chrome lacquer whose film runs in flowing bands of colour; the surface itself not
    # quite flat (a poured, molten look) so the room swims in it
    wx_ = xx + noise(90, 41, 60) ; wy_ = yy + noise(90, 42, 60)
    flow = np.sin(wx_ * 0.010 + noise(140, 43, 2.2)) + 0.6 * np.sin(wy_ * 0.013 + noise(60, 44, 1.2))
    film = flow * 1.6 + noise(30, 45, 0.6)
    holo = np.stack([0.5 + 0.5 * np.sin(film), 0.5 + 0.5 * np.sin(film + 2.1), 0.5 + 0.5 * np.sin(film + 4.2)], -1).astype(np.float32)
    edge = np.clip(np.abs(np.gradient(flow, axis=1)) * 40 / S + np.abs(np.gradient(flow, axis=0)) * 40 / S, 0, 1)
    chromeb = np.array([0.80, 0.81, 0.84], np.float32)
    strength = (0.14 + 0.36 * smooth(0.4, 0.95, np.abs(np.sin(film * 0.5))))[..., None]
    colc = chromeb * (1 - strength) + holo * strength * 0.95
    ripple = noise(60, 46, 0.55) + noise(20, 47, 0.08)
    put(inside, h=box_h + ripple, a=colc, m=1.0, k=1.0, g=200, c=0.0)
    aniso[:] = 0
else:
    # metallic flake lacquer, dusk: dusty rose at the top left to blue at the bottom right
    t = np.clip((xx / W0) * 0.55 + (yy / H0) * 0.65 - 0.1, 0, 1)
    t = t + noise(160, 31, 0.05)
    rose = np.array([0.30, 0.13, 0.20], np.float32)
    mauve = np.array([0.17, 0.10, 0.24], np.float32)
    blue = np.array([0.045, 0.07, 0.20], np.float32)
    t3 = t[..., None]
    col = np.where(t3 < 0.5, rose * (1 - t3 * 2) + mauve * (t3 * 2), mauve * (2 - t3 * 2) + blue * (t3 * 2 - 1))
    col = col * (0.85 + 0.15 * noise(40, 32)[..., None] * 0.3)
    peel = noise(3.0, 33, 0.014)                                 # orange peel under the clear coat
    put(inside, h=box_h + peel, a=col, m=0, k=0.010, g=3000, c=1.0)
    fl = np.random.default_rng(34).random((H, W)).astype(np.float32)
    flake[:] = (fl > 0.97).astype(np.float32) * inside * 0.55
free[:] = (np.clip(-sd_box - 8, 0, 1)) * inside
panel_h = Hm.copy()

# ---------------------------------------------------------------- the ink (silkscreen) layers
ink_layers = []          # (PIL L image, colour, raised)


def new_ink():
    return Image.new("L", (W, H), 0)


def draw_text(img, xy, text, f, anchor="mm", spacing=0):
    d = ImageDraw.Draw(img)
    x, y = xy
    if spacing:
        # letter spacing by hand
        widths = [d.textlength(ch, font=f) + spacing * S for ch in text]
        total = sum(widths) - spacing * S
        if anchor[0] == "m":
            sx = x * S - total / 2
        elif anchor[0] == "r":
            sx = x * S - total
        else:
            sx = x * S
        for ch, wdt in zip(text, widths):
            d.text((sx, y * S), ch, font=f, fill=255, anchor="l" + anchor[1])
            sx += wdt
    else:
        d.text((x * S, y * S), text, font=f, fill=255, anchor=anchor)


# ------------------------------------------------------------- the layout
KNOB_SMALL = 56       # radius
L_KNOBS = [("DECAY", 215, 446), ("PRE-DELAY", 445, 446), ("TRAVEL", 215, 668), ("BREATHE", 445, 668)]
R_KNOBS = [("LOW", 1355, 446), ("HIGH", 1585, 446), ("MOD", 1355, 668), ("MIX", 1585, 668)]
MORPH = (900, 490, 100)
XK = (900, 728, 52)
FOOT = [("BYPASS", 360, 972), ("SWELL / FREEZE", 900, 972), ("DIVE", 1440, 972)]
MODESW = (985, 160, 36)
MODES = ["KLAR", "NEON", "KONFETTI", "CHROM", "STERNSTAUB"]
XNAME = {"KLAR": "DENSITY", "NEON": "GATE", "KONFETTI": "REVERSE", "CHROM": "GLITCH", "STERNSTAUB": "GLITTER"}
DISP = (1250, 62, 1700, 168)

if MODE == "KLAR":
    C_LABEL = np.array([0.84, 0.86, 0.88], np.float32)
    C_HEAD = np.array([0.16, 0.80, 0.88], np.float32)
    C_TICK = np.array([0.60, 0.63, 0.66], np.float32)
    C_ACC = np.array([0.16, 0.80, 0.88], np.float32)
elif MODE == "KONFETTI":
    C_LABEL = np.array([0.90, 0.88, 0.82], np.float32)
    C_HEAD = np.array([0.95, 0.56, 0.70], np.float32)
    C_TICK = np.array([0.72, 0.71, 0.68], np.float32)
    C_ACC = np.array([0.45, 0.85, 0.74], np.float32)
elif MODE == "CHROM":
    C_LABEL = np.array([0.035, 0.035, 0.045], np.float32)
    C_HEAD = np.array([0.04, 0.03, 0.07], np.float32)
    C_TICK = np.array([0.06, 0.06, 0.08], np.float32)
    C_ACC = np.array([0.40, 0.015, 0.31], np.float32)
elif MODE == "NEON":
    C_LABEL = np.array([0.80, 0.80, 0.84], np.float32)
    C_HEAD = np.array([0.95, 0.30, 0.62], np.float32)
    C_TICK = np.array([0.62, 0.62, 0.66], np.float32)
    C_ACC = np.array([0.15, 0.78, 0.86], np.float32)
else:
    C_LABEL = np.array([0.90, 0.86, 0.88], np.float32)
    C_HEAD = np.array([0.98, 0.90, 0.95], np.float32)
    C_TICK = np.array([0.82, 0.78, 0.84], np.float32)
    C_ACC = np.array([0.80, 0.86, 1.00], np.float32)

lab = new_ink(); head = new_ink(); tick = new_ink(); acc = new_ink()
fL = font(F_BOLD, 29)
fS = font(F_MED, 14)
fM = font(F_MONO, 22)
fH = font(F_BOLD, 25)


def ticks(img, cx, cy, r0, r1, n=11, wdt=2.2, a0=-135, a1=135, major=(0, 5, 10)):
    d = ImageDraw.Draw(img)
    for i in range(n):
        a = math.radians(a0 + (a1 - a0) * i / (n - 1))
        rr1 = r1 + (4 if i in major else 0)
        p0 = ((cx + r0 * math.sin(a)) * S, (cy - r0 * math.cos(a)) * S)
        p1 = ((cx + rr1 * math.sin(a)) * S, (cy - rr1 * math.cos(a)) * S)
        d.line([p0, p1], fill=255, width=max(1, int(wdt * S)))


for name, cx, cy in L_KNOBS + R_KNOBS:
    draw_text(lab, (cx, cy - KNOB_SMALL - 36), name, fL, spacing=1.2)
    ticks(tick, cx, cy, KNOB_SMALL + 9, KNOB_SMALL + 17)
    draw_text(tick, (cx - 52, cy + 70), "0", fM)
    draw_text(tick, (cx + 54, cy + 70), "10", fM)

# section heads with their rules
def section(img, x0, x1, y, title):
    d = ImageDraw.Draw(img)
    draw_text(img, ((x0 + x1) / 2, y), title, fH, spacing=4)
    tw = len(title) * 21 + 34
    d.line([(x0 * S, y * S), ((x0 + x1) / 2 * S - tw / 2 * S, y * S)], fill=255, width=int(1.6 * S))
    d.line([((x0 + x1) / 2 * S + tw / 2 * S, y * S), (x1 * S, y * S)], fill=255, width=int(1.6 * S))


def tabrect(cx, cy, text, f, spacing):
    d = ImageDraw.Draw(new_ink())
    w_ = (sum(d.textlength(ch, font=f) for ch in text) / S) + spacing * (len(text) - 1)
    return [cx - w_ / 2, cy - 14, w_, 28]
LAYOUT["tabs"] = {"SPACE": tabrect(330, 315, "SPACE", fH, 4), "TONE": tabrect(1470, 315, "TONE", fH, 4),
                  "MORPH": tabrect(900, 490 - 100 - 84, "MORPH", font(F_BOLD, 32), 6)}
section(head, 120, 540, 315, "SPACE")
section(head, 1260, 1680, 315, "TONE")

# MORPH: its scale and the three rooms round it
mx, my, mr = MORPH
ticks(tick, mx, my, mr + 12, mr + 22, n=31, wdt=2.0, major=(0, 15, 30))
draw_text(head, (mx, my - mr - 84), "MORPH", font(F_BOLD, 32), spacing=6)
fR = font(F_BOLD, 24)
for txt, ang in (("PLATE", -135), ("HALL", 0), ("COSMIC", 135)):
    a = math.radians(ang)
    rr = mr + (44 if not ang else 58)
    draw_text(lab, (mx + rr * math.sin(a), my - rr * math.cos(a) + (8 if ang else 0)), txt, fR, spacing=2)
# X: the knob that changes its job
xx_, xy_, xr_ = XK
ticks(tick, xx_, xy_, xr_ + 9, xr_ + 16, n=11)
draw_text(lab, (xx_, xy_ - xr_ - 34), XNAME[MODE], fL, spacing=1.2)
d = ImageDraw.Draw(acc)
cxb, cyb = xx_ - 112, xy_
d.ellipse([(cxb - 19) * S, (cyb - 19) * S, (cxb + 19) * S, (cyb + 19) * S], outline=255, width=int(2 * S))
draw_text(acc, (cxb, cyb + 1), "X", font(F_BOLD, 24))

# the era switch's legend
sx, sy, sr = MODESW
draw_text(head, (sx, sy + sr + 36), "ERA", fH, spacing=5)
mode_pos = {}
for i, m in enumerate(MODES):
    a = math.radians(-90 + 45 * i)
    rr = sr + 24
    px, py = sx + rr * math.sin(a), sy - rr * math.cos(a)
    mode_pos[m] = (a, px, py)
    lx, ly = sx + (sr + 38) * math.sin(a), sy - (sr + 38) * math.cos(a)
    anc = "rm" if i < 2 else ("mb" if i == 2 else "lm")
    if i == 2:
        ly -= 0
    draw_text(lab if m != MODE else acc, (lx, ly), m, fM, anchor=anc)
    d = ImageDraw.Draw(tick)
    d.ellipse([(px - 2.5) * S, (py - 2.5) * S, (px + 2.5) * S, (py + 2.5) * S], fill=255)

# the footswitches' legends
for name, cx, cy in FOOT:
    draw_text(head, (cx, cy - 158), name, font(F_BOLD, 30), spacing=2)
sub = {"BYPASS": "TRAILS RING OUT", "SWELL / FREEZE": "TAP: SWELL  HOLD: FREEZE", "DIVE": "HOLD: TAPE STOP"}
for name, cx, cy in FOOT:
    draw_text(tick, (cx, cy - 123), sub[name], fM, spacing=1)

# the header
draw_text(tick, (110, 214), "STEREO REVERB  //  FIVE ERAS", fM, anchor="lm", spacing=1.5)
draw_text(tick, (DISP[2], DISP[3] + 20), "PRESET - CLICK FOR THE LIST", fM, anchor="rm", spacing=1)
for i, t in enumerate(("PREV", "NEXT", "SAVE")):
    draw_text(tick, (1300 + i * 90, 276), t, fM)
for i, t in enumerate(("IN", "OUT")):
    draw_text(tick, (1590 + i * 74, 276), t, fM)
draw_text(tick, (110, 1049), "RIGHT CLICK ANY KNOB: MIDI LEARN", fM, anchor="lm", spacing=1)
draw_text(tick, (1498, 1049), "STUDIO", fM, anchor="rm", spacing=1)
draw_text(acc, (1702, 1049), "swtdr34mz", font(F_BOLD, 23), anchor="rm")

# the 80s grid, screen printed in the lower band
grid = new_ink()
if MODE == "NEON":
    d = ImageDraw.Draw(grid)
    hy, vx, vy = 790, 900, 680
    for i in range(-26, 27):
        x_bot = vx + i * 120
        # from the horizon down to the front edge
        t0 = (hy - vy) / (1080 - vy)
        d.line([((vx + (x_bot - vx) * t0) * S, hy * S), (x_bot * S, 1080 * S)], fill=255, width=int(2.0 * S))
    for j in range(1, 14):
        yl = hy + (1080 - hy) * (j / 13) ** 1.9
        d.line([(60 * S, yl * S), (1740 * S, yl * S)], fill=255, width=int(2.0 * S))
    hz = new_ink()
    ImageDraw.Draw(hz).line([(60 * S, hy * S), (1740 * S, hy * S)], fill=255, width=int(3 * S))

# the 90s: a Memphis print in pastels between the parts
memphis = []
if MODE == "KONFETTI":
    pal = [(0.93, 0.55, 0.68), (0.46, 0.82, 0.72), (0.96, 0.80, 0.38), (0.64, 0.56, 0.90), (0.32, 0.70, 0.78)]
    inks = [new_ink() for _ in pal]
    mr_ = np.random.default_rng(55)
    keep_out = [(cx, cy, KNOB_SMALL + 40) for _, cx, cy in L_KNOBS + R_KNOBS] + [(MORPH[0], MORPH[1], MORPH[2] + 50),
                (XK[0], XK[1], XK[2] + 40), (MODESW[0], MODESW[1], 90)] + [(cx, cy, 80) for _, cx, cy in FOOT]
    placed = 0
    tries = 0
    while placed < 70 and tries < 4000:
        tries += 1
        px_, py_ = mr_.uniform(80, 1720), mr_.uniform(70, 1050)
        if any(math.hypot(px_ - a, py_ - b) < rad for a, b, rad in keep_out):
            continue
        if DISP[0] - 20 < px_ < DISP[2] + 20 and DISP[1] - 20 < py_ < DISP[3] + 20:
            continue
        if px_ < 820 and py_ < 255:
            continue
        if 760 < px_ < 1040 and 240 < py_ < 350:           # MORPH's name
            continue
        if 295 < py_ < 350 and (100 < px_ < 560 or 1240 < px_ < 1700):   # the section heads
            continue
        if 1250 < px_ < 1720 and 165 < py_ < 300:          # the preset buttons and their legends
            continue
        if any(abs(px_ - cx) < 190 and cy - 180 < py_ < cy - 95 for _, cx, cy in FOOT):   # the footswitch legends
            continue
        ci = mr_.integers(0, len(pal))
        d = ImageDraw.Draw(inks[ci])
        kind = mr_.choice(["squig", "tri", "circ", "zig", "dash", "dots", "ring"])
        sz = mr_.uniform(12, 26)
        rot = mr_.uniform(0, 6.28)
        lw = int(3.2 * S)
        def P(x, y):
            return ((px_ + x * math.cos(rot) - y * math.sin(rot)) * S, (py_ + x * math.sin(rot) + y * math.cos(rot)) * S)
        if kind == "squig":
            pts = [P(-sz * 1.4 + t * sz * 2.8 / 20, math.sin(t / 20 * 2 * math.pi * 1.5) * sz * 0.35) for t in range(21)]
            d.line(pts, fill=255, width=lw, joint="curve")
        elif kind == "zig":
            pts = [P(-sz * 1.3 + i * sz * 0.52, (sz * 0.3 if i % 2 else -sz * 0.3)) for i in range(6)]
            d.line(pts, fill=255, width=lw)
        elif kind == "tri":
            pts = [P(0, -sz * 0.7), P(sz * 0.65, sz * 0.45), P(-sz * 0.65, sz * 0.45)]
            if mr_.random() < 0.5:
                d.polygon(pts, fill=255)
            else:
                d.line(pts + [pts[0]], fill=255, width=lw)
        elif kind == "circ":
            r_ = sz * 0.45
            d.ellipse([(px_ - r_) * S, (py_ - r_) * S, (px_ + r_) * S, (py_ + r_) * S], fill=255)
        elif kind == "ring":
            r_ = sz * 0.5
            d.ellipse([(px_ - r_) * S, (py_ - r_) * S, (px_ + r_) * S, (py_ + r_) * S], outline=255, width=lw)
        elif kind == "dash":
            d.line([P(-sz * 0.5, 0), P(sz * 0.5, 0)], fill=255, width=int(4.5 * S))
        else:
            for i in range(3):
                for j in range(3):
                    x_, y_ = P((i - 1) * sz * 0.4, (j - 1) * sz * 0.4)
                    d.ellipse([x_ - 2.2 * S, y_ - 2.2 * S, x_ + 2.2 * S, y_ + 2.2 * S], fill=255)
        placed += 1
    memphis = list(zip(inks, pal))

# ---------------------------------------------------------------- the knobs and switches
def disc_r(cx, cy):
    return np.hypot(xx - cx, yy - cy), np.arctan2(xx - cx, -(yy - cy))


def shadow_disc(cx, cy, r, strength=0.6, off=10, soft=10):
    pass   # (the shadows come from the heightfield)


pointer_marks = []   # painted pointer stripes: (mask, colour)


def chrome_knob(cx, cy, r, ang, seed, hk=38, stripe=(0.98, 0.24, 0.62)):
    """a chrome knob: a knurled skirt-less body, a turned fillet, a spun top; the pink line painted on it"""
    rr, th = disc_r(cx, cy)
    rs = np.random.default_rng(seed)
    knurl_n = 36
    rot = rs.uniform(0, 6.28)
    k = 0.5 + 0.5 * np.cos(th * knurl_n + rot)
    r_side = r * (1 - 0.018 * k)                     # the knurls cut the side
    m = smooth(r_side + 0.7, r_side - 0.7, rr)
    # profile: a cone from the panel up to the top, a fillet, a slight dome
    u = np.clip(rr / r, 0, 1.2)
    top = 0.80
    side = hk * np.clip((1 - u) / (1 - top), 0, 1) ** 0.55
    dome = hk + 2.5 * (1 - (u / top) ** 2)
    prof = np.where(u < top, dome, side)
    prof = prof - 0.9 * k * (u > top - 0.02) * (u < 1)          # the knurls' grooves on the slope
    spun = 0.010 * np.sin(rr * 7.0) * (u < top)   # spun rings
    tilt = rs.uniform(-0.6, 0.6) * (xx - cx) / r + rs.uniform(-0.6, 0.6) * (yy - cy) / r
    h = (prof + spun + tilt) * m
    tint = np.array([0.86, 0.86, 0.89], np.float32) * rs.uniform(0.92, 1.0)
    put(m, h=h + Hm * 0 + box_panel(cx, cy), a=tint, m=1.0, k=1.6, g=900, c=0)
    # the pointer: a painted line on the top from the middle to the edge
    a = math.radians(ang)
    dx, dy = math.sin(a), -math.cos(a)
    px = (xx - cx) * dx + (yy - cy) * dy
    py = np.abs(-(xx - cx) * dy + (yy - cy) * dx)
    line = smooth(2.6, 1.6, py) * smooth(r * 0.18, r * 0.24, px) * smooth(r * top * 0.98, r * top * 0.92, px) * m
    put(line, a=np.array(stripe, np.float32), m=0.0, k=0.5, g=80)
    free[:] = free * (1 - smooth(r + 30, r + 6, rr))


def pearl_knob(cx, cy, r, ang, seed, hk=36):
    """mother of pearl in a polished silver skirt: the nacre's bands, its colours shifting with the angle"""
    rr, th = disc_r(cx, cy)
    rs = np.random.default_rng(seed)
    m = smooth(r + 0.7, r - 0.7, rr)
    u = np.clip(rr / r, 0, 1.2)
    skirt_out = 1.0
    skirt_in = 0.86
    # the skirt: a polished bevel ring
    sk = 0.22 * hk + 0.35 * hk * np.clip((1 - u) / (1 - skirt_in), 0, 1) ** 0.7
    # the pearl: a dome inside the skirt, a little proud of it
    pu = np.clip(u / (skirt_in - 0.03), 0, 1)
    dome = hk * (0.62 + 0.38 * np.sqrt(np.clip(1 - pu ** 2, 0, 1)))
    inner = smooth(skirt_in * r - 0.6, skirt_in * r - 2.0, rr)
    h = np.where(inner > 0.5, dome, sk)
    tilt = rs.uniform(-0.5, 0.5) * (xx - cx) / r + rs.uniform(-0.5, 0.5) * (yy - cy) / r
    h = (h + tilt) * m
    silver = np.array([0.83, 0.82, 0.86], np.float32)
    put(m, h=h + box_panel(cx, cy), a=silver, m=1.0, k=1.4, g=600)
    # the nacre
    wx = xx + noise(6, seed, 3) * 1.0
    wy = yy + noise(6, seed + 1, 3) * 1.0
    ang0 = rs.uniform(0, 3.14)
    phase = (wx * math.cos(ang0) + wy * math.sin(ang0)) * 0.35 + noise(2.5, seed + 2, 0.4)
    band = 0.5 + 0.5 * np.sin(phase)
    hue = (wx * math.sin(ang0) - wy * math.cos(ang0)) * 0.05 + noise(8, seed + 3, 1.2) + rs.uniform(0, 6)
    irid = np.stack([0.5 + 0.5 * np.sin(hue), 0.5 + 0.5 * np.sin(hue + 2.1), 0.5 + 0.5 * np.sin(hue + 4.2)], -1)
    pearl = np.array([0.80, 0.77, 0.76], np.float32) * (0.90 + 0.10 * band[..., None])
    pearl = pearl * 0.84 + irid.astype(np.float32) * 0.16 * (0.5 + 0.5 * band[..., None])
    mi = inner * m
    put(mi, a=pearl, m=0.0, k=0.35, g=300, c=0.7)
    flake[:] = np.maximum(flake, (np.random.default_rng(seed + 9).random((H, W)) > 0.994) * mi * 0.6)
    # the pointer: a thin silver inlay
    a = math.radians(ang)
    dx, dy = math.sin(a), -math.cos(a)
    px = (xx - cx) * dx + (yy - cy) * dy
    py = np.abs(-(xx - cx) * dy + (yy - cy) * dx)
    line = smooth(2.0, 1.1, py) * smooth(r * 0.30, r * 0.36, px) * smooth(r * skirt_in * 0.93, r * skirt_in * 0.85, px) * m
    put(line, a=np.array([0.20, 0.17, 0.26], np.float32), m=0.0, k=0.3, g=60)
    free[:] = free * (1 - smooth(r + 30, r + 6, rr))


def box_panel(cx, cy):
    return 40.0


K_OBL = 0.30      # the eye sees the knobs a little from the front: a unit of height shows as 0.3 units of side


def knob3d(cx, cy, r, ang, seed, hk=34, style="chrome", big=False):
    """(for the plugin the knob itself is traced in 3D at run time, src/Metal.cpp: here only its record and its
    footprint kept free of dust - the panel under it is left bare)"""
    if not PLUGIN:
        return _knob3d(cx, cy, r, ang, seed, hk, style, big)
    pad = r * 1.35
    y0, y1 = int(max(0, (cy - pad - K_OBL * hk - 6) * S)), int(min(H, (cy + pad) * S))
    x0, x1 = int(max(0, (cx - pad) * S)), int(min(W, (cx + pad) * S))
    sl = (slice(y0, y1), slice(x0, x1))
    keep = [(a, a[sl].copy()) for a in (Hm, alb, metal, ks, gl, coat, emis, flake, onrm, ow, aniso, tang)]
    _knob3d(cx, cy, r, ang, seed, hk, style, big)
    for a, k in keep:
        a[sl] = k


def _knob3d(cx, cy, r, ang, seed, hk=34, style="chrome", big=False):
    """a real knob: a flange (skirt) at its foot, a knurled body, a cap with a turned chamfer; seen slightly from the
    front so its knurled side shows below the cap. Each one its own: knurl count, phase, tint, tilt, scratches."""
    rs = np.random.default_rng(seed)
    pad = r * 1.35
    y0, y1 = int(max(0, (cy - pad - K_OBL * hk - 6) * S)), int(min(H, (cy + pad) * S))
    x0, x1 = int(max(0, (cx - pad) * S)), int(min(W, (cx + pad) * S))
    sl = (slice(y0, y1), slice(x0, x1))
    X, Y = xx[sl], yy[sl]
    dx = X - cx
    Hl, Al, Ml, Kl, Gl, Cl = Hm[sl], alb[sl], metal[sl], ks[sl], gl[sl], coat[sl]
    Nl, Wl, AN, TG, FR, FL = onrm[sl], ow[sl], aniso[sl], tang[sl], free[sl], flake[sl]

    def lay(m, z, a, n, met, k, g, c=0.0, an=0.0, tg=None):
        m = np.clip(m, 0, 1)
        sel = m > 0.001
        Hl[sel] = np.maximum(Hl[sel], (40 + z)[sel] if np.ndim(z) else 40 + z)
        mk = m[..., None]
        Al[:] = Al * (1 - mk) + np.broadcast_to(a, Al.shape) * mk
        Nl[:] = Nl * (1 - mk) + n * mk
        Wl[:] = np.maximum(Wl, m)
        for arr, v in ((Ml, met), (Kl, k), (Gl, g), (Cl, c), (AN, an)):
            arr[:] = arr * (1 - m) + v * m
        if tg is not None:
            TG[:] = TG * (1 - mk) + tg * mk

    def band(R, z0, z1, flare=0.0):
        """the visible front of an upright (or flared) ring between heights z0 and z1"""
        c = np.sqrt(np.clip(R * R - dx * dx, 0, None))
        inx = smooth(R + 0.6, R - 0.6, np.abs(dx))
        sfr = (cy - K_OBL * z0 + c) - Y
        hgt = K_OBL * (z1 - z0)
        m = inx * smooth(-0.6, 0.6, sfr) * smooth(hgt + 0.6, hgt - 0.6, sfr)
        z = z0 + np.clip(sfr / K_OBL, 0, z1 - z0)
        phi = np.arcsin(np.clip(dx / R, -1, 1))
        return m, z, phi

    def disc(R, z):
        ccy = cy - K_OBL * z
        rr = np.hypot(dx, Y - ccy)
        return smooth(R + 0.6, R - 0.6, rr), rr, ccy

    def side_normal(phi, tilt=0.0):
        n = np.stack([np.sin(phi), np.cos(phi), np.full_like(phi, tilt)], -1)
        return n / np.linalg.norm(n, axis=-1, keepdims=True)

    def spun_t(ccy):
        tx, ty = -(Y - ccy), dx
        tl = np.sqrt(tx * tx + ty * ty) + 1e-4
        return np.stack([tx / tl, ty / tl], -1)

    chrome = np.array([0.90, 0.90, 0.92], np.float32) * rs.uniform(0.93, 1.0)
    chrome = chrome * np.array([1.0, 1.0 - rs.uniform(0, 0.02), 1.0 - rs.uniform(0, 0.04)], np.float32)   # a hint of age
    silver = np.array([0.86, 0.85, 0.89], np.float32) * rs.uniform(0.92, 1.0)
    metal_c = chrome if style == "chrome" else silver
    # what the knob is made of: colour, metal?, highlight, gloss, coat, spun?, pointer colour
    if style == "black":
        MC, MET, KSK, GK, CK, ANK, PTR = np.array([0.028, 0.028, 0.030], np.float32) * rs.uniform(0.9, 1.15), 0.0, 0.40, 35, 0.12, 0.0, np.array([0.92, 0.93, 0.94], np.float32)
    elif style == "plastic":
        pal_k = [(0.93, 0.50, 0.64), (0.40, 0.80, 0.70), (0.96, 0.78, 0.32), (0.60, 0.52, 0.88), (0.28, 0.66, 0.76), (0.95, 0.62, 0.40)]
        MC = np.array(pal_k[seed % len(pal_k)], np.float32) * rs.uniform(0.88, 1.0) * 0.78
        MET, KSK, GK, CK, ANK, PTR = 0.0, 0.7, 70, 0.30, 0.0, np.array([0.97, 0.96, 0.92], np.float32)
    elif style == "frost":
        tints = [(0.50, 0.72, 0.92), (0.62, 0.78, 0.90), (0.60, 0.62, 0.92), (0.50, 0.82, 0.86)]
        MC = np.array(tints[seed % len(tints)], np.float32) * rs.uniform(0.92, 1.0) * 0.70
        MET, KSK, GK, CK, ANK, PTR = 0.0, 1.0, 260, 0.55, 0.0, np.array([0.10, 0.16, 0.42], np.float32)
    else:
        MC, MET, KSK, GK, CK, ANK, PTR = metal_c, 1.0, 1.8, 1500, 0.0, 0.9, np.array([0.95, 0.20, 0.58], np.float32)

    Rs, zs = r * 1.08, 4.5                       # the flange
    Rb = r * (0.84 if style == "chrome" else 0.80)
    Rc = Rb + 0.4                                # the cap (a touch over the body)
    zc = hk
    nk = int(rs.choice([30, 32, 36, 40])) if not big else 60
    kph = rs.uniform(0, 6.28)

    # 1. the flange: its rim, then its top (a shallow cone, spun)
    m, z, phi = band(Rs, 0, zs)
    lay(m, z, MC * 0.92, side_normal(phi, 0.25), MET, KSK * 0.7, GK * 0.4, CK)
    m, rr, ccy = disc(Rs, zs)
    cone = np.clip((Rs - rr) / (Rs - Rb), 0, 1)
    radial = np.stack([dx / (rr + 1e-4), (Y - ccy) / (rr + 1e-4)], -1)
    nt = np.concatenate([radial * 0.18, np.ones_like(rr)[..., None]], -1)
    nt /= np.linalg.norm(nt, axis=-1, keepdims=True)
    # a fine engraved index ring on the flange's top
    groove = smooth(1.2, 0.4, np.abs(rr - (Rb + Rs) / 2 - 1.5))
    lay(m, zs + 1.5 * cone, MC * (1 - 0.35 * groove)[..., None], nt, MET, KSK * 0.8, GK * 0.6, CK, an=0.8 * ANK / 0.9 if style in ("chrome", "pearl") else 0.0, tg=spun_t(ccy))

    # 2. the body: knurled, its grooves catching the light one by one
    zb0, zb1 = zs + 1.5, zc - 3.0
    m, z, phi = band(Rb, zb0, zb1)
    k = np.cos(phi * nk / 2 * 2 + kph)                                   # nk ridges round the full turn
    ridge = 0.5 + 0.5 * k
    phin = phi + 0.22 * np.sin(phi * nk + kph)
    a_body = MC * (0.55 + 0.45 * ridge)[..., None]
    if style == "pearl":
        a_body = silver * (0.55 + 0.45 * ridge)[..., None]
    lay(m, z, a_body, side_normal(phin, 0.45), MET if style != "pearl" else 1.0, KSK * 0.7, GK * 0.3, CK * 0.5)
    if style == "frost":
        # light through the frosted plastic: its lower edge glows a little
        EM = emis[sl]
        EM[:] += (m * 0.10)[..., None] * MC
    # a little set screw in the body's front, turned the knob's own way
    sa = math.radians(ang + 180 + rs.uniform(-30, 30))
    if -80 < math.degrees(math.atan2(math.sin(sa), math.cos(sa))) < 80 and False:
        pass

    # 3. the cap: a turned chamfer, then the top
    e = max(2.2, r * 0.07)
    m, rr, ccy = disc(Rc, zc)
    u = np.clip((rr - (Rc - e)) / e, 0, 1)
    radial = np.stack([dx / (rr + 1e-4), (Y - ccy) / (rr + 1e-4)], -1)
    tilt = np.tilt = u * 0.85
    ncap = np.concatenate([radial * np.sin(tilt)[..., None], np.cos(tilt)[..., None]], -1)
    t_sl = (rs.uniform(-0.03, 0.03), rs.uniform(-0.03, 0.03))           # no two sit dead level
    ncap[..., 0] += t_sl[0]; ncap[..., 1] += t_sl[1]
    if style == "pearl":
        # a silver bezel ring, the pearl dome inside it
        inner = Rc - e - r * 0.06
        pu = np.clip(rr / inner, 0, 1)
        dome = np.sqrt(np.clip(1 - pu ** 2, 0, 1))
        nd = np.concatenate([radial * (pu / np.sqrt(np.clip(1 - 0.75 * pu ** 2, 0.05, 1)))[..., None] * 0.55, np.ones_like(pu)[..., None]], -1)
        nd /= np.linalg.norm(nd, axis=-1, keepdims=True)
        ncap /= np.linalg.norm(ncap, axis=-1, keepdims=True)
        lay(m, zc - 2 * u, silver, ncap, 1.0, 1.6, 1200, an=0.6, tg=spun_t(ccy))
        mi = smooth(inner + 0.6, inner - 0.6, rr) * m
        # the nacre: fine wavy layers, their colour turning with the angle you see them at
        # the nacre: silky fibres in patches, each patch its own direction; the colour turning with the angle
        silk = np.zeros_like(X)
        for j in range(3):
            silk += fibres(X.shape, seed * 7 + j, rs.uniform(0, 180), 10.0 / (j + 1), 1.8 / (j + 1)) * (0.6 ** j)
        patches = noise_l(sl, 7, seed + 4, 1.0)
        bandv = np.clip(0.5 + 0.25 * silk + 0.30 * patches, 0, 1)
        hue = noise_l(sl, 9, seed + 3, 1.6) + 0.8 * silk + rs.uniform(0, 6) + pu * 2.4
        irid = np.stack([0.5 + 0.5 * np.sin(hue), 0.5 + 0.5 * np.sin(hue + 2.1), 0.5 + 0.5 * np.sin(hue + 4.2)], -1)
        base = np.array([0.84, 0.81, 0.79], np.float32) * rs.uniform(0.95, 1.02)
        pearl = base * (0.86 + 0.14 * bandv[..., None]) * 0.80 + irid.astype(np.float32) * 0.20 * (0.3 + 0.7 * bandv[..., None])
        lay(mi, zc + 3.0 * dome, pearl, nd, 0.0, 0.5, 600, c=0.8)
        FL[:] = np.maximum(FL, (np.random.default_rng(seed + 9).random(FL.shape) > 0.996) * mi * 0.5)
        # the pointer: a silver inlay in the pearl
        a = math.radians(ang); ddx, ddy = math.sin(a), -math.cos(a)
        px = dx * ddx + (Y - ccy) * ddy
        py = np.abs(-dx * ddy + (Y - ccy) * ddx)
        ln = smooth(1.6, 0.9, py) * smooth(inner * 0.25, inner * 0.32, px) * smooth(inner * 0.97, inner * 0.90, px) * mi
        if not PLUGIN:
            lay(ln, zc + 3.0 * dome, silver, nd, 1.0, 1.8, 1500)
        eng = 0 * smooth(2.6, 1.6, py) * (1 - smooth(1.6, 0.9, py)) * smooth(inner * 0.25, inner * 0.32, px) * smooth(inner * 0.97, inner * 0.90, px) * mi
        if not PLUGIN:
            Al[:] = Al * (1 - 0.6 * eng[..., None])
    else:
        ncap /= np.linalg.norm(ncap, axis=-1, keepdims=True)
        capc = MC
        if style in ("plastic", "black", "frost"):
            ga, gn = {"plastic": (0.015, 0.006), "black": (0.02, 0.0), "frost": (0.03, 0.015)}[style]
            grain = noise_l(sl, 0.8, seed + 20, ga)
            capc = MC * (1 + grain)[..., None]
            ncap[..., 0] += noise_l(sl, 1.0, seed + 21, gn)
            ncap[..., 1] += noise_l(sl, 1.0, seed + 22, gn)
            ncap /= np.linalg.norm(ncap, axis=-1, keepdims=True)
        lay(m, zc - 2 * u, capc, ncap, MET, KSK, GK, CK, an=ANK * (1 - u), tg=spun_t(ccy))
        if style == "frost":
            # the light inside the frosted plastic: brighter towards the lamp's side and in the chamfer
            EMc = emis[sl]
            lit_ = (0.05 + 0.08 * u + 0.04 * np.clip(-(dx + (Y - ccy)) / Rc, 0, 1)) * m
            EMc[:] += lit_[..., None] * MC
        # the pointer: a groove cut into the cap, filled with pink enamel, its walls catching the lamp
        a = math.radians(ang); ddx, ddy = math.sin(a), -math.cos(a)
        px = dx * ddx + (Y - ccy) * ddy
        py = -dx * ddy + (Y - ccy) * ddx
        L0, L1, wdt = (Rc - e) * 0.20, (Rc - e) * 0.96, (1.9 if not big else 2.6)
        along = smooth(L0, L0 + 1.0, px) * smooth(L1, L1 - 1.0, px)
        ln = smooth(wdt + 0.5, wdt - 0.5, np.abs(py)) * along * m
        if PLUGIN:
            ln = ln * 0
        lay(ln, zc - 0.6, PTR, np.stack([np.zeros_like(px), np.zeros_like(px), np.ones_like(px)], -1), 0.0, 0.8, 200, c=0.6)
        wall = smooth(wdt + 1.4, wdt + 0.4, np.abs(py)) * (1 - smooth(wdt + 0.5, wdt - 0.5, np.abs(py))) * along * m
        nw = np.stack([-np.sign(py) * (-ddy) * 0.7, -np.sign(py) * ddx * 0.7, np.full_like(py, 0.7)], -1)
        if not PLUGIN:
            lay(wall, zc - 0.3, MC * 0.8, nw, MET, KSK * 0.8, GK * 0.4, CK)
        # a few hairline scratches across the spun top
        for _ in range(rs.integers(1, 4) if style == "chrome" else 0):
            sa_ = rs.uniform(0, 6.28); sr_ = rs.uniform(0.15, 0.7) * (Rc - e); sl_ = rs.uniform(4, 14)
            p0 = np.array([cx + sr_ * math.cos(sa_), cy - K_OBL * zc + sr_ * math.sin(sa_)])
            dvec = np.array([math.cos(sa_ + rs.uniform(1, 2)), math.sin(sa_ + rs.uniform(1, 2))])
            qx, qy = X - p0[0], Y - p0[1]
            t_ = np.clip(qx * dvec[0] + qy * dvec[1], 0, sl_)
            dd = np.hypot(qx - t_ * dvec[0], qy - t_ * dvec[1])
            scr = smooth(0.7, 0.2, dd) * m * (1 - u)
            AN[:] = AN * (1 - scr)
            Al[:] = Al * (1 - 0.25 * scr[..., None]) + 0.25 * scr[..., None]
    LAYOUT["knobs"].append({"cx": cx, "cy": cy, "r": r, "hk": hk, "capx": cx, "capy": cy - K_OBL * zc, "Rc": Rc, "e": e,
                            "style": style, "big": bool(big), "ang": ang})
    # the panel round it: no dust in the knob's footprint
    rr0 = np.hypot(dx, Y - cy)
    FR[:] = FR * (1 - smooth(Rs + 26, Rs + 6, rr0))


def fibres(shape, seed, angle, length, width):
    """streaky noise: blurred long one way, short the other, turned to the angle"""
    big = int(max(shape) * 1.5) + 4
    r_ = np.random.default_rng(seed).standard_normal((big, big)).astype(np.float32)
    n = cv2.GaussianBlur(r_, (0, 0), sigmaX=length * S, sigmaY=max(0.4, width) * S)
    M = cv2.getRotationMatrix2D((big / 2, big / 2), angle, 1.0)
    n = cv2.warpAffine(n, M, (big, big))
    y0 = (big - shape[0]) // 2; x0 = (big - shape[1]) // 2
    n = n[y0:y0 + shape[0], x0:x0 + shape[1]]
    return n / (n.std() + 1e-6)


def noise_l(sl, sig, seed, amp):
    sh = (sl[0].stop - sl[0].start, sl[1].stop - sl[1].start)
    r_ = np.random.default_rng(seed).standard_normal(sh).astype(np.float32)
    n = cv2.GaussianBlur(r_, (0, 0), sig * S)
    return n / (n.std() + 1e-6) * amp


STYLE = {"KLAR": "black", "NEON": "chrome", "KONFETTI": "plastic", "CHROM": "frost", "STERNSTAUB": "pearl"}[MODE]
angles = [-60, 15, 95, -20, 40, -95, 10, 70]
for i, (name, cx, cy) in enumerate(L_KNOBS + R_KNOBS):
    knob3d(cx, cy, KNOB_SMALL, angles[i] + rng.uniform(-4, 4), 100 + i, hk=30 + rng.uniform(-1, 1), style=STYLE)
knob3d(mx, my, mr, -38, 300, hk=46, style=STYLE, big=True)
knob3d(xx_, xy_, xr_, 30, 301, hk=28, style=STYLE)

# the era switch: a chicken-head pointer on a skirt
a_mode = mode_pos[MODE][0]
rr, th = disc_r(sx, sy)
m = smooth(sr + 0.7, sr - 0.7, rr)
hsk = (14 + 6 * np.clip(1 - rr / sr, 0, 1) ** 0.5) * m
# the pointer bar
dx, dy = math.sin(a_mode), -math.cos(a_mode)
px = (xx - sx) * dx + (yy - sy) * dy
py = -(xx - sx) * dy + (yy - sy) * dx
wdt = 9 - 4 * np.clip(px / (sr + 12), 0, 1) + 5 * np.clip(-px / sr, 0, 1)
bar = smooth(wdt + 0.7, wdt - 0.7, np.abs(py)) * smooth(sr + 13, sr + 11, px) * smooth(-sr * 0.8 - 1, -sr * 0.8 + 1, px)
hb = (30 - 0.06 * np.abs(px)) * np.sqrt(np.clip(1 - (py / (wdt + 0.5)) ** 2, 0, 1)) * 0.5 + 18
sel = np.maximum(m, bar)
hsel = np.maximum(hsk, hb * bar)
if MODE in ("NEON", "KLAR", "KONFETTI"):
    swc = {"NEON": [0.025, 0.024, 0.028], "KLAR": [0.025, 0.026, 0.028], "KONFETTI": [0.80, 0.62, 0.22]}[MODE]
    put(sel, h=40 + hsel, a=np.array(swc, np.float32), m=0, k=0.9, g=120, c=0.4)
    # its line
    ln = smooth(1.8, 1.0, np.abs(py)) * smooth(4, 6, px) * smooth(sr + 9, sr + 6, px) * bar
    lc = {"NEON": [0.95, 0.3, 0.6], "KLAR": [0.16, 0.80, 0.88], "KONFETTI": [0.97, 0.96, 0.92]}[MODE]
    put(ln, a=np.array(lc, np.float32), k=0.3, g=40)
else:
    put(sel, h=40 + hsel, a=np.array([0.82, 0.81, 0.85], np.float32), m=1.0, k=1.4, g=600)
free[:] = free * (1 - smooth(sr + 30, sr + 6, rr))

# the small buttons (preset) and their caps
for i in range(3):
    cx, cy = 1300 + i * 90, 232
    rr, th = disc_r(cx, cy)
    m = smooth(21.7, 20.3, rr)
    ring = smooth(25.5, 24.5, rr) * (1 - m)
    put(ring, h=40 + 2.0 * ring, a=np.array([0.7, 0.7, 0.72], np.float32), m=1.0, k=1.0, g=300)
    cap = 40 + 7 + 2.5 * np.sqrt(np.clip(1 - (rr / 21) ** 2, 0, 1))
    if MODE in ("NEON", "KLAR"):
        put(m, h=cap, a=np.array([0.03, 0.03, 0.035], np.float32), m=0, k=0.8, g=150, c=0.5)
    elif MODE == "KONFETTI":
        bc = [(0.72, 0.40, 0.50), (0.34, 0.62, 0.55), (0.75, 0.60, 0.25)][i]
        put(m, h=cap, a=np.array(bc, np.float32), m=0, k=0.7, g=80, c=0.3)
    elif MODE == "CHROM":
        put(m, h=cap, a=np.array([0.55, 0.62, 0.72], np.float32), m=0, k=1.0, g=260, c=0.6)
    else:
        put(m, h=cap, a=np.array([0.86, 0.80, 0.84], np.float32), m=0, k=1.0, g=300, c=0.8)
    free[:] = free * (1 - smooth(40, 26, rr))

# the STUDIO button (every parameter on faders)
STUDIO = (1534, 1048)
rr, th = disc_r(*STUDIO)
m = smooth(17.7, 16.3, rr)
ring = smooth(21.0, 20.0, rr) * (1 - m)
put(ring, h=40 + 1.6 * ring, a=np.array([0.7, 0.7, 0.72], np.float32), m=1.0, k=1.0, g=300)
capc = {"NEON": [0.03, 0.03, 0.035], "KLAR": [0.03, 0.03, 0.035], "KONFETTI": [0.60, 0.52, 0.80], "CHROM": [0.55, 0.62, 0.72],
        "STERNSTAUB": [0.86, 0.80, 0.84]}[MODE]
put(m, h=40 + 5 + 2.0 * np.sqrt(np.clip(1 - (rr / 17) ** 2, 0, 1)), a=np.array(capc, np.float32), m=0, k=0.8, g=150, c=0.5)
free[:] = free * (1 - smooth(31, 21, rr))
LAYOUT["studio"] = {"x": STUDIO[0], "y": STUDIO[1], "r": 17}
LAYOUT["buttons"] = [{"x": 1300 + i * 90, "y": 232, "r": 21} for i in range(3)]
LAYOUT["foot"] = [{"name": n, "x": cx, "y": cy, "r": 27} for n, cx, cy in FOOT]
LAYOUT["modesw"] = {"x": MODESW[0], "y": MODESW[1], "r": MODESW[2], "labels": [[m_, float(mode_pos[m_][1]), float(mode_pos[m_][2])] for m_ in MODES]}

# ---------------------------------------------------------------- LEDs (lit or not) in chrome bezels
leds = []
if MODE == "NEON":
    LEDC = {"on": np.array([1.0, 0.2, 0.6]), "cy": np.array([0.2, 0.9, 1.0])}
elif MODE == "KLAR":
    LEDC = {"on": np.array([0.2, 0.9, 1.0]), "cy": np.array([0.2, 0.9, 1.0])}
elif MODE == "KONFETTI":
    LEDC = {"on": np.array([0.4, 1.0, 0.7]), "cy": np.array([1.0, 0.5, 0.7])}
elif MODE == "CHROM":
    LEDC = {"on": np.array([0.35, 0.55, 1.0]), "cy": np.array([0.35, 0.55, 1.0])}
else:
    LEDC = {"on": np.array([0.75, 0.80, 1.0]), "cy": np.array([1.0, 0.70, 0.90])}
led_list = [(1590, 232, 1.0, "cy"), (1664, 232, 1.0, "cy"),
            (360, 885, 1.0, "on"), (900, 885, 0.0, "on"), (1440, 885, 0.0, "on")]
if PLUGIN:
    led_list = [(a, b, 0.0, c) for a, b, _, c in led_list]
LAYOUT["leds"] = [{"x": a, "y": b, "col": [float(v) for v in LEDC[c]]} for a, b, _, c in led_list]
for cx, cy, on, ck in led_list:
    rr, _ = disc_r(cx, cy)
    bez = smooth(12.5, 11.5, rr)
    put(bez, h=40 + 4 * np.clip(1 - np.abs(rr - 9.5) / 3, 0, 1) + 1, a=np.array([0.8, 0.8, 0.83], np.float32), m=1, k=1.2, g=500)
    lens = smooth(7.7, 6.8, rr)
    col = np.asarray(LEDC[ck], np.float32)
    dome = 40 + 3 + 3 * np.sqrt(np.clip(1 - (rr / 7.2) ** 2, 0, 1))
    put(lens, h=dome, a=col * (0.25 if on else 0.10), m=0, k=1.4, g=900, c=0.6)
    if on:
        hot = np.clip(1 - rr / 7.0, 0, 1) ** 0.8 * lens
        emis[:] += hot[..., None] * (col * 1.6 + 0.6)[None, None, :] * on
    leds.append((cx, cy, on, col))
    free[:] = free * (1 - smooth(26, 14, rr))

# ---------------------------------------------------------------- the footswitches (3PDT, chrome)
def footswitch(cx, cy, seed):
    rs = np.random.default_rng(seed)
    rr, th = disc_r(cx, cy)
    # washer
    wsh = smooth(52.7, 51.3, rr)
    hw = 2.6 * wsh
    # hex nut, turned chamfer
    rot = rs.uniform(0, 1.0)
    ang = np.arctan2(yy - cy, xx - cx) - rot
    sector = np.mod(ang + math.pi / 6, math.pi / 3) - math.pi / 6
    hexd = rr * np.cos(sector)
    nut = smooth(41.5, 40.5, hexd)
    hn = (2.6 + 12.0 - np.clip((rr - 38.5) * 1.3, 0, 12)) * nut
    hn = np.maximum(hn, 0) * nut
    # the bushing with its threads
    bus = smooth(31.5, 30.5, rr)
    hbus = (16 + 6 * np.clip(1 - (rr - 26) / 5, 0, 1) - 0.5 * (0.5 + 0.5 * np.sin(rr * 5))) * bus
    # the knurled cap's skirt and its dome
    capr = 27
    knurl = 0.5 + 0.5 * np.cos(th * 44)
    capm = smooth(capr + 0.7 - 0.6 * knurl, capr - 0.7 - 0.6 * knurl, rr)
    u = np.clip(rr / capr, 0, 1)
    hc = 30 + 18 * np.sqrt(np.clip(1 - u ** 2.2, 0, 1)) - 1.2 * knurl * (u > 0.82)
    h = np.maximum.reduce([hw, hn, hbus, hc * capm])
    m = np.maximum.reduce([wsh, nut, bus, capm])
    if not PLUGIN:      # (for the plugin the footswitch is traced in 3D at run time, src/Metal.cpp)
        put(m, h=40 + h, a=np.array([0.88, 0.88, 0.9], np.float32) * rs.uniform(0.94, 1.0), m=1.0, k=2.0, g=1200)
    # boot scuffs round it on the panel
    sc = np.zeros((H, W), np.float32)
    for _ in range(30):
        a = rs.uniform(0, 6.28)
        r0 = rs.uniform(58, 130)
        L = rs.uniform(8, 30)
        x0, y0 = cx + r0 * math.cos(a), cy + r0 * math.sin(a)
        b = a + math.pi / 2 + rs.uniform(-0.5, 0.5)
        pts = [(x0 * S, y0 * S), ((x0 + L * math.cos(b)) * S, (y0 + L * math.sin(b)) * S)]
        img = Image.new("L", (W, H), 0)
        ImageDraw.Draw(img).line(pts, fill=int(rs.uniform(60, 160)), width=max(1, int(S * 1.2)))
        sc = np.maximum(sc, np.asarray(img, np.float32) / 255)
    scuffs.append(sc * (1 - m))
    free[:] = free * (1 - smooth(70, 54, rr))


scuffs = []
for i, (name, cx, cy) in enumerate(FOOT):
    footswitch(cx, cy, 500 + i)

# ---------------------------------------------------------------- corner screws
for i, (cx, cy) in enumerate(((72, 66), (1728, 66), (72, 1054), (1728, 1054))):
    rr, th = disc_r(cx, cy)
    m = smooth(9.7, 8.3, rr)
    h = 40 + 3.5 * np.sqrt(np.clip(1 - (rr / 9) ** 2, 0, 1))
    a = th + i * 0.7
    slot = (smooth(1.6, 0.8, np.abs(rr * np.sin(a))) + smooth(1.6, 0.8, np.abs(rr * np.cos(a)))).clip(0, 1) * smooth(6, 4, rr)
    h = h - 2.5 * slot
    put(m, h=h, a=np.array([0.7, 0.7, 0.72], np.float32), m=1, k=1.0, g=200)
    free[:] = free * (1 - smooth(16, 10, rr))

# ---------------------------------------------------------------- the display
dx0, dy0, dx1, dy1 = DISP
sdd = rrect_sd(dx0, dy0, dx1, dy1, 8)
bezel = smooth(1, -1, sdd - 0) * (1 - smooth(1, -1, sdd + 9))
win = smooth(1, -1, sdd + 9)
if MODE != "STERNSTAUB":
    bzc = {"NEON": [0.04, 0.04, 0.045], "KLAR": [0.04, 0.042, 0.046], "KONFETTI": [0.10, 0.10, 0.11], "CHROM": [0.02, 0.02, 0.025]}[MODE]
    put(bezel, h=40 + 3 * np.clip(-sdd / 9, 0, 1) ** 0.5 * bezel, a=np.array(bzc, np.float32), k=0.6 if MODE != "CHROM" else 1.5,
        g=60 if MODE != "CHROM" else 600, m=0, c=0 if MODE != "CHROM" else 0.8)
    wc = {"NEON": [0.004, 0.012, 0.012], "KLAR": [0.004, 0.010, 0.013], "KONFETTI": [0.05, 0.06, 0.02], "CHROM": [0.006, 0.008, 0.016]}[MODE]
    put(win, h=40 + 1.0 * win, a=np.array(wc, np.float32), m=0, k=2.5, g=1500, c=1.0)
else:
    # the crystal window: a faceted crystal frame, the display seen through it
    cr = smooth(1, -1, sdd) * (1 - smooth(1, -1, sdd + 14))
    # cut crystal: a bevelled frame, V-cuts across it every few units, each facet a plane of its own
    near_tb = np.minimum(np.abs(yy - dy0), np.abs(yy - dy1)) < np.minimum(np.abs(xx - dx0), np.abs(xx - dx1))
    t = np.where(near_tb, xx, yy)
    P = 24.0
    saw = np.mod(t - dx0, P) / P
    tri = np.abs(saw - 0.5) * 2
    across = np.clip(-sdd / 14, 0, 1)
    hfac = 40 + 7 * np.clip(np.sin(across * math.pi), 0, 1) ** 0.6 + 2.4 * tri * np.sin(across * math.pi)
    put(cr, h=hfac, a=np.array([0.035, 0.03, 0.05], np.float32), m=0, k=2.0, g=1500, c=1.8)
    # its edges catch the light; the display's glow inside the glass
    fid = np.floor((t - dx0) / P)
    prism = np.stack([0.5 + 0.5 * np.sin(fid * 1.7), 0.5 + 0.5 * np.sin(fid * 1.7 + 2.1), 0.5 + 0.5 * np.sin(fid * 1.7 + 4.2)], -1).astype(np.float32)
    ridge = smooth(0.12, 0.0, np.minimum(saw, 1 - saw)) * cr
    emis[:] += ridge[..., None] * (0.12 + prism * 0.20)
    inner = smooth(-14, -9, sdd) * cr
    emis[:] += (inner * (0.5 + 0.5 * tri))[..., None] * np.array([0.30, 0.22, 0.45], np.float32) * 0.4
    flake[:] = np.maximum(flake, (np.random.default_rng(79).random((H, W)) > 0.985) * cr)
    crystal_mask = cr
    put(win, h=40 + 1.0 * win, a=np.array([0.01, 0.008, 0.02], np.float32), m=0, k=2.5, g=1500, c=1.0)
free[:] = free * (1 - smooth(-14, -30, sdd))

# the display's text (emissive)
disp_img = new_ink()
if MODE == "NEON":
    fD = font(F_MONO, 30)
    lines = ["NEON 80s   P07", "MIDNIGHT PLATE  35%"]
    col_d = np.array([0.25, 0.95, 0.90], np.float32)
elif MODE == "KLAR":
    fD = font(F_MONO, 30)
    lines = ["KLAR  MODERN  P03", "STUDIO PLATE    28%"]
    col_d = np.array([0.20, 0.88, 1.00], np.float32)
elif MODE == "KONFETTI":
    fD = font(F_MONO, 30)
    lines = ["KONFETTI 90s  P12", "RACK HALL REV   50%"]
    col_d = np.array([0.0, 0.0, 0.0], np.float32)
elif MODE == "CHROM":
    fD = font(F_MONO, 30)
    lines = ["CHROM Y2K     P21", "GLASS ARCADE    40%"]
    col_d = np.array([0.62, 0.80, 1.00], np.float32)
else:
    fD = font(F_MONO, 30)
    lines = ["STERNSTAUB   P01", "DUSK CATHEDRAL  42%"]
    col_d = np.array([0.88, 0.82, 1.00], np.float32)
LAYOUT["display"] = {"x0": dx0, "y0": dy0, "x1": dx1, "y1": dy1, "col": [float(v) for v in col_d], "lines": lines}
if PLUGIN:
    lines = []
for i, t in enumerate(lines):
    draw_text(disp_img, (dx0 + 22, dy0 + 32 + i * 40), t, fD, anchor="lm", spacing=1)
dm = np.asarray(disp_img, np.float32) / 255
if MODE in ("NEON", "KLAR"):
    # a VFD: the dots' grid over the glyphs, a mesh in front
    gx = (0.5 + 0.5 * np.cos(xx * 2 * math.pi / 3.0)) * (0.5 + 0.5 * np.cos(yy * 2 * math.pi / 3.0))
    dm = dm * (0.55 + 0.45 * gx)
if MODE == "KONFETTI":
    # a 90s rack LCD: yellow-green backlight, the segments dark on it, a faint shadow of each segment behind it
    back = smooth(-9, -14, sdd)
    glow_ = (0.85 + 0.15 * smooth(dx0, dx1, xx) * (1 - smooth(dx0, dx1, xx)) * 4)
    lcd = np.array([0.36, 0.44, 0.10], np.float32)
    sh_ = np.roll(np.roll(dm, int(2 * S), 0), int(2 * S), 1)
    emis[:] += (back * glow_ * (1 - dm * 0.9) * (1 - sh_ * 0.25))[..., None] * lcd
elif MODE == "CHROM":
    # a glitching LCD: some rows of the text slipped sideways, the colours split
    gl_ = dm.copy()
    gr = np.random.default_rng(66)
    for _ in range(6):
        ya = int(gr.uniform(dy0 + 10, dy1 - 10) * S); hgt = int(gr.uniform(2, 7) * S); sh = int(gr.uniform(-14, 14) * S)
        gl_[ya:ya + hgt] = np.roll(dm[ya:ya + hgt], sh, axis=1)
    red = np.roll(gl_, int(2.5 * S), axis=1); blu = np.roll(gl_, -int(2.5 * S), axis=1)
    lines_ = (0.85 + 0.15 * (np.mod(yy * S, 3 * S) < 1.5 * S))
    emis[:] += (win * lines_)[..., None] * np.stack([red * 0.55 + gl_ * 0.35, gl_ * 0.85, blu * 0.6 + gl_ * 0.45], -1) * col_d * 1.4
    # a bright glitch bar or two
    for _ in range(0 if PLUGIN else 2):
        ya = gr.uniform(dy0 + 14, dy1 - 14); hgt = gr.uniform(1.5, 3)
        bar_ = smooth(ya - 0.5, ya, yy) * smooth(ya + hgt + 0.5, ya + hgt, yy) * smooth(gr.uniform(dx0, dx0 + 200), gr.uniform(dx0 + 200, dx1), xx) * win
        emis[:] += bar_[..., None] * np.array([0.25, 0.40, 0.70], np.float32)
if MODE not in ("KONFETTI", "CHROM"):
    emis[:] += (dm * win)[..., None] * col_d * 1.3
# the faint unlit segments' ghosts
ghost = new_ink()
for i in range(2):
    draw_text(ghost, (dx0 + 22, dy0 + 32 + i * 40), "8" * 22, fD, anchor="lm", spacing=1)
gm = np.asarray(ghost, np.float32) / 255 * win
alb[:] += gm[..., None] * col_d * 0.004

# ---------------------------------------------------------------- the title
title_glow = np.zeros((H, W, 3), np.float32)
if MODE == "NEON":
    # real neon: glass tubes bent along the letters, on little posts, the gas glowing
    tub = new_ink()
    fN = font(F_MONT, 104, "Thin")
    d = ImageDraw.Draw(tub)
    pink = np.array([1.0, 0.16, 0.58], np.float32)
    cyan = np.array([0.10, 0.85, 1.00], np.float32)
    x = 108 * S
    seg_masks = []
    for word, col in (("TIME", pink), ("ZONE", cyan)):
        img = Image.new("L", (W, H), 0)
        dd = ImageDraw.Draw(img)
        for ch in word:
            dd.text((x, 135 * S), ch, font=fN, fill=255, anchor="lm")
            x += dd.textlength(ch, font=fN) + 14 * S
        x += 18 * S
        seg_masks.append((np.asarray(img, np.float32) / 255, col))
    for gm_, col in seg_masks:
        core = (gm_ > 0.5).astype(np.uint8)
        dist = cv2.distanceTransform(1 - core, cv2.DIST_L2, 5) / S       # distance to the glyph's thin stroke
        R_T = 5.2
        tube = smooth(R_T + 0.6, R_T - 0.6, dist)
        prof = np.sqrt(np.clip(1 - (dist / R_T) ** 2, 0, 1))
        put(tube, h=40 + 16 + 5.2 * prof, a=col * 0.25, m=0, k=3.0, g=1500, c=1.0)
        # the gas: white hot in the middle of the tube, the colour at its walls
        g_ = np.clip(1 - dist / (R_T * 0.95), 0, 1)
        hot = (g_ ** 1.2)[..., None] * (col * 2.4 + np.array([0.9, 0.9, 0.9], np.float32) * g_[..., None] ** 3 * 1.4)
        emis[:] += hot * tube[..., None]
        title_glow[:] += (tube * g_)[..., None] * col
        free[:] = free * (1 - smooth(R_T + 22, R_T + 6, dist))
    # the posts holding the tubes
    for px_, py_ in ((150, 92), (300, 182), (520, 92), (700, 182)):
        rr, _ = disc_r(px_, py_)
        m = smooth(5.5, 4.5, rr)
        put(m, h=40 + 15 * m + 1.5 * np.sqrt(np.clip(1 - (rr / 5) ** 2, 0, 1)), a=np.array([0.6, 0.6, 0.62], np.float32), m=1, k=1, g=300)
elif MODE in ("KLAR", "KONFETTI", "CHROM"):
    pass      # printed: see the ink
else:
    # foil: silver-pink hot-stamped foil with its tiny sparkle
    tm = new_ink()
    draw_text(tm, (106, 132), "TIMEZONE", font(F_BOLD, 96), anchor="lm", spacing=6)
    tmm = np.asarray(tm, np.float32) / 255
    hue = (xx * 0.004 + yy * 0.006 + noise(30, 90, 0.6))
    foil = np.stack([0.78 + 0.12 * np.sin(hue), 0.74 + 0.10 * np.sin(hue + 2.0), 0.86 + 0.10 * np.sin(hue + 4.0)], -1).astype(np.float32)
    put(tmm, h=Hm + 0.2 * tmm, a=foil, m=0.0, k=0.6, g=200, c=0.8)
    flake[:] = np.maximum(flake, (np.random.default_rng(91).random((H, W)) > 0.96) * tmm)
    free[:] = free * (1 - blur(tmm, 6) * 3).clip(0, 1)

# ---------------------------------------------------------------- the ink onto the panel
def apply_ink(img, col, alpha=1.0, wear=None):
    m = np.asarray(img, np.float32) / 255 * alpha if not isinstance(img, np.ndarray) else img * alpha
    m = m * (Hm < panel_h + 1.2) * smooth(-BEV - 2, -BEV - 6, sd_box)   # never on the parts above the panel, nor the edge
    if wear is not None:
        m = m * wear
    if MODE == "CHROM":
        put(m, h=np.where(m > 0.5, Hm + 0.25, Hm), a=col, m=0.0, k=0.12, g=20, c=0.0)
        aniso[:] = aniso * (1 - m)
    else:
        put(m, h=np.where(m > 0.5, Hm + 0.25, Hm), a=col)
    return m


# the printed titles
title_inks = []
if MODE == "KLAR":
    t1, t2 = new_ink(), new_ink()
    fT = font(F_BOLD, 96)
    draw_text(t1, (106, 132), "TIME", fT, anchor="lm", spacing=6)
    wT = ImageDraw.Draw(t1).textlength("TIME", font=fT) / S + 6 * 4 + 6
    draw_text(t2, (106 + wT, 132), "ZONE", fT, anchor="lm", spacing=6)
    title_inks = [(t1, np.array([0.86, 0.88, 0.90], np.float32)), (t2, np.array([0.16, 0.80, 0.88], np.float32))]
elif MODE == "KONFETTI":
    t1, t2 = new_ink(), new_ink()
    fT = font(os.path.join(HERE, "fonts", "ArchivoBlack-Regular.ttf"), 88)
    draw_text(t1, (112, 138), "TIMEZONE", fT, anchor="lm", spacing=4)     # the teal plate, a little off register
    draw_text(t2, (106, 132), "TIMEZONE", fT, anchor="lm", spacing=4)
    title_inks = [(t1, np.array([0.30, 0.70, 0.76], np.float32)), (t2, np.array([0.95, 0.58, 0.72], np.float32))]
elif MODE == "CHROM":
    tb = new_ink()
    fT = font(F_MONT, 92, "Black")
    draw_text(tb, (106, 132), "TIMEZONE", fT, anchor="lm", spacing=10)
    tbm = np.asarray(tb, np.float32) / 255
    gr = np.random.default_rng(67)
    sl_ = tbm.copy()
    for _ in range(5):
        ya = int(gr.uniform(85, 180) * S); hgt = int(gr.uniform(3, 10) * S); sh = int(gr.uniform(-12, 12) * S)
        sl_[ya:ya + hgt] = np.roll(tbm[ya:ya + hgt], sh, axis=1)
    mag = np.roll(sl_, int(-5 * S), axis=1); cya = np.roll(sl_, int(5 * S), axis=1)
    title_inks = [(mag, np.array([0.70, 0.06, 0.52], np.float32)), (cya, np.array([0.05, 0.55, 0.70], np.float32)),
                  (sl_, np.array([0.03, 0.03, 0.04], np.float32))]


wear = np.clip(0.97 + noise(1.0, 61, 0.06) - 0.18 * smooth(1.6, 2.4, noise(14, 62, 1.0)), 0, 1)
if MODE == "NEON":
    # the grid worn off where the boots go
    footwear = np.ones((H, W), np.float32)
    for _, cx, cy in FOOT:
        rr, _ = disc_r(cx, cy)
        footwear *= 1 - 0.65 * smooth(150, 60, rr) * np.clip(0.6 + noise(2, 63, 0.6), 0, 1)
    gmask = np.asarray(grid, np.float32) / 255
    txt = np.maximum.reduce([np.asarray(i, np.float32) / 255 for i in (tick, lab, head, acc)])
    knock = np.clip(blur(txt, 5) * 6, 0, 1)
    gmask = gmask * (1 - knock)
    gfade = smooth(790, 1060, yy) * 0.55 + 0.30
    grid = Image.fromarray((gmask * gfade * 255).astype(np.uint8))
    apply_ink(grid, np.array([0.80, 0.14, 0.48], np.float32), 0.9, wear * footwear)
    apply_ink(Image.fromarray(((np.asarray(hz, np.float32) / 255 * (1 - knock)) * 255).astype(np.uint8)), np.array([0.14, 0.70, 0.80], np.float32), 0.95, wear * footwear)
if memphis:
    txt = np.maximum.reduce([np.asarray(i, np.float32) / 255 for i in (tick, lab, head, acc)] +
                            [np.asarray(t, np.float32) / 255 if not isinstance(t, np.ndarray) else t for t, _ in title_inks])
    knock = cv2.dilate((txt > 0.2).astype(np.uint8), cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (int(26 * S), int(26 * S))))
    knock = np.clip(blur(knock.astype(np.float32), 2), 0, 1)
    for img_, c_ in memphis:
        mm = np.asarray(img_, np.float32) / 255 * (1 - knock)
        apply_ink(mm, np.array(c_, np.float32), 0.92, wear)
for img_, c_ in title_inks:
    apply_ink(img_, c_, 1.0, wear)
apply_ink(tick, C_TICK, 1.0, wear)
apply_ink(lab, C_LABEL, 1.0, wear)
apply_ink(head, C_HEAD, 1.0, wear)
apply_ink(acc, C_ACC, 1.0, wear)
free[:] = free * (Hm < panel_h + 0.8)

# ---------------------------------------------------------------- dust, smudges, scuffs (on the bare panel only)
dust = (np.random.default_rng(71).random((H, W)) > 0.99985).astype(np.float32)
dust = np.clip(blur(dust, 0.5) * 4, 0, 1) * free * 0.6
dust_big = (np.random.default_rng(72).random((H, W)) > 0.99997).astype(np.float32)
dust = np.maximum(dust, np.clip(blur(dust_big, 1.3) * 25, 0, 1) * free)
dcol = {"NEON": [0.22, 0.21, 0.20], "KLAR": [0.22, 0.21, 0.20], "KONFETTI": [0.24, 0.23, 0.22], "CHROM": [0.30, 0.29, 0.28], "STERNSTAUB": [0.75, 0.70, 0.72]}[MODE]
dcol = np.array(dcol, np.float32)
alb[:] = alb * (1 - dust[..., None] * 0.8) + dcol * dust[..., None] * 0.8
smudge = np.clip(smooth(1.2, 2.2, noise(26, 81, 1.0)) * (0.5 + 0.5 * noise(3, 82, 1.0)), 0, 1) * free * 0.5
for sc in scuffs:
    alb[:] += (sc * free)[..., None] * (0.10 if MODE == "STERNSTAUB" else 0.05)

# ---------------------------------------------------------------- light it
# the lamp: upper left, above the panel; the eye: in front of the pedal, above it
LP = np.array([495.0, -525.0, 1300.0], np.float32)
EP = np.array([990.0, 1800.0, 2600.0], np.float32)
import gc
for _n in ("velc", "box_h", "din", "panel_h", "dust", "dust_big", "wear", "grid", "gmask", "knock", "txt"):
    globals().pop(_n, None)
gc.collect()
# shadows from the heightfield, towards the lamp (full size: they reach far)
cdir = np.array([LP[0] - 900, LP[1] - 560], np.float32)
hd = float(np.hypot(*cdir)); cdir /= hd
tanE = LP[2] / hd
shadow = np.ones((H, W), np.float32)
for k in np.unique(np.geomspace(0.5, 140, 60)):
    ox, oy = int(round(cdir[0] * k * S)), int(round(cdir[1] * k * S))
    shifted = np.full_like(Hm, -1e3)
    ys = slice(max(0, -oy), H - max(0, oy)); yd = slice(max(0, oy), H - max(0, -oy))
    xs = slice(max(0, -ox), W - max(0, ox)); xd = slice(max(0, ox), W - max(0, -ox))
    shifted[ys, xs] = Hm[yd, xd]
    shifted -= Hm + np.float32(k * tanE)
    np.minimum(shadow, np.clip(1 - shifted / np.float32(0.6 + 0.12 * k), 0, 1), out=shadow)
del shifted
shadow = blur(shadow, 0.8)
ao = np.clip(1 - np.clip(blur(Hm, 14) - Hm, 0, 40) * 0.022, 0.35, 1.0)
ao = ao * np.clip(1 - np.clip(blur(Hm, 4) - Hm, 0, 20) * 0.03, 0.5, 1.0)
patch_f = np.clip(0.35 + noise(60, 91, 0.5), 0, 1)
n93_f = noise(8, 93, 1.0)
grain_f = noise(0.5, 99, 0.006)
fn = np.random.default_rng(95)
fxn_f = fn.uniform(-0.35, 0.35, (H, W)).astype(np.float32)
fyn_f = fn.uniform(-0.35, 0.35, (H, W)).astype(np.float32)
glow_f = None
if MODE == "NEON":
    glow_f = blur(title_glow, 18) * 2.0 + blur(title_glow, 50) * 1.5
del title_glow
bright = np.clip(emis, 0, None)
bloom_f = blur(bright, 3) * 0.55 + blur(bright, 12) * 0.40 + blur(bright, 40) * 0.25
del bright
gc.collect()

# the room the shiny parts mirror
def env(rx, ry, rz):
    rz = np.clip(rz, -1, 1)
    base = 0.012 + 0.03 * np.clip(rz, 0, 1) + 0.05 * smooth(0.6, 0.0, rz)
    c = np.stack([base, base, base * 1.06], -1)
    # the lamp's soft box
    ld = np.array([LP[0] - 900, LP[1] - 560, LP[2]], np.float32); ld /= np.linalg.norm(ld)
    dl = rx * ld[0] + ry * ld[1] + rz * ld[2]
    box = smooth(0.972, 0.99, dl)
    c += box[..., None] * np.array([1.5, 1.42, 1.3], np.float32)
    c += (smooth(0.75, 0.97, dl) * 0.18)[..., None]
    # a window on the right
    win_ = smooth(0.55, 0.62, rx) * smooth(0.05, 0.12, rz) * smooth(0.72, 0.62, rz) * smooth(0.5, 0.42, np.abs(ry + 0.1))
    bars = 1 - 0.85 * smooth(0.03, 0.015, np.abs(np.mod(ry * 6 + 10, 1.0) - 0.5) - 0.47)
    wcol = np.array([0.55, 0.62, 0.75], np.float32) if MODE == "NEON" else np.array([0.95, 0.55, 0.65], np.float32)
    c += (win_ * bars)[..., None] * wcol
    if MODE == "STERNSTAUB":
        # dusk through the window: pink low, blue high
        dusk = smooth(0.2, 0.9, rx) * smooth(-0.1, 0.3, rz)
        sky = np.stack([0.30 - 0.2 * rz, 0.14 + 0.02 * rz, 0.30 + 0.2 * rz], -1)
        c += dusk[..., None] * sky * 0.8
    if MODE == "CHROM":
        # a bright studio: a pale ceiling, two long strip lights overhead, a grey floor far away
        c += (0.06 * smooth(0.1, 0.9, rz))[..., None] * np.array([0.95, 0.97, 1.0], np.float32)
        for yc_ in (-0.32, -0.62):
            strip = smooth(0.06, 0.02, np.abs(ry - yc_)) * smooth(0.55, 0.35, np.abs(rx)) * smooth(0.2, 0.4, rz)
            c += (strip * 1.25)[..., None]
        c += (0.06 * smooth(0.3, -0.2, rz))[..., None]
    # the player in front: dark
    pl = smooth(0.25, 0.6, ry) * smooth(0.95, 0.5, rz)
    c *= (1 - 0.7 * pl)[..., None]
    if MODE == "NEON":
        # the neon sign itself, mirrored from above: pink and cyan glows
        for dvec, col, w in (((-0.55, -0.70, 0.45), (1.0, 0.15, 0.55), 1.0), ((-0.15, -0.85, 0.50), (0.1, 0.8, 1.0), 0.9)):
            dv = np.array(dvec, np.float32); dv /= np.linalg.norm(dv)
            dd = rx * dv[0] + ry * dv[1] + rz * dv[2]
            c += (smooth(0.93, 0.995, dd) ** 2 * w)[..., None] * np.array(col, np.float32) * 1.2
    return c


lamp_col = np.array([1.0, 0.95, 0.88], np.float32)
out_img = np.zeros((H, W, 3), np.uint8)
STRIP, MARG = 192, int(80 * S)
for y0 in range(0, H, STRIP):
    y1 = min(H, y0 + STRIP)
    ya, yb = max(0, y0 - MARG), min(H, y1 + MARG)
    q = slice(ya, yb)
    X_, Y_, Hq = xx[q], yy[q], Hm[q]
    gy, gx = np.gradient(Hq * S)
    nx, ny, nz = -gx, -gy, np.ones_like(Hq)
    nl = np.sqrt(nx * nx + ny * ny + nz * nz)
    nx, ny, nz = nx / nl, ny / nl, nz / nl
    owq, onq = ow[q], onrm[q]
    nx = nx * (1 - owq) + onq[..., 0] * owq
    ny = ny * (1 - owq) + onq[..., 1] * owq
    nz = nz * (1 - owq) + onq[..., 2] * owq
    nl = np.sqrt(nx * nx + ny * ny + nz * nz) + 1e-6
    nx, ny, nz = nx / nl, ny / nl, nz / nl
    lx, ly, lz = LP[0] - X_, LP[1] - Y_, LP[2] - Hq
    ll = np.sqrt(lx * lx + ly * ly + lz * lz)
    lx, ly, lz = lx / ll, ly / ll, lz / ll
    vx, vy, vz = EP[0] - X_, EP[1] - Y_, EP[2] - Hq
    vl = np.sqrt(vx * vx + vy * vy + vz * vz)
    vx, vy, vz = vx / vl, vy / vl, vz / vl
    ndl = np.clip(nx * lx + ny * ly + nz * lz, 0, 1)
    hx, hy, hz_ = lx + vx, ly + vy, lz + vz
    hl = np.sqrt(hx * hx + hy * hy + hz_ * hz_)
    ndh = np.clip((nx * hx + ny * hy + nz * hz_) / hl, 0, 1)
    ndv = np.clip(nx * vx + ny * vy + nz * vz, 0, 1)
    rdn = 2 * ndv
    rx, ry, rz = rdn * nx - vx, rdn * ny - vy, rdn * nz - vz
    shq, aoq, albq, metq, ksq, glq, coq = shadow[q], ao[q], alb[q], metal[q], ks[q], gl[q], coat[q]
    smq, anq, tgq, flq = smudge[q], aniso[q], tang[q], flake[q]
    E = env(rx, ry, rz)
    fres = 0.04 + 0.96 * (1 - ndv) ** 5
    falloff = np.clip((1500 / ll) ** 2 * 0.75, 0.3, 1.6)
    light = (ndl * shq * falloff)[..., None] * lamp_col
    amb = (0.10 + 0.08 * nz)[..., None] * aoq[..., None]
    if MODE == "STERNSTAUB":
        amb = amb * np.array([1.05, 0.95, 1.15], np.float32)
    diff = albq * (light * 0.95 + amb)
    spec_l = (ksq * ndh ** glq * shq * (glq + 8) / 60.0)[..., None] * lamp_col * falloff[..., None]
    dull = 1 - 0.65 * smq
    spec_l = spec_l * dull[..., None] + (ksq * ndh ** (glq * 0.15 + 4) * smq * shq * 0.08)[..., None] * lamp_col
    patch = patch_f[q]
    refl_coat = (coq * fres * dull * patch)[..., None] * E * aoq[..., None]
    rl = np.clip(rx * lx + ry * ly + rz * lz, 0, 1)
    lamp_img = smooth(0.9974, 0.9993, rl) * (0.4 + 0.6 * smooth(0.9985, 0.9995, rl))
    refl_coat += (coq * lamp_img * shq * dull * np.clip(patch * 2.2 - 0.8, 0, 1) * smooth(-0.3, 0.6, n93_f[q]) * 0.5)[..., None] * lamp_col
    refl_metal = metq[..., None] * albq * E * (0.4 + 0.6 * aoq[..., None]) * (0.55 + 0.45 * shq[..., None])
    ta = (tgq[..., 0] * hx + tgq[..., 1] * hy) / hl
    aspec = anq * np.sqrt(np.clip(1 - ta * ta, 0, 1)) ** 400 * shq * 2.2 * np.clip(ndl * 3, 0, 1)
    aspec += anq * np.sqrt(np.clip(1 - ta * ta, 0, 1)) ** 40 * shq * 0.12 * np.clip(ndl * 3, 0, 1)
    Eblur = blur(E, 6)
    refl_metal = refl_metal * (1 - 0.5 * anq[..., None]) + metq[..., None] * albq * Eblur * (0.5 * anq[..., None])
    if MODE == "CHROM":
        refl_metal = refl_metal * (1 - 0.35 * smq[..., None]) + (smq * 0.03)[..., None]
    spec_l += (aspec[..., None] * lamp_col) * albq
    col = diff * (1 - metq[..., None]) + spec_l * (albq * metq[..., None] + (1 - metq[..., None])) + refl_coat + refl_metal
    fxn, fyn = fxn_f[q], fyn_f[q]
    fnl = np.sqrt(fxn ** 2 + fyn ** 2 + 1)
    fdh = np.clip(((fxn + nx) * hx + (fyn + ny) * hy + nz * hz_) / (fnl * hl), 0, 1)
    glint = flq * (fdh ** 120) * shq * 4.0 + flq * 0.015
    fl_spread = blur(glint, 0.5)
    if MODE == "STERNSTAUB":
        fcol = 0.7 + 0.3 * np.stack([np.sin(X_ * 0.31), np.sin(X_ * 0.31 + 2), np.sin(Y_ * 0.29 + 4)], -1)
        col += fl_spread[..., None] * fcol.astype(np.float32)
    if glow_f is not None:
        col += glow_f[q] * (albq * 6 + 0.02) * (1 - metq[..., None] * 0.5)
    for cx, cy, on, c_ in leds:
        if on:
            rr = np.hypot(X_ - cx, Y_ - cy)
            col += (np.exp(-(rr / 22) ** 2) * on * (0.10 if MODE == "NEON" else 0.08))[..., None] * c_
    col += emis[q] + bloom_f[q]
    vign = 1 - 0.35 * smooth(0.55, 1.25, np.hypot((X_ - 900) / 900, (Y_ - 560) / 560))
    col *= vign[..., None]
    col = np.clip(col, 0, None)
    a_, b_, c2, d_, e_ = 2.51, 0.03, 2.43, 0.59, 0.14
    col = np.clip((col * (a_ * col + b_)) / (col * (c2 * col + d_) + e_), 0, 1)
    col = col ** (1 / 2.2)
    col = np.clip(col + grain_f[q][..., None], 0, 1)
    out_img[y0:y1] = (col[y0 - ya:y0 - ya + (y1 - y0)] * 255 + 0.5).astype(np.uint8)
img = out_img

if PLUGIN:
    Image.fromarray(img).save(OUT, quality=91, subsampling=0, optimize=True)
    with open(os.path.splitext(OUT)[0] + ".json", "w") as f_:
        json.dump(LAYOUT, f_, indent=1)
else:
    img = cv2.resize(img, (W0, H0), interpolation=cv2.INTER_AREA)
    Image.fromarray(img).save(OUT)
print("wrote", OUT)
