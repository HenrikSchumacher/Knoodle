#!/usr/bin/env python3
"""One summary figure of the Simplify study for Henrik (house style, a 1920x1080 slide).

Usage: python3 test/cluster/study_summary_fig.py ZGRID_REPORT VIEWS_REPORT OUT.svg
       (the two views_report.py outputs; render with rsvg-convert -w 1920)

Rates are crossings removed per second (embedding included), as multiples of a baseline.
Each ratio is measured within one run (paired, same tasks, same nodes), and ratios are
chained across runs: zgrid arm / size rule (zgrid run) x size rule / today (views run).
"""
import math, re, sys

def parse(path):
    """report -> {(group, lo): {"median": n, "cfg": {name: ratio}}}"""
    out, key = {}, None
    for line in open(path):
        m = re.match(r"## (depths 1-8|depth 0), (\d+)-\S+ crossings: .*median (\d+) crossings", line)
        if m:
            key = (m.group(1), int(m.group(2)))
            out[key] = {"median": int(m.group(3)), "cfg": {}}
            continue
        m = re.match(r"   (\S+)\s+\d+\s+\S+\s+(\S+)\s+\[", line)
        if m and key:
            out[key]["cfg"][m.group(1)] = float(m.group(2))
        if line.startswith("# Each source knot") or line.startswith("# Embedding shape"):
            key = None
    return out

zg, vw = parse(sys.argv[1]), parse(sys.argv[2])
LOS = [0, 30, 100, 300, 3000]
GROUPS = ["depths 1-8", "depth 0"]

def chained(cfg, g):
    return [zg[(g, lo)]["cfg"].get(cfg, 1.0 if cfg == "size_3_0.7" else math.nan) * vw[(g, lo)]["cfg"]["size_3_0.7"] for lo in LOS]

# The spacing for each bend setting: the best worst case over all ten bands (both depth groups).
def pick(suffix):
    best = None
    for G in ["0.5", "1", "1.5", "2", "3", "4", "6", "8"]:
        c = f"zgrid_{G}{suffix}"
        worst = min(zg[(g, lo)]["cfg"][c] for g in GROUPS for lo in LOS)
        print(f"  {c}: worst band vs size rule {worst:.3f}", file=sys.stderr)
        if best is None or worst > best[1]:
            best = (G, worst)
    return best[0]
print("bends 2:", file=sys.stderr); G2 = pick("")
print("bends 0:", file=sys.stderr); G0 = pick("_b0")
print(f"picked G = {G2} (bends 2), {G0} (bends 0)", file=sys.stderr)
# Chosen in the doc ("Fixed z spacing", results): at bends 0, G = 1 and 1.5 tie overall
# (geometric means 1.56, 1.57); G = 1 wins on deep 300-3,000-crossing diagrams and is the
# simplest rule, z_grid_size = x_grid_size.
G2, G0 = "2", "1"
print(f"drawn: G = {G2} (bends 2), {G0} (bends 0)", file=sys.stderr)

for g in GROUPS:
    print(f"\n{g}: medians {[zg[(g, lo)]['median'] for lo in LOS]}", file=sys.stderr)
    for name, cfg in (("size rule", "size_3_0.7"), (f"zgrid {G2} b2", f"zgrid_{G2}"), (f"zgrid {G0} b0", f"zgrid_{G0}_b0")):
        print(f"  {name:14s} x today: " + "  ".join(f"{v:6.3g}" for v in chained(cfg, g)), file=sys.stderr)

g = "depths 1-8"
xs = [zg[(g, lo)]["median"] for lo in LOS]
laptop_haar_alone = [1.00, 1.02, 0.74, 0.21, 0.16]   # doc, "Paired sweep" table, column `uniform`
best = chained(f"zgrid_{G0}_b0", g)
mid = chained(f"zgrid_{G2}", g)
d0 = chained(f"zgrid_{G0}_b0", "depth 0")

