# Simplify options study: design

Settled with JHC on 2026-12-09; the decisions and their reasons are in section 7.

**Decision behind it:** no Simplify default changes anywhere (library, tools, identify seed, paclet) until
this study is done. That includes the 10k-crossing local-pass rule on the branch `large-knot-defaults`,
which stays parked.

**Goal:** learn how Simplify's options behave across three workloads and sizes from about 10 to
about 1,000,000 crossings, and turn that into two deliverables (section 6):

1. **Library documentation.** It explains how the options act and what the study found per workload,
   so that people and coding agents writing their own C++ generators and identifiers can choose
   sensible combinations.
2. **Auto modes** for knoodlesimplify, knoodleidentify and the paclet, which pick options from the
   input, with overrides kept for expert users.

The three workloads are box knots, equilateral random polygons and PolyFold outputs. Much of the
current tuning was done on PolyFold outputs.

## 1. The parameters

| parameter | lives in | library default | acts in | studied |
|---|---|---|---|---|
| `local_opt_level` | `Simplify_Args_T` | 0 | pass phase | yes |
| `compressQ` | `Simplify_Args_T` | true | pass phase | yes |
| `compression_threshold` | `Simplify_Args_T` | 0 | pass phase | yes |
| `permute_randomQ` | `Simplify_Args_T` → Reapr | true | Reapr | yes |
| `scaling` | `Simplify_Args_T` → Reapr | 1.0 | Reapr | yes, as "z spacing" |
| `z_grid_size` | `Simplify_Args_T` → Reapr | 0 | Reapr | yes, as "z spacing" |
| `randomize_bends` | `Simplify_Args_T` → OrthoDraw | 2 | Reapr | yes |
| `randomize_virtual_edgesQ` | `Simplify_Args_T` → OrthoDraw | true | Reapr | yes |
| `energy` | `Simplify_Args_T` → Reapr | `TV` | Reapr | yes |
| `compaction_method` | `Simplify_Args_T` → OrthoDraw | `Length_MCF` | Reapr | yes |
| `bend_method` | OrthoDraw settings only | `Bends_MCF` | Reapr | no: its only alternative needs CLP |

What the code shows (all in `src/`):

- **Reapr runs only on stuck diagrams.** `Simplify_impl` calls Reapr when the pass phase finds
  nothing more and the diagram is not proven minimal (reduced and alternating). It then tries up
  to `embedding_trials` × `rotation_trials` projections and stops at the first one with fewer
  crossings (`src/PlanarDiagramComplex/Simplify.hpp`, around lines 291 and 516–560).
  - So the seven Reapr-side parameters change nothing on an input that never gets stuck.
  - The library's own default, `embedding_trials = 0`, never runs Reapr at all.
  - PolyFold's `Analyze.hpp` calls `PDC.Simplify()` with library defaults, so PolyFold runs never
    exercise Reapr.
  - `devel/Perf_Simplify` does run Reapr, with `embedding_trials = 10` on one diagram read from a
    file.
- **`z_grid_size > 0` overrides `scaling`** (`src/Reapr/Embedding.hpp:65`). They are one factor,
  "z spacing", with 7 levels: scaling 0.5, 1, 2 or 3, or z_grid 1, 2 or 4.
- **Comment at `Simplify.hpp:502`:** Reapr's embedding breaks when `permute_randomQ` and
  `compressQ` are both false, so the code compresses first. That is the one known coupling between
  the two groups.
