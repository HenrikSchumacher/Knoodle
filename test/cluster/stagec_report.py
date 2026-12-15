#!/usr/bin/env python3
"""stagec_report.py -- the report on Stage C of the Simplify study (solver x randomization).

    python3 test/cluster/stagec_report.py RUN_DIR... [--baseline rand_simplex] [--seed 1] [--resamples 2000]

Each RUN_DIR is a study.sh run of study_plan.py --scale stagec: the retries
($STUDY_OUT/stagec_retries and stagec_retries_pilot, `simplify_study reapr`
without --shared-embeddings) and the end-to-end runs ($STUDY_OUT/stagec_e2e,
`simplify_study time`). Each task file's header says which kind it is. The
design is in docs/simplify-defaults-study.md, "Stage C: solver x
randomization". The arms are

    C1 rand_simplex    MCFSimplex, permute_randomQ and randomize_virtual_edgesQ on
    C2 fixed_simplex   MCFSimplex, both off
    C3 rand_relaxiv    RelaxIV for all three solves, both on
    C4 fixed_relaxiv   RelaxIV, both off

and every ratio is against --baseline (C1, Stage B's recommendation).

Retries. Every arm builds its own embeddings, so arms are paired by stuck
diagram and relabeling, not by embedding. One chain is one (diagram, arm,
relabeling): E embeddings (--embeddings in the plan, 8), each with up to 25
rotations that stop at the first progress. The report reads a chain as Rattle
would: in order, stopping at the first embedding that makes progress. With
randomization off every embedding of a chain is the same one, and the
harness's Reapr carries on drawing rotations, so embedding e of a fixed arm is
rotations 25e+1 to 25e+25 of one embedding. For each arm:

    embed s      mean seconds to build an embedding (every embedding built)
    rot s        seconds per rotation tried (projection and pass phase, no fingerprint)
    P(1st)       chance that the first embedding makes progress (Stage B's unit)
    P(chain)     chance that one of the E embeddings does; Rattle tries 25, so
                 1 - P(chain) overstates how often a run would end here
    cx/succ      crossings removed by the first progress, max(0, in - out), per success
    rate         crossings removed per second over whole chains: the removals
                 over the embedding and rotation time spent up to and including
                 the first progress (all E embeddings when none made progress)
    rate(1st)    the same for the first embedding alone: Stage B's metric

The ratio of rates has two 95% bootstrap intervals, resampling stuck diagrams
(all of one diagram's relabelings stay together) and source knots (as
views_report.py). The hazard table gives, for each embedding number e, the
chance that embedding e makes progress when embeddings 1 to e-1 did not. It
falls with e in every arm, since the hard diagrams are the ones left; a
faster fall under randomization off than under randomization on is the price
of rotating one embedding instead of drawing a fresh one.

End to end. One row per knot, arm and relabeling; every arm starts from the
same relabelings. For each arm: total and median Simplify seconds, the ratio of
total seconds to the baseline's (a bootstrap interval resampling knots), final
crossings, unknots recognised (0 crossings left), runs that left a summand not
proven minimal, and, run by run against the baseline, how often the arm ended
with fewer, the same or more crossings. Peak memory is the task's high-water
mark: the harness reads getrusage once per run, so a row reports the largest
footprint of every run before it in the same task, whatever the arm.

The harness times a run by the wall clock, so a run that SLURM suspended part
way through (sacct's Suspended field) carries the pause in its seconds. List
such runs in RUN_DIR/untimed_runs.tsv, a header line and then one line per run:
file (as in the task file), relabeling, and a free-text reason. That knot and
relabeling then leaves the timing of every arm, so the arms stay paired; it
still counts for final crossings, unknots and fingerprints.

Checks: every fingerprinted projection of the retries must match its input,
and every run of one knot (all arms and relabelings) must end with the same
fingerprint. Exits 1 if one does not, or if a task failed.
"""
import argparse
import collections
import csv
import glob
import math
import os
import random
import statistics
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from views_report import BANDS, SHAPE_BANDS, unit_keys  # noqa: E402

