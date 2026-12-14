#!/usr/bin/env python3
"""Figures for the view-direction slides of the Henrik deck (house style).

Usage: python3 test/cluster/view_tilt_figs.py [OUTDIR]   (writes figC.svg and figD.svg)

figC.svg: scaling heights by S < 1 tilts the view toward vertical (tan theta_w = S tan theta_v).
figD.svg: the tilt laws of today's sampler and the proposed one, on a log tan(theta) axis.
Render with rsvg-convert -z 2.
"""
import math
import os, sys
from view_tilt_laws import F_today, F_unif, S_rule
NB = '\u00a0'

INDIGO, PALE, RED, LAV = "#1B1F8A", "#888BC8", "#FF0000", "#D1D3F2"
INK, INK2, GRID, AXIS = "#414141", "#707070", "#E6E6E6", "#9A9A9A"
FONT = "Palatino, 'Palatino Linotype', serif"

def esc(s): return s.replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;")

def text(x, y, s, size=26, anchor="start", fill=INK, style="normal", weight="normal", raw=False):
    body = s if raw else esc(s)
    return (f'<text x="{x:.1f}" y="{y:.1f}" font-family="{FONT}" font-size="{size}" '
            f'text-anchor="{anchor}" fill="{fill}" font-style="{style}" font-weight="{weight}">{body}</text>')

def line(x1, y1, x2, y2, stroke=INK, w=2, dash=None, extra=""):
    d = f' stroke-dasharray="{dash}"' if dash else ""
    return f'<line x1="{x1:.1f}" y1="{y1:.1f}" x2="{x2:.1f}" y2="{y2:.1f}" stroke="{stroke}" stroke-width="{w}"{d} {extra}/>'

def svg(w, h, body, defs=""):
    return (f'<svg xmlns="http://www.w3.org/2000/svg" width="{w}" height="{h}" viewBox="0 0 {w} {h}">'
            f'<defs>{defs}</defs><rect width="{w}" height="{h}" fill="#FFFFFF"/>' + "".join(body) + "</svg>")

def arrowhead(id_, color):
    return (f'<marker id="{id_}" viewBox="0 0 10 10" refX="9" refY="5" markerWidth="7" markerHeight="7" '
            f'orient="auto-start-reverse"><path d="M0,0 L10,5 L0,10 z" fill="{color}"/></marker>')

# ------------------------------------------------------------------ figC: the height-scaling identity
NB = " "
def it(s): return f'<tspan font-style="italic">{s}</tspan>'
def sub(s): return f'<tspan font-size="0.7em" dy="0.25em" font-style="italic">{s}</tspan><tspan dy="-0.25em">{NB}</tspan>'

def figC():
    W, H = 900, 498
    b = []
    defs = arrowhead("ai", INDIGO) + arrowhead("ag", INK)
    slabW, top, hL, dx, ext = 330, 150, 200, 100, 85
    bot = top + hL
    def slab(xs, h, label, sym):
        o = []
        t = bot - h
        o.append(f'<rect x="{xs}" y="{t:.1f}" width="{slabW}" height="{h:.1f}" fill="{LAV}" stroke="#000" stroke-width="2"/>')
        th = math.atan(dx / h)
        for k, off in enumerate((40, 150)):
            x0 = xs + off
            o.append(line(x0 - ext * math.tan(th), t - ext, x0 + dx, bot, INDIGO, 3, extra='marker-end="url(#ai)"'))
        # angle between the upward vertical and the incoming ray, at the first entry point
        x0, r = xs + 40, 62
        o.append(line(x0, t, x0, t - r - 14, INK2, 1.5, dash="5 5"))
        o.append(f'<path d="M{x0},{t - r:.1f} A{r},{r} 0 0 0 {x0 - r * math.sin(th):.1f},{t - r * math.cos(th):.1f}" '
                 f'fill="none" stroke="#000" stroke-width="2"/>')
        lx, ly = x0 - (r + 30) * math.sin(th / 2), t - (r + 22) * math.cos(th / 2)
        o.append(text(lx, ly, it("θ") + f'<tspan font-size="21" dy="7" font-style="italic">{sym}</tspan>', 30, "middle", "#000", raw=True))
        # same horizontal offset
        y = bot + 30
        o.append(line(x0, y, x0 + dx, y, INK, 2) + line(x0, y - 8, x0, y + 8, INK, 2) + line(x0 + dx, y - 8, x0 + dx, y + 8, INK, 2))
        o.append(text(x0 + dx / 2, y + 34, it("Δx"), 26, "middle", raw=True))
        o.append(text(xs + slabW / 2, 34, label, 26, "middle", raw=True))
        return "".join(o)
    b.append(slab(30, hL, f"the embedding,{NB}viewed{NB}along{NB}" + it("w"), "w"))
    S = 0.45
    xR = W - 30 - slabW
    b.append(slab(xR, hL * S, f"scaled,{NB}viewed{NB}along{NB}" + it("v"), "v"))
    ax1, ax2, ay = 30 + slabW + 22, xR - 22, bot - 40
    b.append(line(ax1, ay, ax2, ay, INK, 3, extra='marker-end="url(#ag)"'))
    b.append(text((ax1 + ax2) / 2, ay - 44, "scale", 26, "middle"))
    b.append(text((ax1 + ax2) / 2, ay - 14, f"heights{NB}by{NB}" + it("S"), 26, "middle", raw=True))
    eq = (f'tan{NB}' + it("θ") + '<tspan font-size="28" dy="9" font-style="italic">w</tspan><tspan dy="-9" dx="12">=</tspan>'
          + '<tspan dx="12" font-style="italic">S</tspan>' + f'{NB}tan{NB}' + it("θ") + '<tspan font-size="28" dy="9" font-style="italic">v</tspan>')
    b.append(text(W / 2, H - 24, eq, 40, "middle", "#000", raw=True))
    return svg(W, H, b, defs)