W, H = 1920, 1080
PX0, PX1, PY0, PY1 = 230, 1230, 275, 805          # plot box
X0, X1 = math.log10(8), math.log10(25000)
Y0, Y1 = math.log10(0.1), math.log10(100)
fx = lambda x: PX0 + (math.log10(x) - X0) / (X1 - X0) * (PX1 - PX0)
fy = lambda y: PY1 - (math.log10(y) - Y0) / (Y1 - Y0) * (PY1 - PY0)
INK, GRID, INDIGO, PALE, RED, GRAY = "#414141", "#E4E4E4", "#1B1F8A", "#888BC8", "#FF0000", "#414141"
F = "font-family=\"Palatino, 'Palatino Linotype', 'Book Antiqua', serif\""
FI = "font-family=\"'Palatino Italic', Palatino, 'Palatino Linotype', serif\" font-style=\"italic\""

s = [f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" viewBox="0 0 {W} {H}">',
     f'<rect width="{W}" height="{H}" fill="#FFFFFF"/>',
     f'<rect width="{W}" height="210" fill="#C3C4E3"/>',
     f'<text x="64" y="138" {FI} font-size="72" fill="#000">New RandomRotation + Fixed Spacing = Massive Speedup.</text>',
     f'<rect x="75" y="234" width="1770" height="2" fill="#DADADA"/>']
# grid and axes
for y in (0.1, 0.3, 1, 3, 10, 30, 100):
    s.append(f'<line x1="{PX0}" x2="{PX1}" y1="{fy(y):.1f}" y2="{fy(y):.1f}" stroke="{GRID}" stroke-width="2"/>')
    lab = f"{y:g}×"
    s.append(f'<text x="{PX0 - 18}" y="{fy(y) + 11:.1f}" {F} font-size="32" fill="{INK}" text-anchor="end">{lab}</text>')
for x, lab in ((10, "10"), (100, "100"), (1000, "1,000"), (10000, "10,000")):
    s.append(f'<line x1="{fx(x):.1f}" x2="{fx(x):.1f}" y1="{PY1}" y2="{PY1 + 12}" stroke="{INK}" stroke-width="2"/>')
    s.append(f'<text x="{fx(x):.1f}" y="{PY1 + 50}" {F} font-size="32" fill="{INK}" text-anchor="middle">{lab}</text>')
s.append(f'<line x1="{PX0}" x2="{PX1}" y1="{PY1}" y2="{PY1}" stroke="{INK}" stroke-width="2"/>')
s.append(f'<text x="{(PX0 + PX1) / 2}" y="{PY1 + 92}" {F} font-size="34" fill="{INK}" text-anchor="middle">crossings in the stuck diagram (median of each size band)</text>')
s.append(f'<text transform="translate(92 {(PY0 + PY1) / 2}) rotate(-90)" {F} font-size="34" fill="{INK}" text-anchor="middle">speed of Reapr retries, × previous</text>')

def series(ys, color, width, dash="", marker="disc", label=None):
    pts = " ".join(f"{fx(x):.1f},{fy(y):.1f}" for x, y in zip(xs, ys))
    da = f' stroke-dasharray="{dash}"' if dash else ""
    s.append(f'<polyline points="{pts}" fill="none" stroke="{color}" stroke-width="{width}" stroke-linejoin="round" stroke-linecap="round"{da}/>')
    for x, y in zip(xs, ys):
        if marker == "disc":
            s.append(f'<circle cx="{fx(x):.1f}" cy="{fy(y):.1f}" r="8" fill="{color}" stroke="#FFFFFF" stroke-width="2"/>')
        elif marker == "ring":
            s.append(f'<circle cx="{fx(x):.1f}" cy="{fy(y):.1f}" r="7" fill="#FFFFFF" stroke="{color}" stroke-width="3"/>')