ARMS = [("rand_simplex", "C1"), ("fixed_simplex", "C2"), ("rand_relaxiv", "C3"), ("fixed_relaxiv", "C4")]
LABEL = dict(ARMS)
# (description, numerator arm, denominator arm) or the interaction.
EFFECTS = [
    ("RelaxIV / MCFSimplex, randomization on   (C3/C1)", ("rand_relaxiv",), ("rand_simplex",)),
    ("RelaxIV / MCFSimplex, randomization off  (C4/C2)", ("fixed_relaxiv",), ("fixed_simplex",)),
    ("off / on, MCFSimplex                     (C2/C1)", ("fixed_simplex",), ("rand_simplex",)),
    ("off / on, RelaxIV                        (C4/C3)", ("fixed_relaxiv",), ("rand_relaxiv",)),
    ("interaction (C4/C2) / (C3/C1)", ("fixed_relaxiv", "rand_simplex"), ("fixed_simplex", "rand_relaxiv")),
]
FP_TOLERANCE = 1e-4


def fmt(x, digits=3):
    if x is None or (isinstance(x, float) and math.isnan(x)):
        return "nan"
    if isinstance(x, float) and math.isinf(x):
        return "inf"
    return f"{x:.{digits}g}"


def div(a, b):
    return a / b if b > 0 else (math.inf if a > 0 else math.nan)


def bootstrap(cols, groups, stats, resamples, rng):
    """95% intervals of each stat(sums) over resamples of `groups` (lists of unit indices).

    cols maps a name to one value per unit; each stat takes the dict of column
    sums over a resample. One resample serves every stat."""
    vals = [[] for _ in stats]
    for _ in range(resamples):
        pick = [i for _ in groups for i in groups[rng.randrange(len(groups))]]
        sums = {k: sum(map(v.__getitem__, pick)) for k, v in cols.items()}
        for j, f in enumerate(stats):
            x = f(sums)
            if not math.isnan(x):
                vals[j].append(x)
    out = []
    for v in vals:
        v.sort()
        out.append((v[int(0.025 * (len(v) - 1))], v[int(0.975 * (len(v) - 1))]) if v else (math.nan, math.nan))
    return out


def interval(lohi):
    return f"[{fmt(lohi[0])}, {fmt(lohi[1])}]"


def read_runs(run_dirs):
    """(retry rows, end-to-end rows, tasks finished, failed, unfinished, untimed runs)."""
    retry, e2e, untimed = [], [], {}
    tasks, failed, unfinished = 0, [], []
    for d in run_dirs:
        if not os.path.isdir(d):
            sys.exit(f"no run directory {d}")
        listed = os.path.join(d, "untimed_runs.tsv")
        if os.path.exists(listed):
            with open(listed) as f:
                for r in csv.DictReader(f, delimiter="\t"):
                    untimed[(r["file"], int(r["relabeling"]))] = r.get("reason", "")
        for path in sorted(glob.glob(os.path.join(d, "task_*.tsv"))):
            done = path[:-4] + ".done"
            if os.path.exists(done):
                tasks += 1
                with open(done) as f:
                    if f.read().strip() != "0":
                        failed.append(path[:-4])
            else:
                unfinished.append(path[:-4])
            with open(path) as f:
                reader = csv.DictReader(f, delimiter="\t")
                cols = reader.fieldnames or []
                if "embedding" in cols:
                    retry += list(reader)
                elif "seconds" in cols:
                    e2e += list(reader)
                elif cols:
                    sys.exit(f"{path}: neither a reapr nor a time task")
    return retry, e2e, tasks, failed, unfinished, untimed


def arm_order(names, baseline):
    known = [a for a, _ in ARMS if a in names]
    arms = known + sorted(n for n in names if n not in LABEL)
    if baseline not in arms:
        sys.exit(f"no `{baseline}` arm in the rows (--baseline)")
    return arms


# ---------------------------------------------------------------- retries

