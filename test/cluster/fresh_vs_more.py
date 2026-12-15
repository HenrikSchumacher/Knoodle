#!/usr/bin/env python3
"""fresh_vs_more.py -- does a fresh Reapr embedding beat more rotations of a failed one?

    python3 test/cluster/fresh_vs_more.py RUN_DIR[,RUN_DIR...] CONFIG K

Each RUN_DIR is a study.sh run of `simplify_study reapr` tasks (e.g. $STUDY_OUT/zgrid_b0 and
$STUDY_OUT/zgrid_b0_pilot); it reads every task_<n>.tsv there and keeps the rows of CONFIG
(e.g. zgrid_1_b0). Rows are one per (file, relabeling, embedding, config), with up to 25
rotations each and first_progress 0 when none made progress.

For each pair of consecutive embeddings (e, e+1) of the same stuck diagram and relabeling
where embedding e failed its first K rotations, it compares two ways of spending K more:

    A = the chance that e makes progress in rotations K+1..2K   (keep rotating it)
    B = the chance that e+1 makes progress in rotations 1..K    (take a fresh embedding)

by depth (0 against 1-8) and size band. In every Stage B run each embedding was built from a
randomly relabeled diagram, so B / A measures what randomization buys within 2K rotations
(docs/simplify-defaults-study.md, "Stage C: solver × randomization"). 2K must be at most 25.
"""
import collections
import csv
import glob
import os
import re
import sys


def band(n):
    return "<100" if n < 100 else ("100-3k" if n < 3000 else ">3k")


def depth(path):
    m = re.search(r"/stuck/[^/]*_t(\d+)/", path)
    return int(m.group(1)) if m else -1


def main():
    if len(sys.argv) != 4:
        sys.exit(__doc__)
    run_dirs, config, k = sys.argv[1].split(","), sys.argv[2], int(sys.argv[3])
    if not 0 < 2 * k <= 25:
        sys.exit("K must be between 1 and 12")

    runs = collections.defaultdict(dict)   # (file, relabeling) -> {embedding: (first_progress, tried)}
    crossings = {}
    for d in run_dirs:
        for path in glob.glob(os.path.join(d, "task_*.tsv")):
            with open(path) as f:
                for r in csv.DictReader(f, delimiter="\t"):
                    if r["config"] != config:
                        continue
                    runs[(r["file"], r["relabeling"])][int(r["embedding"])] = (
                        int(r["first_progress"]), int(r["rotations_tried"]))
                    crossings[r["file"]] = int(r["in_crossings"])
    if not runs:
        sys.exit(f"no rows for configuration {config}")

    stats = collections.defaultdict(lambda: [0, 0, 0])   # (depth group, band) -> [cases, A, B]
    for (file, _), emb in runs.items():
        group = "depth 0" if depth(file) == 0 else "depths 1-8"
        for e in sorted(emb):
            if e + 1 not in emb:
                continue
            fp, tried = emb[e]
            if fp != 0 and fp <= k:
                continue                      # e made progress early: not a case
            s = stats[(group, band(crossings[file]))]
            s[0] += 1
            s[1] += (fp != 0 and k < fp <= 2 * k)
            fp_next = emb[e + 1][0]
            s[2] += (fp_next != 0 and fp_next <= k)

    print(f"configuration {config}: embedding e failed rotations 1..{k}")
    print(f"{'':12}{'band':>8}{'cases':>9}{'A: same, next K':>18}{'B: fresh, first K':>20}{'B / A':>7}")
    for key in sorted(stats):
        cases, a, b = stats[key]
        ratio = f"{b / a:.1f}" if a else "-"
        print(f"{key[0]:12}{key[1]:>8}{cases:>9}{a / cases:>18.3f}{b / cases:>20.3f}{ratio:>7}")


if __name__ == "__main__":
    main()
