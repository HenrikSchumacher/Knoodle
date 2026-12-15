#!/usr/bin/env python3
"""staged_report.py -- the report on Stage D of the Simplify study (randomization, timed fairly).

    python3 test/cluster/staged_report.py E2E_DIR [--embed DIR] [--stagec DIR]
                                          [--baseline p0v0_simplex] [--seed 1] [--resamples 2000]

E2E_DIR is a study.sh run of 1_staged_e2e.tasks (study_plan.py --scale staged),
--embed a run of 2_staged_embed.tasks, and --stagec Stage C's end-to-end run
($STUDY_OUT/stagec_e2e), whose samples, seeds and relabelings Stage D reuses.
The design is in docs/simplify-defaults-study.md, "Stage D: randomization,
timed fairly". The arms are pPvV_SOLVER: P = permute_randomQ, V =
randomize_virtual_edgesQ, SOLVER = simplex (MCFSimplex) or relaxiv (RelaxIV for
all three solves). Every ratio is against --baseline, p0v0_simplex: main once
PR #72 merges.

End to end. One process per knot and relabeling ran Simplify with Reapr off
(the row pass_phase: the pass phase, which no arm changes), then the 8 arms in
one row of a Williams Latin square. A process counts once it has all nine
rows. Times are CPU seconds (user + system). A process with a run whose wall
time exceeds its CPU time by more than 5% + 1 s is listed as stalled and left
out of the wall-time column only. For each corpus, for the big corpora (median
input of 20,000 crossings or more), for the small ones and for all:

    cpu s        total CPU seconds over the processes
    vs base      its ratio to the baseline's, with a 95% bootstrap interval
                 resampling knots (a knot's relabelings stay together)
    after pass   the same for each run's time minus its process's pass phase:
                 the part of Simplify that the arms can change
    wall         the ratio of total wall seconds, stalled processes left out
    mean cx      final crossings
    f/s/m        run by run against the baseline: fewer, the same, more crossings
    unknots      runs that ended with 0 crossings
    peak MiB     the largest peak memory of one run (Linux; '-' elsewhere)

then the effects, with the same intervals, on CPU time and on time after the
pass phase: each randomization setting against both off, within each solver
(and their interaction), and RelaxIV against MCFSimplex at each setting.

Position. A fit of log CPU time on process + arm + position (processes whose
baseline run took at least 0.1 s) gives the factor for each position, and each
arm's geometric-mean ratio to the baseline with and without the position term.
Balanced order should make the two agree.

Stage C (--stagec). p0v0 and p1v0 are deterministic (OrthoDraw's
std::random_device is used only by randomize_virtual_edgesQ at bends 0), so
p0v0_SOLVER must end exactly as Stage C's fixed_SOLVER did; p1v1 against
rand_SOLVER is reported but may differ. The order bias of Stage C: for each of
its arms, Stage C's wall time over Stage D's for the same runs (Stage C's
untimed_runs.tsv honoured), by the position the arm had in every Stage C
process (rand_simplex 1st, rand_relaxiv 2nd, fixed_simplex 3rd, fixed_relaxiv
4th).

Per embedding (--embed). embed-check rows: each arm embedded each stuck
diagram 4 times in a row as Rattle would. The first embedding of each is left
out. By size band: the median CPU seconds per embedding, and the
geometric-mean ratio to p0v0 of the same solver over diagrams, with a
bootstrap interval resampling diagrams. p0v0 must build the same embedding
every time (one hash per diagram).

Exits 1 if a task failed, a knot's runs disagree on the fingerprint, p0v0
does not reproduce Stage C, or a p0v0 diagram has more than one embedding.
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
from stagec_report import FP_TOLERANCE, bootstrap, fmt, interval  # noqa: E402

SOLVERS = ["simplex", "relaxiv"]
RANDOM = ["p0v0", "p1v0", "p0v1", "p1v1"]
ARMS = [f"{r}_{s}" for s in SOLVERS for r in RANDOM]
PASS = "pass_phase"
STALL_FRACTION, STALL_SECONDS = 0.05, 1.0
BIG = 20000            # median input crossings of a big corpus
FIT_MIN_SECONDS = 0.1  # the baseline run's CPU time, for a process to enter the position fit
TWINS = {"p0v0_simplex": "fixed_simplex", "p0v0_relaxiv": "fixed_relaxiv",
         "p1v1_simplex": "rand_simplex", "p1v1_relaxiv": "rand_relaxiv"}
DETERMINISTIC = ("p0v0_simplex", "p0v0_relaxiv")
STAGEC_POSITION = {"rand_simplex": 1, "rand_relaxiv": 2, "fixed_simplex": 3, "fixed_relaxiv": 4}
EMBED_BANDS = [(0, 300), (300, 3000), (3000, 10000), (10000, math.inf)]


def effects():
    """(description, numerator arms, denominator arms): a ratio of products of sums."""
    out = []
    for s in SOLVERS:
        for r in ("p1v0", "p0v1", "p1v1"):
            out.append((f"{r} / p0v0, {s}", (f"{r}_{s}",), (f"p0v0_{s}",)))
        out.append((f"interaction p1v1 p0v0 / (p1v0 p0v1), {s}",
                    (f"p1v1_{s}", f"p0v0_{s}"), (f"p1v0_{s}", f"p0v1_{s}")))
    for r in RANDOM:
        out.append((f"relaxiv / simplex, {r}", (f"{r}_relaxiv",), (f"{r}_simplex",)))
    return out


def ratio_of(num, den):
    return lambda s: (math.prod(s[a] for a in num) / math.prod(s[a] for a in den)
                      if all(s[a] > 0 for a in den) else math.nan)


def read_dir(d, want):
    """Rows of the task files in d whose header has the column `want`; tasks finished, failed, unfinished."""
    if not os.path.isdir(d):
        sys.exit(f"no run directory {d}")
    rows, tasks, failed, unfinished = [], 0, [], []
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
            if reader.fieldnames and want not in reader.fieldnames:
                sys.exit(f"{path}: not a Stage D task file (no column {want})")
            rows += list(reader)
    return rows, tasks, failed, unfinished


def corpus_of(path):
    parts = path.split("/")
    return f"{parts[-4]} {parts[-3]}" if len(parts) >= 4 else "-"


def fingerprints_agree(a, b):
    if a == b:
        return True
    try:
        x, y = [float(v) for v in a.split(",")], [float(v) for v in b.split(",")]
    except ValueError:
        return False
    return len(x) == len(y) and all(abs(p - q) <= FP_TOLERANCE * max(1.0, abs(p)) for p, q in zip(x, y))


def stalled(r):
    wall, cpu = float(r["seconds"]), float(r["cpu_seconds"])
    return wall > (1 + STALL_FRACTION) * cpu + STALL_SECONDS


def peak(r):
    try:
        return float(r["run_peak_rss_mib"])
    except (KeyError, ValueError):
        return None


# ---- end to end ---------------------------------------------------------------

def processes(rows):
    """{(file, relabeling): {config: row}} for the complete processes; and the incomplete count."""
    by = collections.defaultdict(dict)
    for r in rows:
        by[(r["file"], int(r["relabeling"]))][r["config"]] = r
    complete = {k: v for k, v in by.items() if PASS in v and all(a in v for a in ARMS)}
    return complete, len(by) - len(complete)


def table(name, procs, base, resamples, rng, show_effects):
    knots = sorted({f for f, _ in procs})
    if not knots:
        return
    kidx = {f: i for i, f in enumerate(knots)}
    zeros = lambda: [0.0] * len(knots)
    cols = {}
    for a in ARMS:
        cols[a], cols["rest " + a], cols["wall " + a] = zeros(), zeros(), zeros()
    tally = {a: [0, 0, 0] for a in ARMS}
    cx, unknots, peaks = collections.Counter(), collections.Counter(), {}
    pass_cpu, stall = 0.0, 0
    for (f, rl), v in procs.items():
        i = kidx[f]
        p_cpu = float(v[PASS]["cpu_seconds"])
        pass_cpu += p_cpu
        stalledQ = any(stalled(v[a]) for a in ARMS + [PASS])
        stall += stalledQ
        b_cx = int(v[base]["out_crossings"])
        for a in ARMS:
            r = v[a]
            cpu = float(r["cpu_seconds"])
            cols[a][i] += cpu
            cols["rest " + a][i] += cpu - p_cpu
            if not stalledQ:
                cols["wall " + a][i] += float(r["seconds"])
            c = int(r["out_crossings"])
            cx[a] += c
            unknots[a] += c == 0
            if a != base:
                tally[a][0 if c < b_cx else 1 if c == b_cx else 2] += 1
            m = peak(r)
            if m is not None:
                peaks[a] = max(peaks.get(a, 0.0), m)
    n = len(procs)
    groups = [[i] for i in range(len(knots))]
    stats = []
    for a in ARMS:
        stats += [ratio_of((a,), (base,)), ratio_of(("rest " + a,), ("rest " + base,))]
    effs = effects()
    if show_effects:
        for _, num, den in effs:
            stats += [ratio_of(num, den), ratio_of(tuple("rest " + x for x in num), tuple("rest " + x for x in den))]
    ivs = bootstrap(cols, groups, stats, resamples, rng) if resamples else None
    iv = lambda j: interval(ivs[j]) if ivs else ""
    sums = {k: sum(v) for k, v in cols.items()}
    total = sums[base]
    print(f"\n## {name}: {len(knots)} knots, {n} processes; pass phase {fmt(pass_cpu)} cpu s "
          f"({fmt(100 * pass_cpu / total if total > 0 else math.nan)}% of {base}'s total)"
          + (f"; {stall} processes stalled (left out of wall)" if stall else ""))
    print(f"   {'arm':14s} {'cpu s':>9s} {'vs base':>8s} {'by knot':>17s} {'after pass':>10s} {'by knot':>17s}"
          f" {'wall':>7s} {'mean cx':>9s} {'f/s/m':>12s} {'unknots':>7s} {'peak MiB':>8s}")
    for j, a in enumerate(ARMS):
        rest_ratio = ratio_of(("rest " + a,), ("rest " + base,))(sums)
        wall_ratio = ratio_of(("wall " + a,), ("wall " + base,))(sums)
        fsm = "" if a == base else "/".join(map(str, tally[a]))
        mib = fmt(peaks[a], 4) if a in peaks else "-"
        print(f"   {a:14s} {fmt(sums[a], 4):>9s} {fmt(sums[a] / total if total > 0 else math.nan):>8s}"
              f" {'' if a == base else iv(2 * j):>17s} {fmt(rest_ratio):>10s}"
              f" {'' if a == base else iv(2 * j + 1):>17s} {fmt(wall_ratio):>7s}"
              f" {fmt(cx[a] / n, 5):>9s} {fsm:>12s} {unknots[a]:>7d} {mib:>8s}")
    if show_effects:
        print(f"   {'effect':42s} {'cpu':>7s} {'by knot':>17s} {'after pass':>10s} {'by knot':>17s}")
        k0 = 2 * len(ARMS)
        for j, (desc, num, den) in enumerate(effs):
            whole = ratio_of(num, den)(sums)
            rest = ratio_of(tuple("rest " + x for x in num), tuple("rest " + x for x in den))(sums)
            print(f"   {desc:42s} {fmt(whole):>7s} {iv(k0 + 2 * j):>17s} {fmt(rest):>10s}"
                  f" {iv(k0 + 2 * j + 1):>17s}")


def position_fit(name, procs, base):
    """log cpu = process + arm + position, by backfitting; arm factors with and without the position term."""
    data = []
    keys = [k for k, v in procs.items() if float(v[base]["cpu_seconds"]) >= FIT_MIN_SECONDS]
    for k in keys:
        for a in ARMS:
            r = procs[k][a]
            t = float(r["cpu_seconds"])
            if t > 0:
                data.append((k, a, int(r["position"]), math.log(t)))
    if not data:
        return

    def fit(with_position):
        mu = collections.defaultdict(float)
        al = collections.defaultdict(float)
        be = collections.defaultdict(float)
        for _ in range(200):
            acc = collections.defaultdict(list)
            for k, a, p, y in data:
                acc[k].append(y - al[a] - be[p])
            mu = {k: statistics.fmean(v) for k, v in acc.items()}
            acc = collections.defaultdict(list)
            for k, a, p, y in data:
                acc[a].append(y - mu[k] - be[p])
            al = {a: statistics.fmean(v) for a, v in acc.items()}
            b0 = al[base]
            al = collections.defaultdict(float, {a: x - b0 for a, x in al.items()})
            if with_position:
                acc = collections.defaultdict(list)
                for k, a, p, y in data:
                    acc[p].append(y - mu[k] - al[a])
                be = {p: statistics.fmean(v) for p, v in acc.items()}
                m = statistics.fmean(be.values())
                be = collections.defaultdict(float, {p: x - m for p, x in be.items()})
        return al, be

    al0, _ = fit(False)
    al1, be = fit(True)
    print(f"\n## position, {name}: {len(keys)} processes whose {base} run took >= {FIT_MIN_SECONDS} s")
    print("   position factor (geometric, mean position = 1): "
          + "  ".join(f"{p}: {fmt(math.exp(be[p]))}" for p in sorted(be)))
    print(f"   {'arm':14s} {'vs base, arm only':>18s} {'arm + position':>15s}")
    for a in ARMS:
        print(f"   {a:14s} {fmt(math.exp(al0[a])):>18s} {fmt(math.exp(al1[a])):>15s}")


def stagec_compare(procs, stagec_dir):
    """Reproducibility of the deterministic arms, and Stage C's order bias. Returns the mismatch count."""
    rows, _, _, _ = read_dir(stagec_dir, "seconds")
    untimed = set()
    listed = os.path.join(stagec_dir, "untimed_runs.tsv")
    if os.path.exists(listed):
        with open(listed) as f:
            untimed = {(r["file"], int(r["relabeling"])) for r in csv.DictReader(f, delimiter="\t")}
    old = {(r["file"], int(r["relabeling"]), r["config"]): r for r in rows}
    print("\n# Against Stage C (the same samples, seeds and relabelings)")
    mismatches = 0
    for a, b in TWINS.items():
        same = diff = missing = 0
        for (f, rl), v in procs.items():
            o = old.get((f, rl, b))
            if o is None:
                missing += 1
            elif (o["out_crossings"], o["summand_list"]) == (v[a]["out_crossings"], v[a]["summand_list"]):
                same += 1
            else:
                diff += 1
        if a in DETERMINISTIC:
            mismatches += diff
        note = "must all be the same" if a in DETERMINISTIC else "may differ: randomize_virtual_edgesQ is random"
        print(f"   {a} against {b}: {same} the same, {diff} different, {missing} with no Stage C run ({note})")
    print("   Stage C wall time / Stage D wall time, same runs (big corpora; Stage C untimed and Stage D stalled"
          " runs left out)")
    for b, pos in sorted(STAGEC_POSITION.items(), key=lambda x: x[1]):
        a = next(x for x, y in TWINS.items() if y == b)
        c_sum = d_sum = 0.0
        runs = 0
        for (f, rl), v in procs.items():
            o = old.get((f, rl, b))
            if o is None or (f, rl) in untimed or stalled(v[a]) or int(v[a]["in_crossings"]) < BIG:
                continue
            c_sum += float(o["seconds"])
            d_sum += float(v[a]["seconds"])
            runs += 1
        ratio = c_sum / d_sum if d_sum > 0 else math.nan
        print(f"   {b:14s} (position {pos} in Stage C): {runs} runs, {fmt(ratio)}")
    return mismatches


