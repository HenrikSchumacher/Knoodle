#!/usr/bin/env python3
"""study_plan.py -- write the task files for a run of the Simplify options study.

    python3 test/cluster/study_plan.py --out PLAN_DIR [--scale pilot|smoke] [--fingerprint]

writes, into PLAN_DIR:

    configs/stageA.txt      Stage A: local_opt_level x compression, Reapr off
    configs/depth_eK.txt    one Reapr budget each, K = 1, 2, 4, 8 embeddings
    configs/stageB.txt      Stage B1: Reapr options one at a time around today's
    1_generate.tasks        one task per (family, size): generate, then project
    2_stageA.tasks          one task per (family, size, configuration file)
    3_stageB.tasks          one task per (family, size, stuck depth)
    SUBMIT                  the three study.sh commands that run them in order

Run it where the tasks will run (the paths to the configuration files are
written into the task lines). The corpus goes to $STUDY_OUT/corpus/<family>/<size>/:
xyz/ (3D records), pd/ (PD codes) and stuck/<configuration>/ (stuck corpora).
Each task's TSV output goes where study.sh puts it, $STUDY_OUT/<run name>/.

--scale smoke shrinks every size, for a run on a laptop with `study.sh local`.
--fingerprint adds the Alexander check to Stage A; it needs the UMFPACK build
(UMFPACK=1 in cluster.conf).

See docs/simplify-defaults-study.md, section 5, for the design behind it.
"""

import argparse
import os
import sys

# Sizes: (size label, generator parameter, samples). The pilot takes two sizes
# per family, about 10k and about 1M input crossings, measured on the laptop on
# 2026-12-09: box knots ~0.13-0.15 L^4 crossings, equilateral polygons
# ~(3/16) n ln n, PolyFold ~n/4.3 for n edges.
SCALES = {
    "pilot": {
        "box":         [("L16", 16, 10), ("L52", 52, 3)],
        "equilateral": [("n6200", 6200, 10), ("n410000", 410000, 3)],
        "polyfold":    [("n43000", 43000, 10), ("n4300000", 4300000, 3)],
    },
    "smoke": {
        "box":         [("L8", 8, 2), ("L12", 12, 2)],
        "equilateral": [("n300", 300, 2), ("n1000", 1000, 2)],
        "polyfold":    [("n2000", 2000, 2), ("n8000", 8000, 2)],
    },
}

FAMILIES = ["box", "equilateral", "polyfold"]

# Box knots: burn-in and spacing in moves, as multiples of n = L^3. Nothing in
# disco-backbiting measures the chain's mixing time yet; these are generous
# guesses (a new cycle appears about every 0.16 n moves), and cheap: at L = 52
# the whole run takes under a minute.
BOX_BURNIN_PER_N = 1000
BOX_GAP_PER_N = 100

# PolyFold (JHC, 2026-12-09): diameter 1, uniform pivots (the default),
# burn-in 10n, spacing n. Seeded through its pcg64 state and increment; the
# increment must be odd and is the same for every run.
POLYFOLD_INCREMENT = "1442695040888963407"

DEPTHS = [1, 2, 4, 8]       # Reapr budgets (embeddings) for the stuck corpora
STAGE_B_EMBEDDINGS = 4      # embeddings per (diagram, configuration, relabeling)
STAGE_B_ROTATIONS = 25      # rotations per embedding, as Simplify's default
STAGE_B_MAX_FILES = 30      # stuck diagrams per Stage B task, at most


def stage_a_configs():
    """local_opt_level 0..4 x compression {off, threshold 0, 1k, 10k, 100k}.

    Compression is applied only by the local optimizer (ArcSimplifier), which
    does not run at level 0, so level 0 is one configuration, not five: 21 in
    all. lol0_t0 is the library default.
    """
    lines = ["# Stage A: Reapr off. lol0_t0 is the library default."]
    lines.append("lol0_t0")
    compressions = [("off", "compressQ=0"), ("t0", ""), ("t1k", "compression_threshold=1000"),
                    ("t10k", "compression_threshold=10000"),
                    ("t100k", "compression_threshold=100000")]
    for level in range(1, 5):
        for name, setting in compressions:
            lines.append(f"lol{level}_{name} local_opt_level={level} {setting}".rstrip())
    return lines