series([1] * 5, GRAY, 3, dash="3 7", marker=None)
series(laptop_haar_alone, RED, 3, dash="10 8", marker="ring")
series(mid, PALE, 4)
series(best, INDIGO, 5)
for i, (x, y) in enumerate(zip(xs, best)):
    v = f"{y:.2g}" if y < 10 else f"{y:.0f}"
    dx = -44 if i == 2 else 0      # keep the label off the steep segment that follows
    s.append(f'<text x="{fx(x) + dx:.1f}" y="{fy(y) - 22:.1f}" {F} font-size="32" font-weight="bold" fill="{INK}" text-anchor="middle">{v}×</text>')

# direct labels at the line ends, with a sample of each line
LABELS = []
def endlabel(y, lines, color, width, dash=""):
    LABELS.append([fy(y), lines, color, width, dash])

def place_labels(line=40, pad=14):
    LABELS.sort(key=lambda t: t[0])
    half = lambda t: line * len(t[1]) / 2
    for i in range(1, len(LABELS)):            # push labels apart, top to bottom
        LABELS[i][0] = max(LABELS[i][0], LABELS[i - 1][0] + half(LABELS[i - 1]) + half(LABELS[i]) + pad)
    for yy, lines, color, width, dash in LABELS:
        _draw_label(yy, lines, color, width, dash)

def _draw_label(yy, lines, color, width, dash):
    da = f' stroke-dasharray="{dash}"' if dash else ""
    s.append(f'<line x1="{PX1 + 30}" x2="{PX1 + 75}" y1="{yy:.1f}" y2="{yy:.1f}" stroke="{color}" stroke-width="{width}"{da}/>')
    for i, (t, extra) in enumerate(lines):
        s.append(f'<text x="{PX1 + 90}" y="{yy + 11 + 40 * i - 20 * (len(lines) - 1):.1f}" {F} font-size="32" fill="{INK}"{extra}>{t}</text>')
B = ' font-weight="bold"'
NEWB, OLDB = "randomize_bends = 0 (new default)", "randomize_bends = 2 (old default)"
endlabel(best[-1], [("New RandomRotation,", B), ("z_grid_size = " + str(int(20 * float(G0))) + ",", B), (NEWB, B)], INDIGO, 5)
endlabel(mid[-1], [("New RandomRotation, z_grid_size = " + str(int(20 * float(G2))) + ",", ""), (OLDB, ""), ("(= the size rule 3·n<tspan dy=\"-14\" font-size=\"22\">−0.7</tspan><tspan dy=\"14\">)</tspan>", "")], PALE, 4)
endlabel(1, [("Previous RandomRotation, scaling = 1,", ""), (OLDB, "")], GRAY, 3, dash="3 7")
endlabel(laptop_haar_alone[-1], [("New RandomRotation, scaling = 1,", ""), (OLDB + ";", ""), ("laptop sweep", "")], RED, 3, dash="10 8")
place_labels()

lo, hi = min(d0), max(d0)
cap = ["Speed = crossings removed per CPU-second of one Reapr retry: one embedding, then up to 25 random views, each simplified without Reapr,",
       f"stopping at the first view that removes crossings or splits the diagram. Diagrams stuck after 1–8 Reapr rounds; at depth 0 the gain is {lo:.1f}–{hi:.1f}×.",
       "Two cluster runs (2026-12-13/14) on 9,548 stuck box and equilateral diagrams, chained through the size rule 3·n^−0.7.",
       "240M projections fingerprinted; none changed the knot. New RandomRotation: Haar-uniform. One grid cell: x_grid_size = 20.",
       "Red: the laptop sweep, with only 1–3 source knots in each of the two largest bands."]
for i, t in enumerate(cap):
    t = t.replace("n^−0.7.", 'n<tspan dy="-10" font-size="18">−0.7</tspan><tspan dy="10">.</tspan>')
    s.append(f'<text x="96" y="{946 + 30 * i}" {F} font-size="24" fill="{INK}">{t}</text>')
s.append("</svg>")
open(sys.argv[3], "w").write("\n".join(s))
print("wrote", sys.argv[3], file=sys.stderr)