- **The consumers already disagree.**
  - Klutter (Henrik's table builder) uses scaling 3 and `TopologicalNumbering` compaction.
  - knoodlesimplify level 6 uses `embedding_trials = 25` and `rotation_trials = 25`.
  - knoodleidentify's escalation uses 5 rotations per embedding.

  Klutter's settings go in as a named candidate.

Held fixed at today's values: `rerouteQ`, `disconnectQ`, `splitQ`, `strategy`, `compress_initialQ`,
`canonicalizeQ`, `embedding_trials` and `rotation_trials`.

## 2. Workloads

| family | generator (already exists) | settings | crossings before simplification |
|---|---|---|---|
| box knots | `~/disco-backbiting`: Hamiltonian cycles of the L × L × L box in the cubic lattice, recorded by `bb_loops_step` (`core/loops.h`) and written by `bb_record_write` (`core/path.h`) | side L | ~0.11 L⁴ (L ≈ 3 → 10, L ≈ 55 → 1M) |
| equilateral random polygons | Knoodle's `ActionAngleSampler::CreateRandomClosedPolygon` (exact sampling) | n edges | ~(3/16) n ln n (n ≈ 450k → 1M) |
| PolyFold outputs | `devel/PolyFold/polyfold` (hard-sphere equilateral polygons, pivot moves) | `-d 1`, uniform pivots, burn-in `-b` 10n, spacing `-s` n, polygons written with `-P` | ~n/4 for n edges (4M edges → 1M) |

- **Sizes:** 11 log-spaced targets of input crossings, 10, 30, 100, … 300k, 1M.
- **Samples per size:** about 200 at the small end, falling to about 3–5 at 1M.
- **PolyFold diagrams shrink by a factor of about 100,000** in simplification, so a 1M-crossing one
  ends near 10 crossings. Nearly all of their work is the pass phase.
- **Box knots** need a small driver in or beside disco-backbiting: equilibrate from the serpentine
  path, step, and write each new cycle. No program there emits loops yet; only its tests call these
  routines. The weights are ignored: we benchmark Simplify, we don't estimate distributions.
- **Each polygon is projected once,** after a random rotation, and the corpus is stored as PD codes.
  Simplify's timing then excludes projection, and every configuration sees the same diagrams.

## 3. Design: three stages

Every Simplify measurement in every stage averages **three runs, each on a random relabeling** of the
input (section 7, Q1).

**Stage A: the pass phase.** Reapr is off (`embedding_trials = 0`), which isolates the three
pass-phase parameters:

- `local_opt_level` ∈ {0, 1, 2, 3, 4};
- compression ∈ {off, on with threshold 0, 1k, 10k, 100k}.

Compression is applied only by the local optimizer (`ArcSimplifier`), which does not run at level 0.
So level 0 is one configuration, not five: 21 configurations in all, the full factorial less four
duplicates, on the whole corpus. Since Simplify always finishes,
crossings should barely move and time is the target. Stage A also counts the diagrams that end stuck
and not proven minimal. Those are where Reapr *would* run, so the count gives Reapr's incidence by
family and size.

**Stage B: Reapr, on the stuck corpora.** There are five stuck corpora, one per depth (Q8): the diagrams
left stuck by Stage A's default configuration, and those left stuck by Simplify with Reapr budgets of
1, 2, 4 and 8 embeddings per Rattle call. A diagram at depth k has survived k failed embeddings in a
row. On the laptop, p for today's settings fell from 1.00 at depth 0 through 0.44, 0.56 and 0.22 to
0.09 at depth 8 (L = 20 box knots). Each Reapr configuration is tested on every corpus directly, one
embedding at a time, with seeded randomness. For each configuration estimate:

- *p*, the chance that one embedding (with its rotations) makes progress;
- *t*, the time for one embedding;
- *t/p*, the expected time to progress;
- the crossings removed when it does make progress.

The factors are z spacing (7 levels), `permute_randomQ` (2), `randomize_bends` (0, 1, 2, 4),
`randomize_virtual_edgesQ` (2), `energy` (TV, TV_MCF, Dirichlet, Bending) and
`compaction_method` (TopologicalNumbering, TopologicalOrdering, Length_MCF). The Height energy was
dropped after the pilot (JHC, 2026-12-13; see the pilot section). The full factorial is 1,344
configurations, so:

1. **B1:** one factor at a time around today's settings, plus Klutter's (about 20 configurations).
2. **B2:** a random sample of about 150 configurations from the whole space, to find interactions.
3. **B3:** the best ~5 go to Stage C.

**Stage C: end-to-end.** The best combinations against today's settings, on fresh samples with new
seeds, every family and size, with Reapr on at knoodlesimplify level 6's trial counts.

## 4. Measurements and checks

- **Time:** Simplify's wall time, the mean of the three relabelings, with its spread. The Tools
  profiler (`TOOLS_ENABLE_PROFILER`; Simplify carries `TOOLS_PTIMER`s) splits pass time from Reapr
  time.
- **Quality:** final crossings, the mean of the three relabelings. There is no ground truth for the
  crossing numbers of large box knots and equilateral polygons, so crossings is the measure. PolyFold
  outputs should essentially always reach minimal crossing number.
- **Reapr incidence:**
  - the fraction of diagrams that end stuck and not proven minimal;
  - the number of Reapr calls per diagram;
  - Reapr's share of the total time.
- **Input features, for the auto modes:**
  - family;
  - input crossings and polygon vertices;
  - link components;
  - crossings left after the pass phase;
  - summand count;
  - how many summands are proven minimal.

  The local-pass levels in Stage A also show directly how much a cheap R1/R2 pass removes.
- **Correctness:** the knot type must not change. Check KLUT names for small summands and the
  Alexander fingerprint for the rest. Any change stops the study.
- **Memory:** peak RSS, at the large sizes.
- **Noise:** Reapr's generator is seeded through `Reapr_T::RandomEngine()`, and relabelings through
  `PD_T::CreatePermutedRandom(random_engine)`. Each timing job has a whole cluster node.

## 5. Harness and machine

**Built 2026-12-09 on branch `simplify-study`; not yet run at scale.**

### The pieces

| piece | where | what it does |
|---|---|---|
| box-knot writer | `~/disco-backbiting/bench/loops.c` → `build/loops_<backend>` | burn in from the serpentine path, then write `-count` Hamiltonian cycles (records from `bb_loops_step`, written by `bb_record_write`), at least `-gap` moves apart. Tested by `tests/test_loops_program.cpp` in that repo. |
| harness | `test/simplify_study.cpp` → `make -C test simplify_study` | four modes, below. `simplify_study_plain` is the same program without UMFPACK (no `--fingerprint`). Both are `kind=bench` rows in `test/manifest.tsv`: built, never run by the tiers. |
| cluster driver | `test/cluster/study.sh`, `test/cluster/study_task.sbatch` | builds everything into `$STUDY_OUT/bin`, then runs a task file as a SLURM array (one task per line), or on the laptop with `study.sh local`. Uses the same private `cluster.conf` as `sweep.sh`. `submit TASKS NAME AFTER` chains runs. |
| planner | `test/cluster/study_plan.py` | writes the task files and configuration files for a run: the pilot, or `--scale smoke` for the laptop. |
| report | `test/cluster/study_report.py` | merges a run's TSVs (with size and depth columns) and writes `report.md` and per-configuration summaries. Compares file by file against the default (common random numbers), with 95% t-intervals over the files; checks every input's fingerprints; marks partial groups. Exit 1 on a fingerprint disagreement. Standard library only. |

Harness modes (full usage in the file's header comment):

- `gen-equilateral --edges N --count K --seed S`: equilateral polygons from `ActionAngleSampler`,
  written as 3D records.
- `project --out-dir DIR --seed S FILE...`: reads 3D records from any of the three generators
  (`x y z` lines; a record ends at a `k` line or at the end of the file; `%` lines dropped), rotates
  each at random, projects it and writes a PD-code file per record.
- `time --configs CFG --seed S [--relabelings 3] [--warmups 1] [--write-stuck DIR --stuck-config NAME]
  [--fingerprint] PD...`: Stages A and C. One row per (file, configuration, relabeling): input and
  output crossings, summands, how many are proven minimal, the stuck crossings, the sorted summand
  sizes, seconds, peak RSS and the Alexander fingerprint.
- `reapr --configs CFG --seed S [--embeddings 4] [--rotations 25] PD...`: Stage B. One row per
  (file, configuration, relabeling, embedding): embedding time, which rotation first made progress
  (0 if none), the rotations' time and the crossings afterwards. So p(R) and the time to progress can
  be read off for every R up to `--rotations`.

A configuration file has one line per configuration, `name key=value ...`, with unset keys at the
library defaults. The keys are the `Simplify_Args_T` field names, and the enum values are the C++
enumerator names (`energy=TV_MCF`, `compaction_method=TopologicalNumbering`).

Library routines used: `LinkEmbedding::FromInString`, `Reapr::RandomRotation`,
`LinkEmbedding::SetTransformationMatrix`, `PlanarDiagramComplex(LinkEmbedding&)`, PDC
`WriteToFile`/`FromFile`, `PD_T::CreatePermutedRandom`, `ActionAngleSampler`,
`OutString::FromMatrix`, `Tools::FromChars`, and `test/link_alexander.hpp`. Two places where the
harness does its own thing, each commented where it lives:

- **It builds the Reapr itself, as `Simplify(args)` does**, only so that the Reapr's generator can be
  seeded.
- **Stage B drives one Reapr embedding by hand.** `Rattle` exposes no per-embedding outcome or time.
  The harness calls `Reapr::Embedding`, then rotations, then a Reapr-free `Simplify` on each
  projection. That Simplify runs the pass phase to the end, where Rattle runs one non-exhaustive
  round, so the harness's p is at least Rattle's.

### Running it

On the laptop:

```sh
make -C test simplify_study
test/simplify_study gen-equilateral --edges 500 --count 3 --seed 2 > eq.xyz
test/simplify_study project --out-dir pd --seed 2 --family equilateral eq.xyz > project.tsv
test/simplify_study time --configs configs.txt --seed 2 --family equilateral --fingerprint pd/*.pd > time.tsv
```

On sapelo2 (over JHC's SSH ControlMaster login, with his OK for each submission):

```sh
test/cluster/study.sh config                  # check the resolved settings
test/cluster/study.sh build                   # simplify_study, loops_splay_ours, polyfold -> $STUDY_OUT/bin
python3 test/cluster/study_plan.py --out $STUDY_OUT/plan_pilot [--fingerprint]
sh $STUDY_OUT/plan_pilot/SUBMIT               # three arrays, each starting when the last has ended
test/cluster/study.sh status pilot_stageA
python3 test/cluster/study_report.py --out $STUDY_OUT --run pilot   # -> $STUDY_OUT/pilot_report/report.md
```

`study.sh` needs, in the private `cluster.conf`: `MODULES` for a recent clang, `DISCO` (the
disco-backbiting checkout), `UMFPACK=1` only if SuiteSparse is available (otherwise there are no
fingerprints), and optionally `STUDY_OUT`, `STUDY_TIME`, `STUDY_MEM` and `EXCLUSIVE` (default 1: one
task per node, for clean timings).

A task file is one shell command per line, with `$STUDY_BIN`, `$STUDY_OUT` and `$TASK_DIR` set.
`study.sh submit TASKS NAME AFTER` starts the array once run AFTER has ended (`afterany`).
`study_plan.py` writes the task files. By hand, this line generates three L = 10 box knots, projects
them and times them:

```sh
cd $TASK_DIR && $STUDY_BIN/loops_splay_ours -L 10 -burnin 100000 -count 3 -gap 1000 -seed 1 > box.xyz && $STUDY_BIN/simplify_study project --out-dir pd --seed 1 --family box box.xyz > project.tsv && $STUDY_BIN/simplify_study time --configs $STUDY_OUT/configs.txt --seed 1 --family box pd/*.pd
```

For PolyFold, `$STUDY_BIN/polyfold -n N -d 1 -b 10N -s N -N K -P 1 -o pf` writes one
`pf/Polygon_*.tsv` per sample, K + 1 in all: `Polygon_000000000` is the polygon right after burn-in.
It is seeded only if given **both** `--pcg-state S` and `--pcg-increment` (an odd constant);
`--pcg-state` alone leaves the increment random.

### The pilot (submitted 2026-12-10: jobs 50935532–4)

`python3 test/cluster/study_plan.py --out DIR` writes it: three task files run in order, plus the
configuration files and a `SUBMIT` script. `--scale smoke` is the same plan with every size shrunk;
it ran end to end on the laptop with `study.sh local` (66 tasks, about 20 s, every task exit 0, no
fingerprint disagreements).

| family | ~10k crossings | ~1M crossings | generator settings |
|---|---|---|---|
| box | L = 16, 10 samples | L = 52, 3 samples | burn-in 1000 n moves, gap 100 n (n = L³) |
| equilateral | n = 6,200, 10 samples | n = 410,000, 3 samples | `gen-equilateral` |
| PolyFold | n = 43,000, 10 samples | n = 4,300,000, 3 samples | `-d 1 -b 10n -s n`, seeded |

1. **Generate** (6 tasks): one per (family, size). Generate, then project into
   `$STUDY_OUT/corpus/<family>/<size>/pd/`.
2. **Stage A** (30 tasks): per (family, size), one task runs the 21 Stage A configurations and
   writes the depth-0 stuck corpus. Four more tasks run Reapr budgets 1, 2, 4 and 8, each writing its
   own stuck corpus to `stuck/reapr_eK/`.
3. **Stage B** (30 tasks): per (family, size, depth), the 19 B1 configurations (today's settings, one
   factor changed at a time, and Klutter's): 4 embeddings × 25 rotations × 3 relabelings on at most 30
   stuck diagrams. A depth with no stuck diagrams is a result, not a failure.

**Box burn-in and gap are my guesses, for JHC to check.** Nothing in disco-backbiting measures the
backbite chain's mixing time. A new cycle appears about every 0.16 n moves; 1000 n and 100 n are
generous and cheap (under a minute at L = 52).

**Costs measured on the laptop (Apple M4), for sizing jobs:**

| step | ~1M crossings | note |
|---|---|---|
| box generation, L = 52 | 2.4 s at burn-in 100 n | so about 25 s at 1000 n |
| equilateral generation, n = 410,000 | 142 s per polygon | superlinear: 0.8 s at n = 50,000 |
| PolyFold, n = 500,000 (115k crossings) | 109 s | about 20 min expected at n = 4.3M |
| projection | 0.4 s | any family |
| Simplify, Reapr off | box 2.8 s, equilateral 0.5 s | PolyFold (115k): 36 ms, to the unknot |
| Simplify, Reapr budget 1 | box 192 s per relabeling | 1.05M → 17,381 crossings (43,827 with Reapr off) |
| peak memory | about 0.6 GB | |

So the guess above (10–60 s per Reapr-off run at 1M) was pessimistic. The long tasks are the box
Reapr-budget tasks at L = 52: budget 8 may take hours. The default `STUDY_TIME` of 12 hours
should cover them, but the pilot will tell.

**The pilot's five box L = 52 Stage B tasks ran out of memory (2026-12-10).** All other tasks exited
0. Stage B tasks 6–10 were killed at 16 GB after 2.5–4.3 hours, each during the `bending` rows of
its first file. The PolyFold Stage B tasks had no input: PolyFold diagrams are never stuck after
Stage A.

- **Cause:** `Tensors::UMFPACK::NumericFactorization()` did not free the previous factorization,
  and `FreeNumeric()` was private. Reapr's Bending and Dirichlet energies (`LevelsQP_SSN`) refactor
  on every Newton iteration, so each leaked factorization stays until the process ends. The same
  leak made Stage A's memory grow with `--fingerprint`, because `test/link_alexander.hpp` refactored
  one object for every evaluation point. Filed as HenrikSchumacher/Tensors#5.
- **Not the cluster:** the memory test job 50953825 ran Stage B's `today` configuration under glibc,
  a lower mmap threshold, jemalloc and tcmalloc; the peaks were 115–154 MB in every case.
- **Fixes:** for the rerun, the cluster checkout carries a one-line local patch to
  `submodules/Tensors/UMFPACK.hpp` (`this->FreeNumeric();` at the top of
  `NumericFactorization()`), saved as `$STUDY_OUT/bin/tensors-umfpack.patch`.
  `$STUDY_OUT/bin/VERSIONS` records it. The pilot's own binaries are kept in
  `$STUDY_OUT/bin_pilot_283f7a4f/`. Henrik has since fixed the leak upstream (Tensors `8224f7c`,
  2026-12-12), Knoodle `main` pins the fix since `38aea32a`, and this branch merged `main` on
  2026-12-13 (`fabbf4d7`). Refactoring one UMFPACK object six times now leaks nothing (macOS
  `leaks`; 60 leaks and 32 MB before). So the next cluster build drops the local patch, and
  `test/link_alexander.hpp` keeps refactoring one object: a fresh object per point was tried
  locally as a workaround and dropped.
- **Rerun:** the same five task lines (seed 1002) as their own run, `pilot_stageB_L52`, at 32 GB
  (job 50955897, submitted 2026-12-10).
  On the laptop, patched Bending ran one config's 12 embeddings (3 relabelings × 4) of the
  36k-crossing depth-0 diagram in 24 minutes. Its peak was 10.2 GB, and memory did not grow from
  one embedding to the next.
- **Rerun result (2026-12-13):** all five tasks exited 0 with all 684 rows, in 23–45 hours, at
  most 2.3 GB each (sacct). They are now tasks 6–10 of `pilot_stageB`. The killed originals are in
  `pilot_stageB/killed_16G/`, and `pilot_stageB/RERUN_NOTE` says so. The pilot report is
  `$STUDY_OUT/pilot_report`: every task of all three phases exited 0, and the Alexander
  fingerprints agree on all 39 inputs.

**Height is dropped from the study (JHC, 2026-12-13).** In the pilot it was never distinguishably
better than today's settings. Its expected time to progress was 40–150 times today's on the
stuck box L = 52 diagrams and 5–52 times on equilateral n = 410,000. At 25–61 minutes per
embedding, it took 68% of the 181 CPU-hours of box L = 52 Stage B. JHC does not expect Henrik
to keep supporting it. From now on `study_plan.py` writes 18 B1 configurations instead of 19.

### What the smoke tests found (laptop, 2026-12-09)

These are a handful of diagrams, so they are directions, not results.

1. **Relabelings still matter under `compress_initialQ`.** `Simplify` compresses every input first by
   default. Compress renumbers in traversal order, so three relabelings differ only in where the
   traversal starts. That is still enough to change the result: an L = 20 box knot ended at 415, 389
   and 432 crossings. `compress_initialQ` is a configuration key, in case it should be a factor.
2. **The informative stuck diagrams are in the middle of the Reapr chain.** On the diagram that
   Stage A's default configuration left stuck (415 crossings, L = 20), almost every embedding made
   progress on its first rotation: p ≈ 1. On the diagram left stuck after a full 25 × 25 Reapr run
   (313 crossings), 32 embeddings × 25 rotations made no progress at all: p = 0. Neither end measures
   much, so Stage B uses corpora from Reapr budgets 1, 2, 4 and 8 as well (Q8), where p was 0.44,
   0.56, 0.22 and 0.09.
3. **Most of Reapr's time goes to the final failure.** Simplify with Reapr at 25 × 25 took L = 20
   from about 22k crossings to 257 in 1.3–1.5 s. Each failing embedding costs 25 rotations, so the
   last 25 failed embeddings are most of that time. On a 300-edge equilateral polygon, Reapr spent
   15 ms, about 500 times the pass phase, on small stuck summands and removed nothing. That is the
   "more trials is not a try-harder button" point, already visible.
4. **OrthoDraw seeds itself from `std::random_device`,** a fresh generator per embedding
   (`src/OrthoDraw.hpp`). So runs with `randomize_bends > 0` or `randomize_virtual_edgesQ` are not
   exactly reproducible from a seed; everything else is. That is fine for averages. It may be worth
   telling Henrik (a seedable OrthoDraw), but not yet.
5. **Box knots are a little denser than the table says.** L = 10 gave about 1.2k crossings (0.12 L⁴),
   and L = 20 about 20–23k (0.13–0.15 L⁴). The size grid should be set from the pilot's projections.
6. **The first Simplify on a file is slower** (first-touch allocation). That would count against
   whichever configuration comes first, so `time` makes one untimed warm-up run per file
   (`--warmups`).
7. **Correctness held.** Every run on one input gave the same Alexander fingerprint, across all
   configurations and relabelings, even when the final crossings ranged from 257 to 432.
8. **`src/PlanarDiagram/Permute.hpp` is dead code:** nothing includes it. The live routine is
   `PD_T::CreatePermutedRandom` in `Relabel.hpp`, the one Reapr uses.

### Machine

**It runs on the sapelo2 cluster.** The laptop builds, checks and smoke-tests the harness.

- **Jobs:** SLURM arrays through `study.sh`, each task on an exclusive node by default. Each task's
  `.err` file records its node and command.
- **Generation:** the corpus is generated there too, written once and reused by every
  configuration.
- **Access:** since 2026-12-09, `ssh sapelo2` over a ControlMaster connection that JHC opens
  himself (password and Duo). Submitting spends the `jhclab` allocation, so each submission waits
  for his OK.
- **Pilot first:** 2 sizes × 3 families × a few configurations. It replaces the guessed costs (at 1M
  input crossings, roughly 10–60 s per Simplify run with Reapr off, times three relabelings). It also
  sizes Stage B, which depends on how many stuck diagrams there are and how big they are. The L = 64
  cube knot left a 107k-crossing summand after Simplify5, and Reapr on that size is expensive.

## 6. What the study delivers

The study reports. It does not change anyone's defaults by itself.

- **Library documentation** (with Henrik). It is for experts and coding agents who call `Simplify`
  from C++, and gives:
  - how each option acts;
  - which phase it touches;
  - the measured results per workload and size;
  - workload-based advice.

  For example: "if your curves are small or represent simple knots, Reapr likely never runs, so more
  Reapr trials is not a 'try harder' button." Where it lives (a guide in `docs/`, comments on
  `Simplify_Args_T`, or both) is settled with Henrik.
- **Auto modes for knoodlesimplify, knoodleidentify and the paclet.** Each tool picks its options
  from the input: its size, or something more elaborate when the data supports it. That flexibility
  is the tools' alone. Any change the study suggests for the library's own defaults is at most one
  fixed-size switch (Q2), proposed to Henrik with the data. Explicit flags
  remain for expert users. The three may well end up choosing differently from each other and from
  the library's defaults.
- **Klutter is out of scope.** Its options will always differ from everything else.

## 7. Decisions (Q&A with JHC, 2026-12-09)

**Q1, the decision rule.** Simplify always runs to completion and eventually does every pass
reduction, so its output can depend only on the order in which passes are found and applied. The
one lever on that order is the input's labels.

- **Every Simplify measurement averages three runs,** each on a random relabeling of the input
  (Henrik's `PD_T::CreatePermutedRandom(random_engine)`, `src/PlanarDiagram/Relabel.hpp`). No timing or
  quality figure is trusted from a single labeling.
- **Quality is the final crossing count.** Excess crossings over KLUT's crossing numbers is dropped:
  there is no ground truth for the crossing numbers of box knots or equilateral polygons. PolyFold
  outputs should essentially always simplify to minimal crossing number, so for them time is what
  matters.
- **Quality counts as the same within noise:** better on some inputs and worse on others, or very
  close on all of them.
- **Rule:** among candidates whose crossings are the same within noise, the fastest wins.

**Q2, size-dependent settings.** The limit depends on who owns the setting:

- **Library defaults (`Simplify_Args_T`, Henrik's):** one value, or at most a switch at one fixed
  crossing count, and only when the gain is large. Anything more elaborate will not fly with Henrik.
  JHC's example of an acceptable switch: TV minimization changing backend from MCFSimplex to RelaxIV
  for large diagrams. RelaxIV ships in `submodules/Min-Cost-Flow-Class/RelaxIV/`, but nothing in
  `src/` uses it today; TV goes through `LevelsLP_MCF`, which is MCFSimplex (`src/Reapr.hpp:303`). So
  a switch like that needs Henrik to wire the backend in first. The study can only show where such a
  switch would pay.
- **The tools (knoodlesimplify, knoodleidentify, the paclet):** much more freedom. Their auto modes
  may depend on size or on more elaborate features of the input (Q7).

**Q3, box knots.** Hamiltonian cycles of the L × L × L box in the cubic lattice, taken from the code in
`~/disco-backbiting`, **not** from `ndmansfield`. There, `bb_loops_step()` (`core/loops.h`) watches
for the path's ends becoming neighbours and records each cycle as a curve plus a weight.
`bb_record_write()` (`core/path.h`) writes it as `x y z` lines, then `% weight N`, then `k`. That is
the format of the `loop_L64_000.xyz` used in the handoffs. DESIGN.md's "Reading out loops" table gives
the moves per new cycle, which sets how long the large-L samples take.

**Q4, PolyFold settings.** The settings Simplify was tuned with:
- hard-sphere diameter 1;
- uniform pivots;
- burn-in 10n;
- spacing n.

About 4n edges give about n crossings before simplification, and simplification cuts crossings by
about 100,000×. So large PolyFold outputs are needed: about 4M edges for 1M input crossings. Burn-in
at that size is 40M pivot attempts per chain.

**Q5, CLP.** Left out. The study covers only what our builds can run (no `KNOODLE_USE_CLP`), so
`Bends_CLP`, `TV_CLP`, `Length_CLP` and `AreaAndLength_CLP` are not tested, and `bend_method` drops
out. Ten parameters remain.

**Q6, where it runs.** On the sapelo2 cluster (section 5).

**Q7, who acts on the results.** The study reports; nobody's defaults change automatically.
- **knoodlesimplify, knoodleidentify and the paclet** will probably choose options differently from the
  library's `Simplify_Args_T` defaults, and possibly from each other. Each should tune itself to the
  input: an auto mode by size, or by something more elaborate, with overrides for the occasional
  expert user.
- **The library** is for people who know what they are doing, and for agents writing combined
  generator/identifiers in C++. Its deliverable is documentation of how these choices work and what
  the study found, so that future coding agents can propose sensible option combinations for their
  workload.
- **Klutter's** options will always differ from everything else.

**Q8, which stuck diagrams Stage B uses** (settled after the smoke tests). Five corpora: depth 0 (stuck
after Stage A's default configuration) and the diagrams left stuck by Simplify with Reapr budgets of 1,
2, 4 and 8 embeddings, 25 rotations each. JHC: "Yes, 1, 2, 4, 8."