def retries_units(rows):
    """Per stuck diagram: n, source knot, corpus, depth and per-arm chain statistics."""
    E = 1 + max(int(r["embedding"]) for r in rows)
    R = 1 + max(int(r["relabeling"]) for r in rows)
    chains = collections.defaultdict(dict)   # (file, arm, relabeling) -> {embedding: row}
    for r in rows:
        chains[(r["file"], r["config"], int(r["relabeling"]))][int(r["embedding"])] = r
    arms_seen = sorted({r["config"] for r in rows})

    by_file = collections.defaultdict(dict)
    for (file, arm, rl), ch in chains.items():
        by_file[file].setdefault(arm, {})[rl] = ch

    units, incomplete = {}, 0
    for file, arms in by_file.items():
        if set(arms) != set(arms_seen) or any(
                set(rls) != set(range(R)) or any(len(ch) != E for ch in rls.values()) for rls in arms.values()):
            incomplete += 1
            continue
        corpus, depth, diagram, src = unit_keys(file)
        u = {"n": None, "src": src, "corpus": corpus, "depth": depth, "arm": {}}
        for arm, rls in arms.items():
            s = {"chain_removed": 0, "chain_seconds": 0.0, "chains": 0, "chain_succ": 0,
                 "first_removed": 0, "first_seconds": 0.0, "first_succ": 0,
                 "embeds": 0, "embed_seconds": 0.0, "rotations": 0, "rotation_seconds": 0.0,
                 "at_risk": [0] * E, "events": [0] * E, "shape": []}
            for rl, ch in rls.items():
                s["chains"] += 1
                found = False
                for e in range(E):
                    r = ch[e]
                    if u["n"] is None:
                        u["n"] = int(r["in_crossings"])
                    t = float(r["embed_seconds"]) + float(r["rotation_seconds"])
                    s["embeds"] += 1
                    s["embed_seconds"] += float(r["embed_seconds"])
                    s["rotations"] += int(r["rotations_tried"])
                    s["rotation_seconds"] += float(r["rotation_seconds"])
                    progress = r["first_progress"] != "0"
                    removed = max(0, int(r["in_crossings"]) - int(r["out_crossings"])) if progress else 0
                    if e == 0:
                        s["first_seconds"] += t
                        s["first_removed"] += removed
                        s["first_succ"] += progress
                        if r.get("len_cells"):
                            s["shape"].append((float(r["len_cells"]), float(r["width_cells"]),
                                               int(r["level_range"])))
                    if not found:
                        s["at_risk"][e] += 1
                        s["chain_seconds"] += t
                        if progress:
                            found = True
                            s["events"][e] += 1
                            s["chain_succ"] += 1
                            s["chain_removed"] += removed
            u["arm"][arm] = s
        units[diagram] = u
    return units, E, R, incomplete