def depth_config(k):
    return [f"# Reapr budget of {k} embedding(s) per Rattle call, 25 rotations each.",
            f"reapr_e{k} embedding_trials={k} rotation_trials=25"]


def stage_b_configs():
    """Stage B1: today's Reapr settings, then one factor changed at a time, plus Klutter's.

    No energy=Height: dropped after the pilot (JHC, 2026-12-13). It was never distinguishably
    better than today's settings and took 68% of the box L = 52 Stage B compute; see
    docs/simplify-defaults-study.md.
    """
    return [
        "# Stage B1: one factor at a time around today's Reapr settings.",
        "today",
        "scale0.5 scaling=0.5",
        "scale2 scaling=2",
        "scale3 scaling=3",
        "zgrid1 z_grid_size=1",
        "zgrid2 z_grid_size=2",
        "zgrid4 z_grid_size=4",
        "nopermute permute_randomQ=0",
        "bends0 randomize_bends=0",
        "bends1 randomize_bends=1",
        "bends4 randomize_bends=4",
        "novirtual randomize_virtual_edgesQ=0",
        "tv_mcf energy=TV_MCF",
        "dirichlet energy=Dirichlet",
        "bending energy=Bending",
        "topo_numbering compaction_method=TopologicalNumbering",
        "topo_ordering compaction_method=TopologicalOrdering",
        "klutter scaling=3 compaction_method=TopologicalNumbering",
    ]


def corpus(family, label):
    # ${STUDY_OUT:?} makes the task fail if STUDY_OUT is unset, rather than
    # (in the generate task's rm -rf) pointing somewhere else.
    return f"${{STUDY_OUT:?}}/corpus/{family}/{label}"


def generate_task(family, label, param, count, seed):
    c = corpus(family, label)
    head = f"rm -rf {c} && mkdir -p {c}/xyz && cd {c}/xyz && "
    project = (f"$STUDY_BIN/simplify_study project --out-dir {c}/pd --seed {seed} "
               f"--family {family}")
    if family == "box":
        n = param ** 3
        gen = (f"$STUDY_BIN/loops_splay_ours -L {param} -burnin {BOX_BURNIN_PER_N * n} "
               f"-count {count} -gap {BOX_GAP_PER_N * n} -seed {seed} > box_{label}.xyz")
        return head + gen + " && " + project + f" box_{label}.xyz"
    if family == "equilateral":
        gen = (f"$STUDY_BIN/simplify_study gen-equilateral --edges {param} --count {count} "
               f"--seed {seed} > eq_{label}.xyz")
        return head + gen + " && " + project + f" eq_{label}.xyz"
    if family == "polyfold":
        n = param
        # -N K writes K samples after the polygon at the end of burn-in, so
        # count - 1 samples give `count` files.
        gen = (f"$STUDY_BIN/polyfold -n {n} -d 1 -b {10 * n} -s {n} -N {count - 1} -P 1 "
               f"--pcg-state {seed} --pcg-increment {POLYFOLD_INCREMENT} -o pf > polyfold.log 2>&1")
        return head + gen + " && " + project + " pf/Polygon_*.tsv"
    raise ValueError(family)


def files_or_stop(glob, missing_status, limit=None):
    """Bash that collects `glob` into the array f, or stops with a message."""
    s = (f"shopt -s nullglob; f=({glob}); "
         f"[ ${{#f[@]}} -gt 0 ] || {{ echo \"no files match {glob}\" >&2; exit {missing_status}; }}; ")
    if limit is not None:
        s += f"f=(\"${{f[@]:0:{limit}}}\"); "
    return s