# ---- per embedding ------------------------------------------------------------

def embed_report(rows, resamples, rng):
    """Returns the number of p0v0 diagrams with more than one embedding."""
    by = collections.defaultdict(lambda: collections.defaultdict(list))
    size = {}
    for r in rows:
        by[r["file"]][r["config"]].append(r)
        size[r["file"]] = int(r["in_crossings"])
    files = [f for f in by if all(a in by[f] for a in ARMS)]
    print(f"\n# Per embedding (embed-check, Rattle's path): {len(files)} stuck diagrams with every arm"
          f" ({len(by) - len(files)} incomplete left out); first embedding of each left out")
    bad = 0
    for a in ARMS:
        multi = sum(len({r["hash"] for r in by[f][a]}) > 1 for f in files)
        if a.startswith("p0v0"):
            bad += multi
        print(f"   {a:14s} diagrams whose embeddings differ: {multi} of {len(files)}")

    def per_embedding(f, a):
        ts = [float(r["cpu_seconds"]) for r in by[f][a] if int(r["embedding"]) > 0]
        return statistics.median(ts) if ts else math.nan

    for lo, hi in EMBED_BANDS:
        fs = [f for f in files if lo <= size[f] < hi]
        if not fs:
            continue
        print(f"\n## {lo}-{hi} crossings: {len(fs)} diagrams, median {statistics.median(size[f] for f in fs)} crossings")
        print(f"   {'arm':14s} {'median cpu s':>12s} {'vs p0v0 (geo)':>13s} {'by diagram':>17s}")
        for a in ARMS:
            t = [per_embedding(f, a) for f in fs]
            base = f"p0v0_{a.split('_')[1]}"
            lr = [math.log(per_embedding(f, a) / per_embedding(f, base)) for f in fs
                  if per_embedding(f, a) > 0 and per_embedding(f, base) > 0]
            if a == base or not lr:
                print(f"   {a:14s} {fmt(statistics.median(t)):>12s}")
                continue
            cols = {"lr": lr, "n": [1.0] * len(lr)}
            iv = bootstrap(cols, [[i] for i in range(len(lr))], [lambda s: math.exp(s["lr"] / s["n"])],
                           resamples, rng)[0] if resamples else (math.nan, math.nan)
            print(f"   {a:14s} {fmt(statistics.median(t)):>12s} {fmt(math.exp(statistics.fmean(lr))):>13s}"
                  f" {interval(iv):>17s}")
    return bad


