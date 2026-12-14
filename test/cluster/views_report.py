#!/usr/bin/env python3
"""views_report.py -- the paired analysis of a view-direction run of the Simplify study.

    python3 test/cluster/views_report.py CONFIGS RUN_DIR... [--seed N] [--resamples B]

CONFIGS is the run's configs/views.txt; each RUN_DIR is a study.sh run of
`simplify_study reapr --shared-embeddings` tasks (study_plan.py --scale views:
$STUDY_OUT/views_paired and $STUDY_OUT/views_paired_pilot). It reads every
task_<n>.tsv there.

Every configuration saw the same embeddings and the same random draws, so a
configuration and `today` are compared on the same units. Metric: crossings
removed per second, the sum over units of max(0, in - out) for the projections
that made progress, over the sum of embedding and rotation time (the shared
embedding's time is charged to every configuration, as if each had built its
own). It is reported as a multiple of today's, with two 95% bootstrap
intervals: resampling stuck diagrams (all of one diagram's relabelings and
embeddings stay together), and resampling source knots (all the summands and
depths of one generated knot stay together; the honest one when a band holds
few knots).

A stuck diagram is identified by its path, .../<corpus root>/<family>/<size>/
stuck/<depth>/<stem>_s<k>.pd, and its source knot by the same path with the
depth and the _s<k> dropped, so the pilot's corpus and the new one never mix
up their knots even where the file names agree.

The same analysis ran on the laptop sweeps of 2026-12-13
(docs/simplify-defaults-study.md, "Paired sweep" and "Today's sampler with a
per-diagram scaling"). Exits 1 if any projection's Alexander fingerprint
disagreed with its input's, or if any task failed.
"""
import argparse
import collections
import csv
import glob
import math
import os
import random
import sys

BANDS = [(0, 30), (30, 100), (100, 300), (300, 3000), (3000, 10**9)]


def read_configs(path):
    names = []
    with open(path) as f:
        for line in f:
            fields = line.split("#")[0].split()
            if fields:
                names.append(fields[0])
    if "today" not in names:
        sys.exit(f"{path} has no `today` configuration to compare against")
    return names


def unit_keys(path):
    """(corpus, depth, diagram, source knot) from a stuck diagram's path."""
    parts = os.path.normpath(path).split(os.sep)
    try:
        i = len(parts) - 1 - parts[::-1].index("stuck")
    except ValueError:
        sys.exit(f"not a stuck-corpus path: {path}")
    root, family, size = parts[i - 3], parts[i - 2], parts[i - 1]
    depth, name = parts[i + 1], parts[-1]
    corpus = f"{family} {size}" + ("" if root == "corpus_views" else f" ({root})")
    source = "/".join(parts[i - 3:i]) + "/" + name.rsplit("_s", 1)[0]
    return corpus, depth, "/".join(parts[i - 3:]), source