def main(argv):
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--out", required=True, help="the plan directory to write")
    p.add_argument("--scale", choices=sorted(SCALES), default="pilot")
    p.add_argument("--fingerprint", action="store_true",
                   help="Alexander check in Stage A (needs the UMFPACK build)")
    a = p.parse_args(argv)

    out = os.path.abspath(a.out)
    os.makedirs(os.path.join(out, "configs"), exist_ok=True)

    def write(name, lines):
        with open(os.path.join(out, name), "w") as f:
            f.write("\n".join(lines) + "\n")

    write("configs/stageA.txt", stage_a_configs())
    for k in DEPTHS:
        write(f"configs/depth_e{k}.txt", depth_config(k))
    write("configs/stageB.txt", stage_b_configs())

    fp = " --fingerprint" if a.fingerprint else ""
    gen, stage_a, stage_b = [], [], []
    for fi, family in enumerate(FAMILIES):
        for si, (label, param, count) in enumerate(SCALES[a.scale][family]):
            seed = 1000 * (fi + 1) + si + 1
            c = corpus(family, label)
            gen.append(f"# {family} {label}: {count} samples")
            gen.append(generate_task(family, label, param, count, seed))

            # Stage A, and the stuck corpora: depth 0 from the library default,
            # then one task per Reapr budget.
            pds = files_or_stop(f"{c}/pd/*.pd", 1)
            stage_a.append(f"# {family} {label}")
            stage_a.append(pds + f"$STUDY_BIN/simplify_study time --configs {out}/configs/stageA.txt "
                           f"--seed {seed} --family {family} --write-stuck {c}/stuck "
                           f"--stuck-config lol0_t0{fp} \"${{f[@]}}\"")
            for k in DEPTHS:
                stage_a.append(pds + f"$STUDY_BIN/simplify_study time --configs {out}/configs/depth_e{k}.txt "
                               f"--seed {seed} --family {family} --write-stuck {c}/stuck "
                               f"--stuck-config reapr_e{k}{fp} \"${{f[@]}}\"")

            # Stage B on each stuck corpus. No stuck diagrams is a result, not
            # an error (PolyFold outputs usually simplify to minimal), so exit 0.
            stage_b.append(f"# {family} {label}")
            for depth in ["lol0_t0"] + [f"reapr_e{k}" for k in DEPTHS]:
                stage_b.append(files_or_stop(f"{c}/stuck/{depth}/*.pd", 0, STAGE_B_MAX_FILES)
                               + f"$STUDY_BIN/simplify_study reapr --configs {out}/configs/stageB.txt "
                               f"--seed {seed} --embeddings {STAGE_B_EMBEDDINGS} "
                               f"--rotations {STAGE_B_ROTATIONS} --family {family} \"${{f[@]}}\"")

    write("1_generate.tasks", [f"# Generated by study_plan.py --scale {a.scale}."] + gen)
    write("2_stageA.tasks", [f"# Generated by study_plan.py --scale {a.scale}."] + stage_a)
    write("3_stageB.tasks", [f"# Generated by study_plan.py --scale {a.scale}."] + stage_b)

    name = a.scale
    write("SUBMIT", [
        "# Run from the Knoodle checkout, after `test/cluster/study.sh build`.",
        "# Each phase starts when the one before it has ended.",
        f"test/cluster/study.sh submit {out}/1_generate.tasks {name}_generate",
        f"test/cluster/study.sh submit {out}/2_stageA.tasks {name}_stageA {name}_generate",
        f"test/cluster/study.sh submit {out}/3_stageB.tasks {name}_stageB {name}_stageA",
        "# On a laptop, `local` instead of `submit`, without the last argument.",
    ])

    def count(name):
        with open(os.path.join(out, name)) as f:
            return sum(1 for line in f if line.strip() and not line.lstrip().startswith("#"))

    print(f"wrote {out}: {count('1_generate.tasks')} generate, {count('2_stageA.tasks')} Stage A "
          f"and {count('3_stageB.tasks')} Stage B tasks")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