# ------------------------------------------------------------------ figD: the tilt laws
U0, U1 = -4.3, 2.0      # log10 tan(theta) range
DU = 0.01
US = [-7.5 + k * DU for k in range(int(14.0 / DU) + 1)]

def phi_of(u): return math.atan(10 ** u)

print("tabulating today's law ...", flush=True)
FT = {round(u, 2): F_today(phi_of(u)) for u in US}
def Ftoday_u(u, S=1.0):
    v = round(u - math.log10(S), 2)
    if v <= US[0]: return 0.0
    if v >= US[-1]: return 1.0
    return FT[v]
def Funif_u(u, S=1.0):
    return F_unif(phi_of(u - math.log10(S)))

def density(F, u, h=0.04):
    return (F(u + h) - F(u - h)) / (2 * h)

def figD():
    W, H = 1700, 762
    X0, X1 = 120, 1660
    panels = [(92, 300), (450, 658)]
    YMAX = 1.15
    def X(u): return X0 + (u - U0) / (U1 - U0) * (X1 - X0)
    b = []
    ticks = [0.01, 0.1, 1, 10, 45, 80, 89]
    us = [U0 + k * 0.01 for k in range(int((U1 - U0) / 0.01) + 1)]
    def ut(deg): return math.log10(math.tan(math.radians(deg)))

    def curve(F, top, base, stroke, w, fill=None, dash=None):
        sc = (base - top) / YMAX
        pts = [(X(u), base - sc * max(0.0, density(F, u))) for u in us]
        d = "M" + " L".join(f"{x:.1f},{y:.1f}" for x, y in pts)
        out = ""
        if fill:
            out += f'<path d="{d} L{X(us[-1]):.1f},{base} L{X(us[0]):.1f},{base} z" fill="{fill}" stroke="none"/>'
        dd = f' stroke-dasharray="{dash}"' if dash else ""
        out += f'<path d="{d}" fill="none" stroke="{stroke}" stroke-width="{w}" stroke-linejoin="round"{dd}/>'
        return out

    def axes(top, base):
        o = []
        for t in ticks:
            x = X(ut(t))
            o.append(line(x, top - 6, x, base, GRID, 1.5))
            o.append(line(x, base, x, base + 8, AXIS, 2))
            o.append(text(x, base + 34, f"{t:g}°", 24, "middle", INK2))
        o.append(line(X0, base, X1, base, AXIS, 2))
        return "".join(o)

    def peak(F, lo, hi):
        best, bu, u = -1, lo, lo
        while u <= hi:
            d = density(F, u)
            if d > best: best, bu = d, u
            u += 0.01
        return bu, best

    def swatch(x, y, stroke, w, fill=None, dash=None):
        o = ""
        if fill:
            o += f'<rect x="{x}" y="{y - 14}" width="46" height="20" fill="{fill}"/>'
        dd = f' stroke-dasharray="{dash}"' if dash else ""
        o += f'<line x1="{x}" y1="{y - 4}" x2="{x + 46}" y2="{y - 4}" stroke="{stroke}" stroke-width="{w}"{dd}/>'
        return o

    FT1 = lambda u: Ftoday_u(u)
    FU1 = lambda u: Funif_u(u)

    # ---- panel A: the rotation samplers, heights not scaled
    top, base = panels[0]
    sc = (base - top) / YMAX
    b.append(axes(top, base))
    b.append(text(X0 - 100, top - 46, f"Heights{NB}not{NB}scaled{NB}(" + it("S") + f"{NB}={NB}1):{NB}two{NB}ways{NB}to{NB}draw{NB}a{NB}random{NB}rotation.",
                  28, fill="#000", weight="bold", raw=True))
    b.append(curve(FT1, top, base, "#000", 3, fill=LAV))
    b.append(curve(FU1, top, base, INDIGO, 3.5))
    lx, ly = X(-4.15), top + 40
    b.append(swatch(lx, ly, "#000", 3, fill=LAV))
    b.append(text(lx + 60, ly, "today: turn by an angle uniform on [0, π] about a uniform axis.", 26, "start", "#000"))
    b.append(text(lx + 60, ly + 32, "Median 49°; 9.1% of views within 10° of vertical.", 26, "start", "#000"))
    b.append(swatch(lx, ly + 82, INDIGO, 3.5))
    b.append(text(lx + 60, ly + 82, "uniform rotations (Haar measure).", 26, "start", INDIGO))
    b.append(text(lx + 60, ly + 114, "Median 60°; 1.5% within 10°.", 26, "start", INDIGO))
    x10 = X(ut(10))
    b.append(line(x10, top + 20, x10, base, INK2, 1.5, dash="6 6"))

    # ---- panel B: the proposed sampler, and today's
    top, base = panels[1]
    sc = (base - top) / YMAX
    b.append(axes(top, base))
    title = (f"Proposed:{NB}uniform{NB}rotations,{NB}heights{NB}scaled{NB}by{NB}" + it("S") + f"{NB}={NB}3/" + it("n")
             + '<tspan font-size="19" dy="-12">0.7</tspan>' + f'<tspan dy="12" dx="9">for{NB}a{NB}stuck{NB}diagram{NB}of</tspan>'
             + '<tspan dx="8" font-style="italic">n</tspan>' + f"{NB}crossings.")
    b.append(text(X0 - 100, top - 46, title, 28, fill="#000", weight="bold", raw=True))
    b.append(curve(FT1, top, base, "#000", 2.5, fill=LAV))
    b.append(text(X(0.62), base - sc * density(FT1, 0.62) - 14, f"today,{NB}for{NB}every{NB}" + it("n"), 26, "start", "#000", raw=True))
    med = {100: "12°", 1000: "2.4°", 10000: "0.47°"}
    for n, col, w in [(100, PALE, 3.5), (1000, INDIGO, 4.5), (10000, PALE, 3.5)]:
        S = S_rule(n)
        F = (lambda S_: (lambda u: Funif_u(u, S_)))(S)
        b.append(curve(F, top, base, col, w))
        up, dp = peak(F, -4.0, 1.0)
        lc = INDIGO if n == 1000 else "#5B5FB5"
        b.append(text(X(up), base - sc * dp - 40, it("n") + f"{NB}={NB}{n:,}", 26, "middle", lc, raw=True))
        b.append(text(X(up), base - sc * dp - 12, f"median {med[n]}", 24, "middle", lc))
    S = S_rule(1000)
    FTS = lambda u: Ftoday_u(u, S)
    b.append(curve(FTS, top, base, RED, 3, dash="10 7"))
    ur = -2.72
    yr = base - sc * density(FTS, ur)
    b.append(line(X(ur) - 4, yr - 4, X(ur) - 50, yr - 46, RED, 1.5))
    b.append(text(X(ur) - 54, yr - 112, "today’s rotations,", 24, "end", RED))
    b.append(text(X(ur) - 54, yr - 84, f"heights{NB}scaled{NB}by{NB}the{NB}same{NB}" + it("S") + ",", 24, "end", RED, raw=True))
    b.append(text(X(ur) - 54, yr - 56, it("n") + f"{NB}={NB}1,000:{NB}median{NB}1.5°,{NB}and{NB}wider", 24, "end", RED, raw=True))
    b.append(text((X0 + X1) / 2, H - 6, f"tilt{NB}" + it("θ") + f"{NB}of{NB}the{NB}view{NB}from{NB}vertical,{NB}on{NB}a{NB}log{NB}tan{NB}"
                  + it("θ") + f"{NB}scale.{NB}{NB}" + it("θ") + f"{NB}={NB}0{NB}gives{NB}back{NB}the{NB}stuck{NB}diagram.", 26, "middle", INK, raw=True))
    return svg(W, H, b)

out = sys.argv[1] if len(sys.argv) > 1 else "."
open(os.path.join(out, "figC.svg"), "w").write(figC())
open(os.path.join(out, "figD.svg"), "w").write(figD())
print("ok")
