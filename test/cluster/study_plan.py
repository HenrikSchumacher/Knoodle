#!/usr/bin/env python3
"""study_plan.py -- write the task files for a run of the Simplify options study.

    python3 test/cluster/study_plan.py --out PLAN_DIR [--scale pilot|smoke] [--fingerprint]
    python3 test/cluster/study_plan.py --out PLAN_DIR --scale views|views-smoke
    python3 test/cluster/study_plan.py --out PLAN_DIR --scale zgrid|zgrid-smoke
    python3 test/cluster/study_plan.py --out PLAN_DIR --scale stagec|stagec-smoke

The first form writes, into PLAN_DIR:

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

--scale views writes the view-direction run instead (see VIEWS_SCALES below):
a new corpus under $STUDY_OUT/corpus_views/, its stuck corpora at depths 0, 1,
2, 4 and 8, and the paired trials of view-direction distributions on it and on
the pilot's stuck corpora. Files: configs/depth0.txt, configs/depth_eK.txt,
configs/views.txt, 1_generate.tasks, 2_stuck.tasks, 3_paired.tasks,
3_paired_pilot.tasks and SUBMIT. It always fingerprints, so it needs the
UMFPACK build. --scale views-smoke is the same at laptop sizes.

--scale zgrid writes the fixed-spacing run: paired trials, on the views run's
stuck corpora (corpus_views/, which must exist) and the pilot's, of uniform view
directions with adjacent levels G grid cells apart (directions=zgrid:G, the same
diagrams as Reapr's z_grid_size = 20 G), against the views run's best size rule
(uniform, S = 3 n^-0.7), which is the report's baseline. Today's sampler is not
run (JHC, 2026-12-14): the views run already measured it against the size rule.
Two groups of shared embeddings: OrthoDraw's randomize_bends 2 (today's default)
and 0. Files: configs/zgrid_b2.txt, configs/zgrid_b0.txt,
configs/zgrid_all.txt (both groups, for the report), 3_zgrid_b2.tasks,
3_zgrid_b2_pilot.tasks, 3_zgrid_b0.tasks, 3_zgrid_b0_pilot.tasks and SUBMIT.
--scale zgrid-smoke is the same on the views-smoke corpora.

--scale stagec writes Stage C, a 2x2 of the MCF solver (MCFSimplex, RelaxIV)
and Reapr's randomization (permute_randomQ and randomize_virtual_edgesQ both
on, both off), every arm at Simplify's own RandomRotation (Haar since PR #72),
randomize_bends 0 and z_grid_size 20. Two layers. Retries: unpaired Reapr
trials (each arm builds its own embeddings) on the views run's stuck corpora
and the pilot's, with the views run's seeds, so the relabelings are the
fixed-spacing run's. End to end: Simplify on whole knots of fresh samples
(new seeds, under $STUDY_OUT/corpus_stagec/), every arm on the same node.
Files: configs/stagec.txt, 3_stagec_retries.tasks,
3_stagec_retries_pilot.tasks, 1_stagec_generate.tasks, 2_stagec_e2e.tasks and
SUBMIT. --scale stagec-smoke is the same at laptop sizes.

--scale staged writes Stage D: Stage C's end-to-end layer again, on its samples
(corpus_stagec/, which must exist), seeds and relabelings, with 8 arms (the two
solvers x permute_randomQ x randomize_virtual_edgesQ). One process per knot and
relabeling times the pass phase (Reapr off) and then runs the arms in one row
of a Williams Latin square, so each arm runs equally often in each position.
A second layer times single embeddings (embed-check, Rattle's path) on the
views run's box stuck corpora. Files: configs/staged.txt, 1_staged_e2e.tasks,
2_staged_embed.tasks and SUBMIT. --scale staged-smoke is the same at laptop
sizes, on stagec-smoke's samples and the views-smoke corpora.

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


def corpus(family, label, root="corpus"):
    # ${STUDY_OUT:?} makes the task fail if STUDY_OUT is unset, rather than
    # (in the generate task's rm -rf) pointing somewhere else.
    return f"${{STUDY_OUT:?}}/{root}/{family}/{label}"


def generate_task(family, label, param, count, seed, root="corpus"):
    c = corpus(family, label, root)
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


# The view-direction run (docs/simplify-defaults-study.md, "Today's sampler with
# a per-diagram scaling"). On the laptop, uniform view directions with a
# per-diagram scaling beat today's sampler, but each band above 300 crossings
# rested on three source knots, and box knots had nothing between 170 and 13k
# stuck crossings. This run generates more source knots, two box sizes in that
# gap among them, makes their stuck corpora, and runs the paired trials on
# them and on the pilot's stuck corpora. Its corpus has its own root, so the
# pilot's is untouched (a generate task starts with rm -rf).
#
# Sizes: (label, generator parameter, samples, per_sample). per_sample gives
# each sample its own tasks in phases 2 and 3, for the sizes where one sample
# takes most of an hour: a box L = 52 sample takes 10-30 minutes per Reapr
# depth to simplify (pilot, 2026-12-10), and its stuck diagram (13k-39k
# crossings) about an hour of paired trials. At L = 36 (stuck diagrams of
# 3k-7k crossings) depth 8 took 30-100 s and the trials about 1 s per
# embedding on the laptop; L = 24 leaves 500-950 crossings.
VIEWS_ROOT = "corpus_views"
VIEWS_SCALES = {
    "views": {
        "box":         [("L16", 16, 30, False), ("L24", 24, 20, False),
                        ("L36", 36, 12, False), ("L52", 52, 12, True)],
        "equilateral": [("n6200", 6200, 30, False), ("n410000", 410000, 12, False)],
    },
    "views-smoke": {
        "box":         [("L8", 8, 2, False), ("L12", 12, 2, True)],
        "equilateral": [("n300", 300, 2, False), ("n1000", 1000, 2, False)],
    },
}
# The pilot's stuck corpora (under corpus/) that also get the paired trials:
# (family, size, samples, per_sample). Their source knots add to the new ones.
VIEWS_PILOT = {
    "views": [("box", "L16", 10, False), ("box", "L52", 3, True),
              ("equilateral", "n6200", 10, False), ("equilateral", "n410000", 3, False)],
    "views-smoke": [],
}
VIEWS_RELABELINGS = 4
VIEWS_EMBEDDINGS = 12
VIEWS_ROTATIONS = 25
VIEWS_DEPTHS = ["lol0_t0"] + [f"reapr_e{k}" for k in DEPTHS]
STEM = {"box": "box", "equilateral": "eq"}   # generate_task's file names


def views_configs():
    """The distributions compared, all with --shared-embeddings (only directions= differs)."""
    return [
        "# Paired view-direction trials: every configuration sees the same embeddings",
        "# and random draws (simplify_study reapr --shared-embeddings).",
        "# today is Simplify's own sampler: Reapr::RandomRotation, scaling 1.",
        "today",
        "# Uniform view directions with a per-diagram scaling S = min(1, C n^-A).",
        "size_1_0.5 directions=size:1:0.5",
        "size_3_0.7 directions=size:3:0.7",
        "size_10_0.85 directions=size:10:0.85",
        "# Uniform view directions with a fixed scaling.",
        "acg_0.01 directions=acg:0.01",
        "# Today's sampler with the per-diagram scaling: the one-part change.",
        "reaprsize_1_0.5 directions=reaprsize:1:0.5",
    ]


def views_plan(out, scale, write):
    write("configs/depth0.txt", ["# Depth 0: the library defaults, Reapr off.", "lol0_t0"])
    for k in DEPTHS:
        write(f"configs/depth_e{k}.txt", depth_config(k))
    write("configs/views.txt", views_configs())

    def paired(c, depth, glob, seed, family):
        return (files_or_stop(f"{c}/stuck/{depth}/{glob}", 0)
                + f"$STUDY_BIN/simplify_study reapr --configs {out}/configs/views.txt "
                f"--seed {seed} --relabelings {VIEWS_RELABELINGS} --embeddings {VIEWS_EMBEDDINGS} "
                f"--rotations {VIEWS_ROTATIONS} --family {family} --fingerprint --shared-embeddings "
                f"\"${{f[@]}}\"")

    def paired_tasks(c, family, label, count, per_sample, seed):
        # One task per depth, or per (sample, depth). Each sample's stuck
        # summands are <stem>_<sample>_s<k>.pd; no stuck diagrams is a result,
        # so a task that finds none exits 0.
        lines = []
        for depth in VIEWS_DEPTHS:
            if per_sample:
                for i in range(1, count + 1):
                    lines.append(paired(c, depth, f"{STEM[family]}_{label}_{i}_s*.pd", seed, family))
            else:
                lines.append(paired(c, depth, "*.pd", seed, family))
        return lines

    gen, stuck, pairs, pilot = [], [], [], []
    for fi, family in enumerate(VIEWS_SCALES[scale]):
        for si, (label, param, count, per_sample) in enumerate(VIEWS_SCALES[scale][family]):
            # New seeds: 10000s, where the pilot's are 1000s.
            seed = 10000 * (fi + 1) + si + 1
            c = corpus(family, label, VIEWS_ROOT)
            gen.append(f"# {family} {label}: {count} samples")
            gen.append(generate_task(family, label, param, count, seed, VIEWS_ROOT))

            # The stuck corpora: one Simplify run per sample and depth, timing
            # not wanted (--warmups 0, --relabelings 1). Depth 0 is the pass
            # phase alone and takes seconds even at L = 52.
            def stuck_task(cfg, name, glob):
                return (files_or_stop(f"{c}/pd/{glob}", 1)
                        + f"$STUDY_BIN/simplify_study time --configs {out}/configs/{cfg} "
                        f"--seed {seed} --relabelings 1 --warmups 0 --family {family} "
                        f"--write-stuck {c}/stuck --stuck-config {name} --fingerprint \"${{f[@]}}\"")
            stuck.append(f"# {family} {label}")
            stuck.append(stuck_task("depth0.txt", "lol0_t0", "*.pd"))
            for k in DEPTHS:
                if per_sample:
                    for i in range(1, count + 1):
                        stuck.append(stuck_task(f"depth_e{k}.txt", f"reapr_e{k}",
                                                f"{STEM[family]}_{label}_{i}.pd"))
                else:
                    stuck.append(stuck_task(f"depth_e{k}.txt", f"reapr_e{k}", "*.pd"))

            pairs.append(f"# {family} {label}")
            pairs += paired_tasks(c, family, label, count, per_sample, seed)

    for pi, (family, label, count, per_sample) in enumerate(VIEWS_PILOT[scale]):
        seed = 20001 + pi
        pilot.append(f"# pilot corpus: {family} {label}")
        pilot += paired_tasks(corpus(family, label), family, label, count, per_sample, seed)

    head = [f"# Generated by study_plan.py --scale {scale}."]
    write("1_generate.tasks", head + gen)
    write("2_stuck.tasks", head + stuck)
    write("3_paired.tasks", head + pairs)
    write("3_paired_pilot.tasks", head + (pilot or ["# (none at this scale)"]))
    write("SUBMIT", [
        "# Run from the Knoodle checkout, after `test/cluster/study.sh build` (UMFPACK=1).",
        "# Phases 1-3 run in order; the pilot corpora's trials need nothing new and start at once.",
        f"test/cluster/study.sh submit {out}/1_generate.tasks {scale}_generate",
        f"test/cluster/study.sh submit {out}/2_stuck.tasks {scale}_stuck {scale}_generate",
        f"test/cluster/study.sh submit {out}/3_paired.tasks {scale}_paired {scale}_stuck",
    ] + ([f"test/cluster/study.sh submit {out}/3_paired_pilot.tasks {scale}_paired_pilot"] if pilot else []) + [
        f"# Then: python3 test/cluster/views_report.py {out}/configs/views.txt "
        f"$STUDY_OUT/{scale}_paired" + (f" $STUDY_OUT/{scale}_paired_pilot" if pilot else ""),
        "# On a laptop, `local` instead of `submit`, without the last argument.",
    ])
    return ["1_generate.tasks", "2_stuck.tasks", "3_paired.tasks", "3_paired_pilot.tasks"]


# The fixed-spacing run (docs/simplify-defaults-study.md, "Fixed z spacing").
# Henrik prefers a fixed grid spacing with uniform rotations to a power law in n.
# On the laptop, the views run's best rule S = 3 n^-0.7 holds adjacent levels
# 1.7-2.6 grid cells apart at every size with randomize_bends 2, and bends 0
# shrinks the layout 3-7x. So: uniform view directions at spacings G around 2,
# in both bend settings, against the size rule. No arm with today's sampler (JHC,
# 2026-12-14): the views run measured it against the size rule already.
ZGRID_SPACINGS = ["0.5", "1", "1.5", "2", "3", "4", "6", "8"]   # 6 and 8: the smoke rose up to 4
ZGRID_BENDS = [2, 0]
ZGRID_CORPORA = {"zgrid": "views", "zgrid-smoke": "views-smoke"}


def zgrid_configs(bends):
    """One group of shared embeddings: every line has the same Reapr settings."""
    suffix = "" if bends == 2 else f"_b{bends}"
    extra = "" if bends == 2 else f" randomize_bends={bends}"
    lines = [f"# Paired fixed-spacing trials, randomize_bends {bends}"
             + (" (today's default)." if bends == 2 else "."),
             "# Every configuration sees the same embeddings and random draws",
             "# (simplify_study reapr --shared-embeddings).",
             "# The views run's best size rule: uniform, S = min(1, 3 n^-0.7)."
             + (" The report's baseline." if bends == 2 else ""),
             f"size_3_0.7{suffix}{extra} directions=size:3:0.7",
             "# Uniform view directions, adjacent levels G grid cells apart (z_grid_size 20 G)."]
    for g in ZGRID_SPACINGS:
        lines.append(f"zgrid_{g}{suffix}{extra} directions=zgrid:{g}")
    return lines


def zgrid_plan(out, scale, write):
    views = ZGRID_CORPORA[scale]
    for b in ZGRID_BENDS:
        write(f"configs/zgrid_b{b}.txt", zgrid_configs(b))
    write("configs/zgrid_all.txt", ["# Both groups, for views_report.py only (not a harness input)."]
          + [line for b in ZGRID_BENDS for line in zgrid_configs(b)])

    def paired(c, depth, glob, seed, family, b):
        return (files_or_stop(f"{c}/stuck/{depth}/{glob}", 0)
                + f"$STUDY_BIN/simplify_study reapr --configs {out}/configs/zgrid_b{b}.txt "
                f"--seed {seed} --relabelings {VIEWS_RELABELINGS} --embeddings {VIEWS_EMBEDDINGS} "
                f"--rotations {VIEWS_ROTATIONS} --family {family} --fingerprint --shared-embeddings "
                f"\"${{f[@]}}\"")

    def paired_tasks(c, family, label, count, per_sample, seed, b):
        lines = []
        for depth in VIEWS_DEPTHS:
            if per_sample:
                for i in range(1, count + 1):
                    lines.append(paired(c, depth, f"{STEM[family]}_{label}_{i}_s*.pd", seed, family, b))
            else:
                lines.append(paired(c, depth, "*.pd", seed, family, b))
        return lines

    names, submit, runs = [], [], []
    head = [f"# Generated by study_plan.py --scale {scale}."]
    for b in ZGRID_BENDS:
        pairs, pilot = [], []
        # The views run's seeds, so both bend groups draw the same view directions.
        for fi, family in enumerate(VIEWS_SCALES[views]):
            for si, (label, param, count, per_sample) in enumerate(VIEWS_SCALES[views][family]):
                seed = 10000 * (fi + 1) + si + 1
                pairs.append(f"# {family} {label}")
                pairs += paired_tasks(corpus(family, label, VIEWS_ROOT), family, label, count, per_sample, seed, b)
        for pi, (family, label, count, per_sample) in enumerate(VIEWS_PILOT[views]):
            pilot.append(f"# pilot corpus: {family} {label}")
            pilot += paired_tasks(corpus(family, label), family, label, count, per_sample, 20001 + pi, b)
        write(f"3_zgrid_b{b}.tasks", head + pairs)
        names.append(f"3_zgrid_b{b}.tasks")
        submit.append(f"test/cluster/study.sh submit {out}/3_zgrid_b{b}.tasks {scale}_b{b}")
        runs.append(f"$STUDY_OUT/{scale}_b{b}")
        if pilot:
            write(f"3_zgrid_b{b}_pilot.tasks", head + pilot)
            names.append(f"3_zgrid_b{b}_pilot.tasks")
            submit.append(f"test/cluster/study.sh submit {out}/3_zgrid_b{b}_pilot.tasks {scale}_b{b}_pilot")
            runs.append(f"$STUDY_OUT/{scale}_b{b}_pilot")
    write("SUBMIT", [
        "# Run from the Knoodle checkout, after `test/cluster/study.sh build` (UMFPACK=1).",
        f"# Needs the {views} run's stuck corpora under $STUDY_OUT/{VIEWS_ROOT}/ (and the pilot's under corpus/).",
        "# Every task is independent: nothing waits on anything.",
    ] + submit + [
        f"# Then: python3 test/cluster/views_report.py --baseline size_3_0.7 {out}/configs/zgrid_all.txt "
        + " ".join(runs),
        "# On a laptop, `local` instead of `submit`.",
    ])
    return names


# Stage C (docs/simplify-defaults-study.md, "Stage C: solver × randomization";
# JHC, 2026-12-14): every arm passes every setting that differs between arms or
# that PR #72 changed in Simplify_Args_T, so library defaults cannot move it.
STAGEC_SOLVERS = {
    "simplex": "bend_method=Bends_MCF_Simplex compaction_method=Length_MCF_Simplex energy=TV_MCF_Simplex",
    "relaxiv": "bend_method=Bends_MCF_RelaxIV compaction_method=Length_MCF_RelaxIV energy=TV_MCF_RelaxIV",
}
STAGEC_RANDOM = {"rand": "permute_randomQ=1 randomize_virtual_edgesQ=1",
                 "fixed": "permute_randomQ=0 randomize_virtual_edgesQ=0"}
STAGEC_COMMON = ("local_opt_level=0 randomize_bends=0 z_grid_size=20 scaling=1 layout=Orthogonal "
                 "embedding_trials=25 rotation_trials=25 directions=reapr")
STAGEC_EMBEDDINGS = 8       # per relabeling: up to 200 rotations of one embedding when fixed
STAGEC_ROOT = "corpus_stagec"
# Fresh samples for the end-to-end layer: (label, parameter, samples, per_sample).
# per_sample gives each sample its own task (all four arms on one node).
STAGEC_E2E = {
    "stagec": {
        "box":         [("L16", 16, 30, False), ("L24", 24, 20, False),
                        ("L36", 36, 12, True), ("L52", 52, 12, True)],
        "equilateral": [("n6200", 6200, 30, False), ("n410000", 410000, 12, True)],
        "polyfold":    [("n43000", 43000, 10, False)],
    },
    "stagec-smoke": {
        "box":         [("L8", 8, 2, False), ("L12", 12, 2, True)],
        "equilateral": [("n300", 300, 2, False), ("n1000", 1000, 2, False)],
        "polyfold":    [("n2000", 2000, 2, False)],
    },
}
STAGEC_RETRY_CORPORA = {"stagec": "views", "stagec-smoke": "views-smoke"}


def stagec_configs():
    lines = ["# Stage C: solver x randomization, all at Simplify's own RandomRotation (Haar),",
             "# randomize_bends 0 and z_grid_size 20 (docs/simplify-defaults-study.md).",
             "# rand = permute_randomQ and randomize_virtual_edgesQ on; fixed = both off."]
    for r in STAGEC_RANDOM:
        for sv in STAGEC_SOLVERS:
            lines.append(f"{r}_{sv} {STAGEC_COMMON} {STAGEC_RANDOM[r]} {STAGEC_SOLVERS[sv]}")
    return lines


def stagec_plan(out, scale, write):
    write("configs/stagec.txt", stagec_configs())
    cfg = f"{out}/configs/stagec.txt"
    head = [f"# Generated by study_plan.py --scale {scale}."]

    # Layer 1: retries. One task per (corpus, depth), or per (sample, depth)
    # where one sample's trials could take hours (L52, n410000).
    def retries(c, depth, glob, seed, family):
        return (files_or_stop(f"{c}/stuck/{depth}/{glob}", 0)
                + f"$STUDY_BIN/simplify_study reapr --configs {cfg} --seed {seed} "
                f"--relabelings {VIEWS_RELABELINGS} --embeddings {STAGEC_EMBEDDINGS} "
                f"--rotations {VIEWS_ROTATIONS} --family {family} --fingerprint \"${{f[@]}}\"")

    def retry_tasks(c, family, label, count, per_sample, seed):
        lines = []
        for depth in VIEWS_DEPTHS:
            if per_sample or label == "n410000":
                for i in range(1, count + 1):
                    lines.append(retries(c, depth, f"{STEM[family]}_{label}_{i}_s*.pd", seed, family))
            else:
                lines.append(retries(c, depth, "*.pd", seed, family))
        return lines

    views = STAGEC_RETRY_CORPORA[scale]
    pairs, pilot = [], []
    for fi, family in enumerate(VIEWS_SCALES[views]):
        for si, (label, param, count, per_sample) in enumerate(VIEWS_SCALES[views][family]):
            seed = 10000 * (fi + 1) + si + 1           # the views and zgrid runs' seeds
            pairs.append(f"# {family} {label}")
            pairs += retry_tasks(corpus(family, label, VIEWS_ROOT), family, label, count, per_sample, seed)
    for pi, (family, label, count, per_sample) in enumerate(VIEWS_PILOT[views]):
        pilot.append(f"# pilot corpus: {family} {label}")
        pilot += retry_tasks(corpus(family, label), family, label, count, per_sample, 20001 + pi)

    # Layer 2: end to end, on fresh samples (seeds 30000 and up; the pilot's
    # are 1000s and the views run's 10000s).
    gen, e2e = [], []
    for fi, family in enumerate(STAGEC_E2E[scale]):
        for si, (label, param, count, per_sample) in enumerate(STAGEC_E2E[scale][family]):
            seed = 30000 + 100 * fi + si + 1
            c = corpus(family, label, STAGEC_ROOT)
            gen.append(f"# {family} {label}: {count} samples")
            gen.append(generate_task(family, label, param, count, seed, STAGEC_ROOT))

            def e2e_task(glob, warmups):
                return (files_or_stop(f"{c}/pd/{glob}", 1)
                        + f"$STUDY_BIN/simplify_study time --configs {cfg} --seed {seed} "
                        f"--relabelings 3 --warmups {warmups} --family {family} --fingerprint \"${{f[@]}}\"")
            e2e.append(f"# {family} {label}")
            if per_sample:
                # Each sample runs for minutes, so first-touch costs do not matter.
                stem = "pf" if family == "polyfold" else f"{STEM[family]}_{label}"
                e2e += [e2e_task(f"{stem}_{i}.pd", 0) for i in range(1, count + 1)]
            else:
                e2e.append(e2e_task("*.pd", 1))

    write("1_stagec_generate.tasks", head + gen)
    write("2_stagec_e2e.tasks", head + e2e)
    write("3_stagec_retries.tasks", head + pairs)
    names = ["1_stagec_generate.tasks", "2_stagec_e2e.tasks", "3_stagec_retries.tasks"]
    if pilot:
        write("3_stagec_retries_pilot.tasks", head + pilot)
        names.append("3_stagec_retries_pilot.tasks")
    write("SUBMIT", [
        "# Run from the Knoodle checkout, after `test/cluster/study.sh build` (UMFPACK=1).",
        f"# The retries need the {views} run's stuck corpora under $STUDY_OUT/{VIEWS_ROOT}/ (and the pilot's",
        "# under corpus/) and start at once. The end-to-end tasks wait for the fresh samples; give them a",
        "# config with STUDY_TIME of 48:00:00 (an L52 sample runs Simplify 12 times).",
        f"test/cluster/study.sh submit {out}/3_stagec_retries.tasks {scale}_retries",
    ] + ([f"test/cluster/study.sh submit {out}/3_stagec_retries_pilot.tasks {scale}_retries_pilot"] if pilot else []) + [
        f"test/cluster/study.sh submit {out}/1_stagec_generate.tasks {scale}_generate",
        f"test/cluster/study.sh submit {out}/2_stagec_e2e.tasks {scale}_e2e {scale}_generate",
        "# On a laptop, `local` instead of `submit`, without the last argument.",
    ])
    return names


# Stage D (docs/simplify-defaults-study.md, "Stage D: randomization, timed
# fairly"; JHC, 2026-12-15): Stage C's end-to-end layer again on the same
# samples, seeds and relabelings, with the arms' order balanced, CPU time, the
# pass phase timed on its own, and the two randomization settings separated.
# Arms pPvV_SOLVER: P = permute_randomQ, V = randomize_virtual_edgesQ.
STAGED_RANDOM = {f"p{p}v{v}": f"permute_randomQ={p} randomize_virtual_edgesQ={v}"
                 for v in (0, 1) for p in (0, 1)}
STAGED_SOLVERS = ["simplex", "relaxiv"]
STAGED_SCALES = {"staged": "stagec", "staged-smoke": "stagec-smoke"}   # whose samples
# How the end-to-end processes (one per knot and relabeling) are grouped into
# tasks: one task per relabeling, per knot, or (the default) per corpus. An L52
# process runs Simplify ten times, about 2-4 hours.
STAGED_GROUPS = {
    "staged":       {"L52": "relabeling", "L36": "knot", "n410000": "knot"},
    "staged-smoke": {"L12": "relabeling", "n1000": "knot"},
}
# The per-embedding layer: box stuck corpora of the views run (and the pilot's L52).
STAGED_EMBED = {"staged": ["L24", "L36", "L52"], "staged-smoke": ["L8", "L12"]}
STAGED_EMBEDDINGS = 4


def staged_configs():
    lines = ["# Stage D: solver x the two randomization settings, all at Simplify's own",
             "# RandomRotation (Haar), randomize_bends 0 and z_grid_size 20",
             "# (docs/simplify-defaults-study.md). pPvV: P = permute_randomQ,",
             "# V = randomize_virtual_edgesQ. p0v0_simplex is main after PR #72."]
    for sv in STAGED_SOLVERS:
        for r, keys in STAGED_RANDOM.items():
            lines.append(f"{r}_{sv} {STAGEC_COMMON} {keys} {STAGEC_SOLVERS[sv]}")
    return lines


def williams_rows(n):
    """The rows of a Williams Latin square on n (even) treatments: each treatment
    once in each position, and each ordered pair of treatments adjacent once."""
    first, lo, hi = [0], 1, n - 1
    while len(first) < n:
        first.append(lo)
        lo += 1
        if len(first) < n:
            first.append(hi)
            hi -= 1
    return [[(x + k) % n for x in first] for k in range(n)]


def staged_plan(out, scale, write):
    write("configs/staged.txt", staged_configs())
    cfg = f"{out}/configs/staged.txt"
    head = [f"# Generated by study_plan.py --scale {scale}."]
    narms = len(STAGED_RANDOM) * len(STAGED_SOLVERS)
    rows = williams_rows(narms)
    rows_bash = "rows=(" + " ".join(",".join(map(str, r)) for r in rows) + "); "
    groups = STAGED_GROUPS[scale]

    # End to end. Process p of a corpus (knots in file order, relabelings 0-2
    # within each) runs the arms in Williams row p mod 8, after the pass phase.
    def e2e_task(glob, rels, p0, seed, family):
        return (files_or_stop(glob, 1) + rows_bash + f"p={p0}; h=; "
                f"for x in \"${{f[@]}}\"; do for r in {' '.join(map(str, rels))}; do "
                f"$STUDY_BIN/simplify_study time --configs {cfg} --seed {seed} --relabelings 3 "
                f"--relabeling $r --order \"${{rows[$((p % {narms}))]}}\" --pass-phase --warmups 0 "
                f"--family {family} --fingerprint $h \"$x\" || exit $?; "
                f"h=--no-header; p=$((p + 1)); done; done")

    e2e = []
    samples = STAGEC_E2E[STAGED_SCALES[scale]]
    for fi, family in enumerate(samples):
        for si, (label, param, count, per_sample) in enumerate(samples[family]):
            seed = 30000 + 100 * fi + si + 1          # Stage C's seeds: the same relabelings
            c = corpus(family, label, STAGEC_ROOT)
            group = groups.get(label, "corpus")
            e2e.append(f"# {family} {label}: one task per {group}")
            if group == "corpus":
                e2e.append(e2e_task(f"{c}/pd/*.pd", [0, 1, 2], 0, seed, family))
                continue
            if family not in STEM:
                raise ValueError(f"{family} {label}: per-{group} tasks need box or equilateral file names")
            for i in range(1, count + 1):
                glob = f"{c}/pd/{STEM[family]}_{label}_{i}.pd"
                if group == "knot":
                    e2e.append(e2e_task(glob, [0, 1, 2], 3 * (i - 1), seed, family))
                else:
                    e2e += [e2e_task(glob, [r], 3 * (i - 1) + r, seed, family) for r in range(3)]

    # Per embedding: embed-check on the box stuck corpora, every depth.
    views = STAGED_SCALES[scale].replace("stagec", "views")
    embed, task = [], 0
    def embed_task(c, depth, seed):
        nonlocal task
        row = ",".join(map(str, rows[task % narms]))
        task += 1
        return (files_or_stop(f"{c}/stuck/{depth}/*.pd", 0)
                + f"$STUDY_BIN/simplify_study embed-check --configs {cfg} --seed {seed} "
                f"--embeddings {STAGED_EMBEDDINGS} --order {row} \"${{f[@]}}\"")
    fi = list(VIEWS_SCALES[views]).index("box")
    for si, (label, param, count, per_sample) in enumerate(VIEWS_SCALES[views]["box"]):
        if label in STAGED_EMBED[scale]:
            embed.append(f"# views run: box {label}")
            embed += [embed_task(corpus("box", label, VIEWS_ROOT), d, 10000 * (fi + 1) + si + 1)
                      for d in VIEWS_DEPTHS]
    for pi, (family, label, count, per_sample) in enumerate(VIEWS_PILOT[views]):
        if family == "box" and label in STAGED_EMBED[scale]:
            embed.append(f"# pilot corpus: box {label}")
            embed += [embed_task(corpus(family, label), d, 20001 + pi) for d in VIEWS_DEPTHS]

    write("1_staged_e2e.tasks", head + e2e)
    write("2_staged_embed.tasks", head + embed)
    write("SUBMIT", [
        "# Run from the Knoodle checkout, after `test/cluster/study.sh build` (UMFPACK=1).",
        f"# Needs Stage C's samples under $STUDY_OUT/{STAGEC_ROOT}/ and the {views} run's stuck corpora",
        f"# under $STUDY_OUT/{VIEWS_ROOT}/ (and the pilot's under corpus/). Both layers start at once.",
        "# Give them a config with STUDY_TIME of 12:00:00 and STUDY_MEM of 16G (cluster-views.conf).",
        f"test/cluster/study.sh submit {out}/1_staged_e2e.tasks {scale}_e2e",
        f"test/cluster/study.sh submit {out}/2_staged_embed.tasks {scale}_embed",
        "# On a laptop, `local` instead of `submit`.",
    ])
    return ["1_staged_e2e.tasks", "2_staged_embed.tasks"]


def main(argv):
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--out", required=True, help="the plan directory to write")
    p.add_argument("--scale", choices=sorted(SCALES) + sorted(VIEWS_SCALES) + sorted(ZGRID_CORPORA)
                   + sorted(STAGEC_E2E) + sorted(STAGED_SCALES),
                   default="pilot")
    p.add_argument("--fingerprint", action="store_true",
                   help="Alexander check in Stage A (needs the UMFPACK build)")
    a = p.parse_args(argv)

    out = os.path.abspath(a.out)
    os.makedirs(os.path.join(out, "configs"), exist_ok=True)

    def write(name, lines):
        with open(os.path.join(out, name), "w") as f:
            f.write("\n".join(lines) + "\n")

    def task_count(name):
        with open(os.path.join(out, name)) as f:
            return sum(1 for line in f if line.strip() and not line.lstrip().startswith("#"))

    if a.scale in STAGED_SCALES:
        names = staged_plan(out, a.scale, write)
        print(f"wrote {out}: " + ", ".join(f"{task_count(n)} in {n}" for n in names))
        return 0

    if a.scale in STAGEC_E2E:
        names = stagec_plan(out, a.scale, write)
        print(f"wrote {out}: " + ", ".join(f"{task_count(n)} in {n}" for n in names))
        return 0

    if a.scale in ZGRID_CORPORA:
        names = zgrid_plan(out, a.scale, write)
        print(f"wrote {out}: " + ", ".join(f"{task_count(n)} in {n}" for n in names))
        return 0

    if a.scale in VIEWS_SCALES:
        names = views_plan(out, a.scale, write)
        print(f"wrote {out}: " + ", ".join(f"{task_count(n)} in {n}" for n in names))
        return 0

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

    print(f"wrote {out}: {task_count('1_generate.tasks')} generate, {task_count('2_stageA.tasks')} Stage A "
          f"and {task_count('3_stageB.tasks')} Stage B tasks")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