def main(argv):
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("e2e_dir")
    p.add_argument("--embed", help="the run directory of 2_staged_embed.tasks")
    p.add_argument("--stagec", help="Stage C's end-to-end run directory")
    p.add_argument("--baseline", default="p0v0_simplex")
    p.add_argument("--seed", type=int, default=1)
    p.add_argument("--resamples", type=int, default=2000)
    a = p.parse_args(argv)
    if a.baseline not in ARMS:
        sys.exit(f"--baseline must be one of {', '.join(ARMS)}")
    rng = random.Random(a.seed)
    status = 0

    rows, tasks, failed, unfinished = read_dir(a.e2e_dir, "cpu_seconds")
    print(f"run: {a.e2e_dir}\ntasks finished: {tasks}, failed: {len(failed)}, not finished: {len(unfinished)}")
    for t in failed:
        print(f"   FAILED: {t}")
    status |= bool(failed)
    procs, incomplete = processes(rows)

    print(f"\n# End to end: {len(procs)} complete processes ({incomplete} incomplete left out); times are CPU seconds")
    fp = collections.defaultdict(list)
    for v in procs.values():
        for r in v.values():
            fp[r["file"]].append(r["fingerprint"])
    disagree = [f for f, xs in fp.items() if any(not fingerprints_agree(xs[0], x) for x in xs)]
    print(f"fingerprints: {len(fp)} knots, {len(disagree)} with runs that disagree")
    for f in disagree:
        print(f"   DISAGREE: {f}")
    status |= bool(disagree)
    stalled_procs = [k for k, v in procs.items() if any(stalled(r) for r in v.values())]
    for f, rl in sorted(stalled_procs):
        print(f"   stalled (wall > CPU): {f} relabeling {rl}")

    by_corpus = collections.defaultdict(dict)
    for k, v in procs.items():
        by_corpus[corpus_of(k[0])][k] = v
    median_in = {c: statistics.median(int(v[PASS]["in_crossings"]) for v in ps.values()) for c, ps in by_corpus.items()}
    for c in sorted(by_corpus, key=lambda c: median_in[c]):
        table(f"{c} (median {int(median_in[c])} crossings)", by_corpus[c], a.baseline, 0, rng, False)
    big = {k: v for c, ps in by_corpus.items() if median_in[c] >= BIG for k, v in ps.items()}
    small = {k: v for c, ps in by_corpus.items() if median_in[c] < BIG for k, v in ps.items()}
    table(f"big corpora (median input >= {BIG} crossings)", big, a.baseline, a.resamples, rng, True)
    table("small corpora", small, a.baseline, a.resamples, rng, True)
    table("all corpora", procs, a.baseline, a.resamples, rng, True)
    position_fit("big corpora", big, a.baseline)
    position_fit("all corpora", procs, a.baseline)

    if a.stagec:
        mismatches = stagec_compare(procs, a.stagec)
        status |= mismatches > 0

    if a.embed:
        erows, etasks, efailed, eunfinished = read_dir(a.embed, "hash")
        print(f"\nembed run: {a.embed}\ntasks finished: {etasks}, failed: {len(efailed)}, "
              f"not finished: {len(eunfinished)}")
        status |= bool(efailed)
        status |= embed_report(erows, a.resamples, rng) > 0
    return 1 if status else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