def retries_report(rows, base, resamples, rng):
    arms = arm_order({r["config"] for r in rows}, base)
    units, E, R, incomplete = retries_units(rows)
    fp = sum(int(r["fp_checked"]) for r in rows if r["fp_checked"] != "-")
    bad = sum(int(r["fp_mismatches"]) for r in rows if r["fp_mismatches"] != "-")
    print("\n# Retries")
    print(f"stuck diagrams: {len(units)} ({incomplete} incomplete ones left out); {R} relabelings x {E} "
          f"embeddings x {len(arms)} arms each; fingerprinted projections: {fp}; mismatches: {bad}")
    effects = [e for e in EFFECTS if all(a in arms for a in e[1] + e[2])]

    def rate(sums, arm, kind="chain"):
        return div(sums[f"{kind}_removed_{arm}"], sums[f"{kind}_seconds_{arm}"])

    def table(title, us, with_ci):
        if not us:
            return
        ns = sorted(u["n"] for u in us)
        nsrc = len({u["src"] for u in us})
        print(f"\n## {title}: {len(us)} stuck diagrams from {nsrc} source knots, median {ns[len(ns) // 2]} "
              f"crossings (range {ns[0]}-{ns[-1]})")
        tot = {}
        for a in arms:
            for k in ("chain_removed", "chain_seconds", "first_removed", "first_seconds"):
                tot[f"{k}_{a}"] = sum(u["arm"][a][k] for u in us)
        cis = {}
        if with_ci:
            cols = {}
            for a in arms:
                cols[f"chain_removed_{a}"] = [u["arm"][a]["chain_removed"] for u in us]
                cols[f"chain_seconds_{a}"] = [u["arm"][a]["chain_seconds"] for u in us]
            stats = [lambda s, a=a: div(rate(s, a), rate(s, base)) for a in arms if a != base]
            stats += [lambda s, e=e: div(math.prod(rate(s, a) for a in e[1]), math.prod(rate(s, a) for a in e[2]))
                      for e in effects]
            by_diagram = bootstrap(cols, [[i] for i in range(len(us))], stats, resamples, rng)
            g = collections.defaultdict(list)
            for i, u in enumerate(us):
                g[u["src"]].append(i)
            by_knot = bootstrap(cols, list(g.values()), stats, resamples, rng)
            cis = {"diagram": by_diagram, "knot": by_knot}
        print(f"   {'arm':19s} {'embed s':>9s} {'rot s':>9s} {'P(1st)':>7s} {'P(chain)':>8s} {'cx/succ':>8s} "
              f"{'rate':>9s} {'rate(1st)':>9s} {'vs ' + base:>17s}"
              + (f" {'by diagram':>17s} {'by source knot':>17s}" if with_ci else ""))
        j = 0
        for a in arms:
            ss = [u["arm"][a] for u in us]
            emb = sum(s["embeds"] for s in ss)
            chains = sum(s["chains"] for s in ss)
            succ = sum(s["chain_succ"] for s in ss)
            line = (f"   {a + ' (' + LABEL.get(a, '?') + ')':19s} "
                    f"{fmt(div(sum(s['embed_seconds'] for s in ss), emb)):>9s} "
                    f"{fmt(div(sum(s['rotation_seconds'] for s in ss), sum(s['rotations'] for s in ss))):>9s} "
                    f"{sum(s['first_succ'] for s in ss) / chains:7.3f} {succ / chains:8.3f} "
                    f"{fmt(div(sum(s['chain_removed'] for s in ss), succ)):>8s} "
                    f"{fmt(rate(tot, a)):>9s} {fmt(rate(tot, a, 'first')):>9s} "
                    f"{fmt(div(rate(tot, a), rate(tot, base))):>17s}")
            if with_ci:
                if a == base:
                    line += f" {'':>17s} {'':>17s}"
                else:
                    line += f" {interval(cis['diagram'][j]):>17s} {interval(cis['knot'][j]):>17s}"
                    j += 1
            print(line)
        if effects and with_ci:
            print(f"   effects on the rate{'':31s} {'ratio':>9s}" + (f" {'by diagram':>17s} {'by source knot':>17s}"
                                                                  if with_ci else ""))
            for k, e in enumerate(effects):
                val = div(math.prod(rate(tot, a) for a in e[1]), math.prod(rate(tot, a) for a in e[2]))
                line = f"   {e[0]:50s} {fmt(val):>9s}"
                if with_ci:
                    m = len(arms) - 1 + k
                    line += f" {interval(cis['diagram'][m]):>17s} {interval(cis['knot'][m]):>17s}"
                print(line)

    def hazards(title, us):
        if not us:
            return
        print(f"\n## {title}: P(embedding e makes progress | embeddings 1..e-1 did not), at risk in ()")
        print(f"   {'e':>3s} " + " ".join(f"{a + ' (' + LABEL.get(a, '?') + ')':>22s}" for a in arms))
        for e in range(E):
            cells = []
            for a in arms:
                n = sum(u["arm"][a]["at_risk"][e] for u in us)
                k = sum(u["arm"][a]["events"][e] for u in us)
                cells.append(f"{(fmt(k / n) if n else '-') + ' (' + str(n) + ')':>22s}")
            print(f"   {e + 1:3d} " + " ".join(cells))

    for title, pick in (("depths 1-8", lambda d: d != "lol0_t0"), ("depth 0", lambda d: d == "lol0_t0")):
        print(f"\n# Retries by size, {title}, pooled over corpora")
        for lo, hi in BANDS:
            us = [u for u in units.values() if pick(u["depth"]) and lo <= u["n"] < hi]
            table(f"{title}, {lo}-{hi if hi < 10**9 else 'inf'} crossings", us, True)
        us = [u for u in units.values() if pick(u["depth"])]
        table(f"{title}, all sizes", us, True)

    for title, pick in (("depths 1-8", lambda d: d != "lol0_t0"), ("depth 0", lambda d: d == "lol0_t0")):
        print(f"\n# Hazard by embedding number, {title}")
        for lo, hi in BANDS:
            us = [u for u in units.values() if pick(u["depth"]) and lo <= u["n"] < hi]
            hazards(f"{title}, {lo}-{hi if hi < 10**9 else 'inf'} crossings", us)

    print("\n# Retries by corpus and depth (no intervals)")
    groups = collections.defaultdict(list)
    for u in units.values():
        groups[(u["corpus"], u["depth"])].append(u)
    for g in sorted(groups):
        table(f"{g[0]}, {g[1]}", groups[g], False)

    print("\n# Embedding shape: medians over first embeddings, in OrthoDraw grid cells (l, w: the longer")
    print("# and shorter horizontal extents; levels: the level range)")
    print(f"   {'crossings':>12s} " + " ".join(f"{a:>24s}" for a in arms))
    print(f"   {'':>12s} " + " ".join(f"{'n     l     w  levels':>24s}" for _ in arms))
    for lo, hi in SHAPE_BANDS:
        us = [u for u in units.values() if lo <= u["n"] < hi]
        if not us:
            continue
        cells = []
        for a in arms:
            sh = [t for u in us for t in u["arm"][a]["shape"]]
            if not sh:
                cells.append(f"{'-':>24s}")
                continue
            med = [statistics.median(t[i] for t in sh) for i in range(3)]
            cells.append(f"{len(sh):>6d} {med[0]:5.0f} {med[1]:5.0f} {med[2]:7.0f}")
        print(f"   {str(lo) + '-' + (str(hi) if hi < 10**9 else ''):>12s} " + " ".join(f"{c:>24s}" for c in cells))
    return bad


