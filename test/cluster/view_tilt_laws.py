#!/usr/bin/env python3
"""Tilt laws of the two view-direction samplers (pure Python, no numpy).

See docs/simplify-defaults-study.md, "The two samplers as distributions of tilt".
Run it to print the numbers quoted there; test/cluster/view_tilt_figs.py draws the figures.


Today: R = rotation about a uniform axis u by alpha ~ U[0, pi]; view axis R^T e_z.
  cos(gamma) = 1 - X*Y with X = 1 - u_z^2 (u_z ~ U[-1,1]) and Y = 1 - cos(alpha).
  Axis tilt theta = arccos|cos gamma| in [0, 90 deg].
Uniform: cos(theta) ~ U[0,1].
Heights scaled by S: tan(theta) -> S tan(theta).
"""
import math

NA = 10000
ALPHAS = [(k + 0.5) * math.pi / NA for k in range(NA)]
YS = [1 - math.cos(a) for a in ALPHAS]

def G(t):  # P(X <= t), X = 1 - u_z^2
    if t <= 0: return 0.0
    if t >= 1: return 1.0
    return 1 - math.sqrt(1 - t)

def F_today(phi):  # P(theta <= phi), phi in radians, S = 1
    if phi <= 0: return 0.0
    if phi >= math.pi / 2: return 1.0
    a, b = 1 - math.cos(phi), 1 + math.cos(phi)
    s = 0.0
    for y in YS:
        s += G(a / y) + 1 - G(b / y)
    return s / NA

def F_unif(phi):
    return 1 - math.cos(phi) if phi < math.pi / 2 else 1.0

def scale_heights(F, S):
    return lambda phi: F(math.atan(math.tan(phi) / S)) if phi < math.pi / 2 else 1.0

def S_rule(n, C=3.0, A=0.7):
    return min(1.0, C * n ** (-A))

def quantile(F, q, lo=1e-9, hi=math.pi / 2):
    for _ in range(60):
        mid = math.sqrt(lo * hi)
        if F(mid) < q: lo = mid
        else: hi = mid
    return math.sqrt(lo * hi)

if __name__ == "__main__":
    d = math.radians
    for name, F in [("today", F_today), ("uniform", F_unif)]:
        print(f"{name:8s} P<1deg {F(d(1)):.4f}  P<10 {F(d(10)):.4f}  P<30 {F(d(30)):.4f}  P<45 {F(d(45)):.4f}",
              "quartiles(deg):", [round(math.degrees(quantile(F, q)), 2) for q in (0.1, 0.25, 0.5, 0.75, 0.9)])
    # spread in log tan
    for name, F in [("today", F_today), ("uniform", F_unif)]:
        q1, q3 = quantile(F, 0.25), quantile(F, 0.75)
        q10, q90 = quantile(F, 0.1), quantile(F, 0.9)
        print(f"{name}: tan-ratio q75/q25 = {math.tan(q3)/math.tan(q1):.2f}, q90/q10 = {math.tan(q90)/math.tan(q10):.1f}")
    for n in (10, 30, 100, 1000, 10000, 30000):
        S = S_rule(n)
        Fu = scale_heights(F_unif, S); Ft = scale_heights(F_today, S)
        print(f"n={n:6d} S={S:.4f} uniform median {math.degrees(quantile(Fu,0.5)):.3f} deg"
              f" | today's rotations same S: median {math.degrees(quantile(Ft,0.5)):.3f}, q10 {math.degrees(quantile(Ft,0.1)):.4f} vs unif q10 {math.degrees(quantile(Fu,0.1)):.4f}")