def main(argv):
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("configs")
    p.add_argument("run_dirs", nargs="+")
    p.add_argument("--seed", type=int, default=1)
    p.add_argument("--resamples", type=int, default=2000)
    a = p.parse_args(argv)
    rng = random.Random(a.seed)
    cfgs = read_configs(a.configs)

    # units[(corpus, depth, diagram)] = {"n", "src", cfg: [removed, seconds, successes, trials]}
    units = {}
    total_fp = bad_fp = 0
    failed, tasks = [], 0
    for d in a.run_dirs:
        for done in sorted(glob.glob(os.path.join(d, "task_*.done"))):
            tasks += 1
            with open(done) as f:
                if f.read().strip() != "0":
                    failed.append(done[:-5])
        for path in sorted(glob.glob(os.path.join(d, "task_*.tsv"))):
            with open(path) as f:
                for r in csv.DictReader(f, delimiter="\t"):
                    corpus, depth, diagram, src = unit_keys(r["file"])
                    u = units.setdefault((corpus, depth, diagram), {"n": int(r["in_crossings"]), "src": src})
                    c = u.setdefault(r["config"], [0, 0.0, 0, 0])
                    c[1] += float(r["embed_seconds"]) + float(r["rotation_seconds"])
                    c[3] += 1
                    if r["first_progress"] != "0":
                        c[0] += max(0, int(r["in_crossings"]) - int(r["out_crossings"]))
                        c[2] += 1
                    if r["fp_checked"] != "-":
                        total_fp += int(r["fp_checked"])
                        bad_fp += int(r["fp_mismatches"])

    missing = [k for k, u in units.items() if any(c not in u for c in cfgs)]
    for k in missing:
        print(f"WARNING: {k[2]} lacks some configurations; left out", file=sys.stderr)
        del units[k]

    def rate(us, c):
        t = sum(u[c][1] for u in us)
        return sum(u[c][0] for u in us) / t if t > 0 else 0.0

    def ratio(us, c):
        b = rate(us, "today")
        return rate(us, c) / b if b > 0 else (math.inf if rate(us, c) > 0 else math.nan)

    def interval(us, c, by_source=False):
        if by_source:
            g = collections.defaultdict(list)
            for u in us:
                g[u["src"]].append(u)
            groups = list(g.values())
        vals = []
        for _ in range(a.resamples):
            if by_source:
                s = [u for _ in groups for u in groups[rng.randrange(len(groups))]]
            else:
                s = [us[rng.randrange(len(us))] for _ in us]
            vals.append(ratio(s, c))
        vals = sorted(v for v in vals if not math.isnan(v))
        if not vals:
            return (math.nan, math.nan)
        return (vals[int(0.025 * (len(vals) - 1))], vals[int(0.975 * (len(vals) - 1))])

    def fmt(x):
        return "nan" if math.isnan(x) else "inf" if math.isinf(x) else f"{x:.3g}"

    def report(title, us):
        if not us:
            return
        ns = sorted(u["n"] for u in us)
        nsrc = len({u["src"] for u in us})
        succ = sum(u["today"][2] for u in us)
        trials = sum(u["today"][3] for u in us)
        print(f"\n## {title}: {len(us)} stuck diagrams from {nsrc} source knots, median {ns[len(ns) // 2]} "
              f"crossings (range {ns[0]}-{ns[-1]}); today: {succ}/{trials} embeddings made progress, "
              f"{rate(us, 'today'):.3g} crossings/s")
        print(f"   {'config':18s} {'successes':>10s} {'rem/s':>9s} {'vs today':>9s} "
              f"{'by diagram':>17s} {'by source knot':>17s}")
        for c in cfgs:
            if c == "today":
                continue
            lo, hi = interval(us, c)
            klo, khi = interval(us, c, by_source=True)
            print(f"   {c:18s} {sum(u[c][2] for u in us):10d} {rate(us, c):9.3g} {fmt(ratio(us, c)):>9s} "
                  f"{'[' + fmt(lo) + ', ' + fmt(hi) + ']':>17s} {'[' + fmt(klo) + ', ' + fmt(khi) + ']':>17s}")

    print(f"runs: {', '.join(a.run_dirs)}")
    print(f"tasks finished: {tasks}, failed: {len(failed)}" + (f" ({', '.join(failed)})" if failed else ""))
    print(f"stuck diagrams: {len(units)}; fingerprinted projections: {total_fp}; mismatches: {bad_fp}")

    print("\n# By corpus and depth")
    groups = collections.defaultdict(list)
    for k, u in units.items():
        groups[(k[0], k[1])].append(u)
    for g in sorted(groups):
        report(f"{g[0]}, {g[1]}", groups[g])

    for title, pick in (("depths 1-8", lambda d: d != "lol0_t0"), ("depth 0", lambda d: d == "lol0_t0")):
        print(f"\n# By size, {title}, pooled over corpora")
        for lo, hi in BANDS:
            us = [u for k, u in units.items() if pick(k[1]) and lo <= u["n"] < hi]
            report(f"{title}, {lo}-{hi if hi < 10**9 else 'inf'} crossings", us)

    print("\n# Each source knot's diagrams of 300+ crossings, all depths: ratio vs today")
    by_src = collections.defaultdict(list)
    for u in units.values():
        if u["n"] >= 300:
            by_src[u["src"]].append(u)
    others = [c for c in cfgs if c != "today"]
    print(f"   {'source':40s} {'diagrams':>8s} {'crossings':>13s} " + " ".join(f"{c:>15s}" for c in others))
    for src in sorted(by_src):
        us = by_src[src]
        ns = sorted(u["n"] for u in us)
        print(f"   {src:40s} {len(us):8d} {str(ns[0]) + '-' + str(ns[-1]):>13s} "
              + " ".join(f"{fmt(ratio(us, c)):>15s}" for c in others))

    if bad_fp or failed:
        print(f"\nFAILED: {bad_fp} fingerprint mismatches, {len(failed)} failed tasks", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