# ---------------------------------------------------------------- end to end

def fingerprint_values(s):
    return None if s in ("-", "") else [float(x) for x in s.split(",")]


def fingerprints_agree(a, b):
    return a is None or b is None or (len(a) == len(b) and all(
        abs(x - y) <= FP_TOLERANCE * max(1.0, abs(x), abs(y)) for x, y in zip(a, b)))


def e2e_report(rows, base, resamples, rng, untimed):
    arms = arm_order({r["config"] for r in rows}, base)
    effects = [e for e in EFFECTS if all(a in arms for a in e[1] + e[2])]
    knots = collections.defaultdict(lambda: collections.defaultdict(dict))   # file -> arm -> relabeling -> row
    for r in rows:
        knots[r["file"]][r["config"]][int(r["relabeling"])] = r

    mismatched = []
    for file, by_arm in knots.items():
        fps = [(a, rl, fingerprint_values(r["fingerprint"])) for a, rls in by_arm.items() for rl, r in rls.items()]
        ref = next((f for _, _, f in fps if f is not None), None)
        for a, rl, f in fps:
            if not fingerprints_agree(ref, f):
                mismatched.append(f"{file} {a} relabeling {rl}")
    for m in mismatched:
        print(f"fingerprint disagrees with the knot's other runs: {m}", file=sys.stderr)

    # A knot counts once every arm has the same relabelings.
    complete = {}
    for file, by_arm in knots.items():
        rls = {a: set(v) for a, v in by_arm.items()}
        if set(by_arm) == set(arms) and len({frozenset(s) for s in rls.values()}) == 1:
            complete[file] = by_arm
    print("\n# End to end")
    print(f"knots: {len(complete)} complete ({len(knots) - len(complete)} incomplete left out); runs: {len(rows)}; "
          f"fingerprint disagreements: {len(mismatched)}")
    for (file, rl), why in sorted(untimed.items()):
        print(f"untimed: {file} relabeling {rl} ({why})" + ("" if file in knots else " -- no such knot"))

    def corpus_of(file):
        parts = os.path.normpath(file).split(os.sep)
        i = len(parts) - 1 - parts[::-1].index("pd")
        return f"{parts[i - 2]} {parts[i - 1]}"

    groups = collections.defaultdict(list)
    for file in complete:
        groups[corpus_of(file)].append(file)
    order = sorted(groups, key=lambda g: statistics.median(
        int(next(iter(next(iter(complete[f].values())).values()))["in_crossings"]) for f in groups[g]))

    def table(title, files):
        runs = {a: [r for f in files for r in complete[f][a].values()] for a in arms}
        ins = sorted(int(next(iter(complete[f][base].values()))["in_crossings"]) for f in files)
        rss = max(float(r["peak_rss_mib"]) for a in arms for r in runs[a])
        timed = {a: [(f, rl, r) for f in files for rl, r in complete[f][a].items() if (f, rl) not in untimed]
                 for a in arms}
        left_out = len(runs[base]) - len(timed[base])
        print(f"\n## {title}: {len(files)} knots, median {ins[len(ins) // 2]} crossings (range {ins[0]}-{ins[-1]}), "
              f"{len(runs[base])} runs per arm" + (f" ({left_out} untimed)" if left_out else "")
              + f"; largest task high-water mark {rss:.0f} MiB")
        cols = {a: [sum(float(r["seconds"]) for rl, r in complete[f][a].items() if (f, rl) not in untimed)
                    for f in files] for a in arms}
        tot = {a: sum(v) for a, v in cols.items()}
        stats = [lambda s, a=a: div(s[a], s[base]) for a in arms if a != base]
        stats += [lambda s, e=e: div(math.prod(s[a] for a in e[1]), math.prod(s[a] for a in e[2])) for e in effects]
        cis = bootstrap(cols, [[i] for i in range(len(files))], stats, resamples, rng)
        print(f"   {'arm':19s} {'total s':>10s} {'median s':>9s} {'vs ' + base:>17s} {'by knot':>17s} "
              f"{'mean cx':>8s} {'unknots':>7s} {'stuck runs':>10s} {'fewer/same/more cx':>19s}")
        j = 0
        for a in arms:
            rs = runs[a]
            line = (f"   {a + ' (' + LABEL.get(a, '?') + ')':19s} {tot[a]:10.4g} "
                    f"{fmt(statistics.median(float(t[2]['seconds']) for t in timed[a]) if timed[a] else math.nan):>9s} "
                    f"{fmt(div(tot[a], tot[base])):>17s} ")
            if a == base:
                line += f"{'':>17s} "
            else:
                line += f"{interval(cis[j]):>17s} "
                j += 1
            cmp = collections.Counter()
            if a != base:
                for f in files:
                    for rl, r in complete[f][a].items():
                        b = int(complete[f][base][rl]["out_crossings"])
                        o = int(r["out_crossings"])
                        cmp["fewer" if o < b else "same" if o == b else "more"] += 1
            line += (f"{statistics.mean(int(r['out_crossings']) for r in rs):8.4g} "
                     f"{sum(1 for r in rs if int(r['out_crossings']) == 0):7d} "
                     f"{sum(1 for r in rs if int(r['stuck']) > 0):10d} "
                     + (f"{str(cmp['fewer']) + '/' + str(cmp['same']) + '/' + str(cmp['more']):>19s}"
                        if a != base else f"{'':>19s}"))
            print(line)
        if effects:
            print(f"   effects on the time{'':31s} {'ratio':>9s} {'by knot':>17s}")
            for k, e in enumerate(effects):
                val = div(math.prod(tot[a] for a in e[1]), math.prod(tot[a] for a in e[2]))
                print(f"   {e[0]:50s} {fmt(val):>9s} {interval(cis[len(arms) - 1 + k]):>17s}")

    for g in order:
        table(g, groups[g])
    if len(groups) > 1:
        table("all corpora", list(complete))
    return len(mismatched)


def main(argv):
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("run_dirs", nargs="+")
    p.add_argument("--baseline", default="rand_simplex", help="the arm every other is compared with")
    p.add_argument("--seed", type=int, default=1)
    p.add_argument("--resamples", type=int, default=2000)
    a = p.parse_args(argv)
    rng = random.Random(a.seed)

    retry, e2e, tasks, failed, unfinished, untimed = read_runs(a.run_dirs)
    print(f"runs: {', '.join(a.run_dirs)}")
    print(f"tasks finished: {tasks}, failed: {len(failed)}, not finished: {len(unfinished)}"
          + (f"\nfailed: {', '.join(failed)}" if failed else ""))
    bad = 0
    if retry:
        bad += retries_report(retry, a.baseline, a.resamples, rng)
    if e2e:
        bad += e2e_report(e2e, a.baseline, a.resamples, rng, untimed)
    if not retry and not e2e:
        sys.exit("no rows in the run directories")
    if bad or failed:
        print(f"\nFAILED: {bad} fingerprint problems, {len(failed)} failed tasks", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
