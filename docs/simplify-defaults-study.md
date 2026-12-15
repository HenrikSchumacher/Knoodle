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
seeds, every family and size, with Reapr on at knoodlesimplify level 6's trial counts. Designed
2026-12-14 as a 2×2 of solver and randomization: section 5, "Stage C: solver × randomization".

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

### Audit of `scaling` and `z_grid_size` (laptop, 2026-12-13)

JHC doubted the pilot's `z_grid_size` results. This section checks the code, then the knot types.

**The code.** `scaling` and `z_grid_size` are the same knob.
- `Reapr::Embedding_VertexCoordinates` (`src/Reapr/Embedding.hpp`) sets z = scale × level. The scale is
  `z_grid_size` if that is positive, and otherwise `scaling` × min(width, height) / (level range).
  The only difference is the second setting's normalization by the diagram.
- The common axis is the embedding's **aspect**: its z extent over the smaller of its x and y
  extents. Under `scaling` the aspect equals the setting. Under `z_grid_size` = g it is
  g × (level range) / min(width, height).
- OrthoDraw's grid is 20, not 10 (`x_grid_size`, `y_grid_size` in `src/OrthoDraw.hpp`), and
  neither Simplify nor `knoodlesimplify` changes it.
- Measured aspects at `z_grid_size` 1: about 6×10⁻⁵ on the box L = 52 stuck diagrams, 0.002–0.003
  on box L = 16, and 0.003–0.0125 on the small equilateral summands. So the pilot's g = 1, 2, 4
  were 1,000–17,000 times flatter than today's settings, and g ≈ 500 (L = 16) to 17,000
  (L = 52) would match them.

**Knot type is safe for every positive scale.**
- The level constraints (`src/Reapr/LevelsConstraintMatrix.hpp`) use the two outgoing arcs of
  each crossing (positions 4c and 4c + 1). They make the over arc's level at least 1 above the
  under arc's.
- The embedding keeps each strand at its outgoing arc's level through the crossing, and jumps
  levels at the middle of the arc. So any positive scale gives an isotopic polygon.
- After the rotation, `LinkEmbedding_Int::ComputeEdgeCoordinates` scales by a power of 2 so that
  the largest coordinate fills about 60 bits, rounds, and then uses exact integer predicates.
- The rounding error is about 2⁻⁶⁰ of the largest coordinate, around 10⁻¹³ grid units at
  L = 52. Strands are at least one unit apart even at `z_grid_size` 1.

**The fingerprint test.**
- `simplify_study reapr --fingerprint` now checks every simplified projection against the
  input's Alexander fingerprint. Stage B also reports each embedding's `aspect`.
- Swept settings: `scaling` 1, 0.3, 0.1, 0.03, 0.01, 0.001, and `z_grid_size` 1, 2, 4, 16, 64,
  256, 1024, 4096, 16384.
- Box L = 16 and both equilateral corpora had all five depths, 3 relabelings × 4 embeddings ×
  25 rotations. Box L = 52 had 9 of the settings on its depth-0 and depth-8 files, with
  1 relabeling × 2 embeddings × 10 rotations.
- Result: **1,176,236 projections, no disagreement.**
- Negative control: switching one random crossing changed the fingerprint in 866 of 885 cases.
  All 19 misses are on equilateral summands of 8–11 crossings; on box L = 16 every switch was
  caught.

**What the pilot's `z_grid_size` numbers meant.**
- Stage B counts any reduction as progress. On the box L = 52 depth-8 diagrams (13,000–16,000
  crossings), very flat embeddings (aspect at most 0.01) found progress at once, but each
  success removed only 12–66 crossings (medians). Today's settings found none in 60
  projections.
- On the depth-0 diagrams (35,000–39,000 crossings), `z_grid_size` 1 removed a median 407
  crossings per success, against 6,417 for today's settings. Its rate was 66 crossings per
  second, against 251 for today's, and 750 at aspect 0.06 (`z_grid_size` 1024). These are 3
  files × 2 embeddings, so treat them as directions.
- On the smaller corpora, expected time to progress relative to today's settings:
  - **Very flat (aspect at most 0.01):** mostly lost on box L = 16 and equilateral n = 6,200
    (up to 29 times slower). The exception is box L = 16 at depth 4, where aspect 0.01 was
    0.6–0.7 times. They also lost at depth 0 of equilateral n = 410,000.
  - At depths 1–8 of n = 410,000 the very flat settings beat today's (0.03–0.6 times), where
    today's succeeded in only 1–8% of embeddings. They were no better than the moderate aspects.
  - **Moderate (aspect 0.03–0.3):** 0.3–0.8 times on box L = 16 at depths 4 and 8, but mixed
    at depths 1 and 2 (0.6–8 times). On equilateral n = 410,000 at depths 1–8, 0.02–0.5 times.
  - **Very tall (aspect 6 and above):** lost on box L = 16 and equilateral n = 6,200 (1.1–8
    times). On n = 410,000 they were mixed: from 0.24 times today's to no progress at all.
  - Equilateral n = 6,200 at depths 4 and 8 never made progress under any setting.
- Today's baseline is weak at the deep depths (few successes), so these ratios are noisy there.
- So Stage B needs a size-aware objective: **crossings removed per second**, or the end-to-end
  Stage C comparison, rather than time to any progress at all.
- The scratch outputs are in the session scratchpad (`zaudit/`), not kept.

**Side finding: the rotation sampler.**
- `Reapr::RandomRotation` draws a uniform axis and an angle uniform on [0, π]. The uniform
  measure on SO(3) has angle density (1 − cos θ)/π.
- So the view direction lands within 10° of straight down 9.1% of the time, against 1.5% for
  uniform rotations (simulation). This can't change knot type, but it changes which
  projections get tried.

**Reframing (JHC, 2026-12-13): this is a distribution on projection directions.**
- Rotating the scaled embedding D_s E (D_s = diag(1, 1, s)) by R and projecting gives the same
  oriented diagram as projecting E along w ∝ D_s⁻¹ R⁻¹ e_z. Only the view direction matters,
  and oblique parallel projections add nothing.
- So `scaling` and `z_grid_size` choose a distribution on view directions. With uniform
  rotations it is the angular central Gaussian with covariance diag(1, 1, s⁻²), whose median
  tilt from vertical is arctan(√3 s): today 60°, `scaling` 0.1 about 10°, `z_grid_size` 1 at
  L = 52 about 0.006°.
- Tilt acts like a step size. Near-vertical views make small, cheap changes, which still pay on
  huge diagrams; small stuck diagrams need larger tilts.
- JHC approved the experiment the same day: build every embedding at `scaling` 1, let the
  harness sample the view direction, and check the equivalence first. Results below.

### View-direction experiment (laptop, 2026-12-13)

**The harness.**
- `test/simplify_study.cpp` takes a configuration key `directions=`, which only the harness
  reads. Its values:
  - `reapr`: today's `Reapr::RandomRotation`; the default.
  - `uniform`: uniform on the sphere.
  - `acg:S`: what `scaling` = S gives with uniform rotations. Median tilt arctan(√3 S): S = 0.1
    is about 10°, 0.01 about 1°.
  - `logmix:LO:HI`: S log-uniform on [LO, HI], drawn for each projection.
  - `widen:S0:F`: S = S0 · F^(k−1) for the k-th rotation of an embedding, capped at 1.
- Stage B reports `view_scale`, the S of the projection that made progress.
- The new mode `simplify_study equivalence` checks the claim behind all this.

**The equivalence holds exactly.**
- This was run on 66 stuck diagrams (box L = 16 and 52, equilateral n = 6,200 and 410,000) at
  `scaling` 0.001, 0.01, 0.1 and 3, with OrthoDraw's randomization off.
- The embedding at `scaling` s equals the one at `scaling` 1 in x and y. Its z is s times the
  other's, to 2 × 10⁻¹⁶ relative.
- All 5,100 projections gave the same long MacLeod code both ways: rotating the scaled embedding
  by R, and viewing the unscaled one along D_s⁻¹ Rᵀ e_z.

**The sweep.**
- Embeddings were all at `scaling` 1, with Simplify's default OrthoDraw settings. Eleven
  direction specs were tried:
  - today and uniform;
  - `acg` at 0.3, 0.1, 0.03, 0.01 and 0.001;
  - two log-uniform mixtures and two widening schedules.
- The corpora were the audit's (box L = 16 and equilateral n = 410,000 at every depth;
  n = 6,200 at depths 0–2). Box L = 52 used 7 of the specs, on 3 files at depths 0 and 8.
- 734,243 projections were fingerprinted, with 0 disagreements.
- Crossings removed per second, as a multiple of today's:

  | stuck corpus (median crossings) | uniform | acg 0.1 | acg 0.01 | logmix 0.001–1 | best fixed S |
  |---|---|---|---|---|---|
  | box L16, depth 1 (113) | 0.90 | 3.27 | 1.15 | 2.10 | 0.1 |
  | box L16, depth 2 | 1.56 | 1.61 | 0.22 | 0.95 | 0.3 (2.21) |
  | box L16, depth 4 | 1.28 | 2.45 | 2.43 | 2.23 | 0.1 |
  | box L16, depth 8 | 0.82 | 1.41 | 0.81 | 1.85 | 0.1 |
  | eq n6200, depth 1 (14) | 1.11 | 1.22 | 0.75 | 1.22 | 0.1 |
  | eq n6200, depth 2 | 1.12 | 2.73 | 1.01 | 1.96 | 0.1 |
  | eq n410000, depths 1–8, < 100 cx | 0.64 | 1.06 | 0.33 | 0.77 | 0.1 |
  | eq n410000, depths 1–8, ≥ 100 cx (about 1,400) | 0.04 | 8.40 | 30.2 | 11.2 | 0.01 |
  | box L52, depth 0 (36,004) | 1.12 | 0.91 | 0.84 | 1.51 | 0.1–1 |
  | box L52, depth 8 (14,984) | 0 | 8.9 | 239 | 113 | 0.01 |

- At depth 0, box L = 16 and n = 6,200 stayed within 0.8–1.2 times today for S ≥ 0.03.
  Smaller S lost.
- Rates at n = 410,000 depth 0 can't be compared: some progress there is a split into
  summands with more crossings in total. Time to progress was 0.61–0.72 of today's for S from
  0.01 to 0.1 and for the mixtures.

**What it shows.**
- **Uniform rotations are worse than today's sampler** on big diagrams: 0.04 times today's rate
  at n = 410,000 ≥ 100 crossings, and none at L = 52 depth 8. Today's sampler puts extra weight
  near vertical (see the side finding above), and that helps. Changing `RandomRotation` to the
  uniform measure would make Simplify worse.
- **The best fixed scale shrinks as the stuck diagram grows:**
  - about 0.1 (10°) at roughly 15–150 crossings;
  - 0.01–0.03 (1–3°) at about 1,400;
  - 0.001–0.01 at about 15,000.
  
  That is a scale falling roughly like crossings^(−0.6), from three sizes only.
- **Small stuck diagrams barely move** under any distribution. At n = 410,000 below 100
  crossings, 33 of 1,344 embeddings made progress under today's sampler. Many of these may be
  close to minimal.
- **`acg` 0.1 is the safe single change:** never below 0.91 times today, and 1.06–9.5 times
  today at depths 1 and up. It leaves a factor of 3.6–27 on the table for the biggest diagrams.
- **The log-uniform mixture on [0.001, 1]** never fell below 0.77 times today. It was within a
  factor of 3.4 of the best fixed scale everywhere, and best at L = 52 depth 0 and L = 16
  depth 8. This fits the reframing: one distribution is serving several sizes at once.
- **The widening schedule** (from 0.001, 1.5 times wider per rotation) was about even with the
  mixture at depths 1 and up. It was worse at depth 0: 0.62 times today at L = 16.
- **Noise:**
  - Simplify's defaults (`randomize_bends` 2, `randomize_virtual_edgesQ` true) seed OrthoDraw
    from `std::random_device`, so configurations don't share embeddings.
  - Today's p at L = 16 depth 1 was 0.28 here and 0.34 in the audit sweep.
  - Ratios within about 1.5 at small p are noise, and L = 52 rests on 6 embeddings.

**Next:** share each embedding across all direction specs, and test a size-aware scale. JHC
approved both the same day; results below.

### Paired sweep: shared embeddings and size-aware scales (laptop, 2026-12-13)

**The harness.**
- `reapr --shared-embeddings` builds each embedding once and tries it under every
  configuration. The configurations must differ only in `directions=`.
- Each configuration gets an equally seeded generator. Every spec but `reapr` takes the same
  draws per try (one uniform, then three Gaussians), so the specs differ only in how they turn
  the same random numbers into directions. `uniform` and `acg:1` gave identical rows.
- New specs:
  - `size:C:A` sets S = min(1, C · n^(−A)), with n the crossings of the diagram being
    re-embedded.
  - `sizemix:C:A:W` is log-uniform on [S_n / W, S_n · W].
- The view-direction generators use their own stem (`stem#views`). `Stream()`'s purpose field
  has only two bits.
- The command-line parser now refuses an option value that starts with `--`. A missing flag had
  silently eaten `--fingerprint`.

**The run.**
- Twelve specs:
  - today, uniform, and `acg` at 0.3, 0.1, 0.03, 0.01 and 0.001;
  - logmix 0.001–1;
  - `size` 1:0.5, 3:0.7 and 10:0.85;
  - `sizemix` 3:0.7:10.
- The three size rules give S ≈ 0.27–1 at 14 crossings, about 0.1 at 113, 0.02 at 1,400 and
  0.003–0.008 at 15,000.
- The small corpora were run as before, with 4 relabelings × 12 embeddings per file (4 times
  the samples). Box L = 52 ran at all five depths, 3 files each, with 4 embeddings.
- 3,156,501 projections were fingerprinted, with 0 disagreements.
- The analysis (`analyze_crn.py`) resamples stuck diagrams with all their embeddings, giving 95%
  bootstrap intervals for the ratio of crossings removed per second to today's. A split that
  adds crossings counts as 0 removed.

**Depths 1–8, by stuck size** (rate as a multiple of today's, with 95% interval):

| crossings (stuck diagrams) | uniform | acg 0.1 | acg 0.01 | logmix | size 1:0.5 | size 3:0.7 |
|---|---|---|---|---|---|---|
| < 30 (68) | 1.00 | 1.00 | 0.41 | 0.72 | 1.01 | 1.00 |
| 30–100 (90) | 1.02 | 1.56 [1.0, 1.9] | 0.77 | 1.33 | 1.46 [1.1, 1.7] | 1.45 [1.3, 1.6] |
| 100–300 (30) | 0.74 | 2.6 [2.2, 3.1] | 1.7 | 2.0 | 2.65 [2.2, 3.1] | 2.61 [2.2, 3.1] |
| 300–3,000 (8; 1 source knot) | 0.21 | 10 | 54 [28, 124] | 19 | 43 [25, 96] | 50 [29, 108] |
| ≥ 3,000 (12; 3 source knots) | 0.16 | 11 | 47 [29, 133] | 32 | 45 [29, 113] | 44 [27, 113] |

**At depth 0:**
- The size rules gain 1.06–1.22 below 100 crossings, about 1.5 at 100–300 and about 6.8 on the
  two n = 410,000 summands of 399 and 1,593 crossings.
- On L = 52 depth 0 (36,000 crossings), `size` 1:0.5 gains 1.30, while 3:0.7 and 10:0.85 gain
  1.11 and 1.01. Fixed S from 0.03 to 0.3 gain about 1.5 there. A diagram fresh out of the
  first round takes larger tilts than a deeply stuck one of half its size.

**What it shows.**
- **No fixed scale serves every size.**
  - `acg` 0.1 is about 5 times short of the best above 300 crossings.
  - `acg` 0.01 loses to today below 100.
- **A size rule does serve every size.**
  - S = 1/√n (`size:1:0.5`) was at or above today in every corpus, depth and size band
    (1.01–110 times).
  - In every band it was within the interval of the best fixed scale, except L = 52 depth 0
    (1.30 against 1.51 [1.37, 1.86] for `acg` 0.1).
  - The three size rules can't be told apart at depths 1–8.
  - So 1/√n is the simplest candidate: median tilt arctan(√(3/n)), about 9° at 113 crossings
    and 0.8° at 15,000.
- **Mixtures lose to the size rule:** logmix by 1.3–2.3 times above 100 crossings, and
  `sizemix` by 20–37% (against `size` 3:0.7, its centre). A mixture spends draws at the wrong scales. This is JHC's
  point-mass argument: once size is known, a point mass at the right scale wins.
- **Uniform rotations stay worse than today's sampler:** 0.16–0.21 times above 300 crossings.
- **Below 30 crossings nothing helps.** Only 44 of 3,264 embeddings made progress, so these are
  probably close to minimal.
- **Caveat: the large bands are thin.**
  - The 300–3,000 band is two summands of one equilateral knot, and the ≥ 3,000 band is three
    box knots, each at four depths.
  - The bootstrap treats depth variants as independent, so those intervals are too narrow.
  - The direction of the effect is not in doubt: today makes progress in 8 of 48 embeddings
    at ≥ 3,000, the size rules in 48 of 48. Its size is not settled.

**Next (proposed):**
1. **Simplify's side.** By the equivalence, the minimal library change is `scaling` =
   S(n) for each re-embedded diagram, keeping `Reapr::RandomRotation`. That is a different
   distribution from `acg` under uniform rotations, so the harness should test it directly:
   Reapr's rotation applied to the D_S-scaled embedding. JHC approved it the same day; results
   in the next section.
2. **The cluster run.** It would cover many more large stuck diagrams (all the box L = 52 and
   equilateral n = 410,000 corpora) with `--shared-embeddings`. It needs JHC's OK.
3. **End-to-end.** Stage C, the whole of Simplify with the size rule against today's
   defaults.

### Today's sampler with a per-diagram scaling (laptop, 2026-12-13)

**The question.** The smallest library change keeps `Reapr::RandomRotation` and sets `scaling` =
S(n) for each re-embedded diagram. That is not the distribution `size:C:A` tested, which uses
uniform rotations. Does it keep the gain?

**The harness.**
- `reapr:S` applies R·D_S, with R from `Reapr::RandomRotation`. LinkEmbedding reads y = A·x for
  any matrix A, so this is the embedding at `scaling` = S, rotated by R.
  `reaprsize:C:A` uses S = min(1, C · n^(−A)).
- The reapr specs draw their rotations exactly as `reapr` does, so they pair with today draw for
  draw. On 6 box L = 16 files, `reapr:1` repeated today's 48 rows exactly, fingerprints included.
- `equivalence` now also compares R·D_s on the `scaling` = 1 embedding with R on the
  `scaling` = s embedding (column `same_R_Ds`). On the same 66 stuck diagrams as before, all
  5,100 projections gave the same diagram.

**The run.**
- Eight specs, all on shared embeddings:
  - today;
  - today's sampler with `reaprsize` 1:0.5 and 3:0.7, and with fixed `reapr` 0.1 and 0.01;
  - uniform rotations with `size` 1:0.5, and with fixed `acg` 0.1 and 0.01.
- **A wider equilateral corpus.** The earlier local copy of n = 410,000 held the first 30 files
  per depth, all from source knot 1. This run took every stuck diagram of 30 or more crossings
  from the cluster's corpus: 375 files over the five depths, from all three source knots.
  Box L = 16, n = 6,200 (now at all five depths) and box L = 52 ran as before.
- 4,046,011 projections were fingerprinted, with 0 disagreements. The run took 18 minutes.
- The analysis (`analyze_crn2.py`) adds a second interval that resamples whole source knots,
  keeping all the summands and depths of one generated knot together. With few source knots in
  a band, that is the honest interval.

**Depths 1–8, by stuck size** (rate as a multiple of today's; 95% interval by source knot):

| crossings (stuck diagrams; source knots) | today's sampler, S = 1/√n | today's sampler, S = 0.1 | uniform, S = 1/√n | uniform, S = 0.1 | uniform, S = 0.01 |
|---|---|---|---|---|---|
| < 30 (69; 9) | 0.87 [0.69, 0.93] | 0.77 | 1.06 [0.99, 1.15] | 1.01 | 0.36 |
| 30–100 (254; 9) | 1.06 [0.73, 1.33] | 1.06 | 1.38 [1.04, 1.59] | 1.42 | 0.64 |
| 100–300 (65; 11) | 2.29 [1.94, 2.55] | 2.20 | 3.18 [2.66, 3.65] | 3.00 | 2.58 |
| 300–3,000 (17; 3) | 30 [14, 43] | 11 | 39 [20, 56] | 7.1 | 50 [26, 69] |
| ≥ 3,000 (12; 3) | 39 [17, 1,030] | 20 | 48 [19, 1,030] | 11 | 47 |

`reaprsize` 3:0.7 tracks 1:0.5 (0.89, 1.05, 2.29, 33, 40). Specs that were also in the earlier
sweep move by up to 30%: `size` 1:0.5 at 100–300 went from 2.65 to 3.18, and `acg` 0.1 at
300–3,000 from 10 to 7.1. This corpus has two more equilateral source knots.

**Uniform with 1/√n against today's sampler with 1/√n**, paired directly:
- depths 1–8: 1.23 [1.10, 1.61], 1.30 [1.19, 1.44], 1.39 [1.32, 1.47], 1.30 [1.21, 1.37] and
  1.21 [1.01, 1.52], from the smallest band to the largest;
- depth 0: 1.13, 1.23, 1.25 and 1.19, all with intervals above 1, and 0.97 [0.88, 1.12] on box
  L = 52 (36,000 crossings).

**What it shows.**
- **The minimal change keeps most of the gain on big diagrams, but not on the rest.**
  - It reaches 30 and 39 times today above 300 crossings, where uniform rotations with the same
    rule reach 39 and 48.
  - It gains nothing at 30–100 crossings and loses 13% below 30 at depths 1–8 (interval clear of
    1). The uniform version gains 38% at 30–100.
- **Uniform rotations with S = 1/√n beat it by 13–39% in every band.** The one exception is box
  L = 52 at depth 0, a tie.
- **So the change the evidence supports has two parts:** uniform view directions and `scaling` =
  1/√n per diagram.
  - Neither part works alone. Uniform rotations at S = 1 are about 5 times worse than today
    on big diagrams (the two earlier sweeps). The size rule with today's sampler gives up the
    gains below 300 crossings.
  - Both parts are in Henrik's `src/`, and no default changes until the study is done.
- **Why (likely, not measured directly):**
  - Today's sampler puts 9% of its view directions within 10° of vertical, and 29% within 30°.
    Uniform rotations put 1.5% and 13% there (200,000 simulated draws of `RandomRotation`).
  - Squashing z by S tilts every view toward vertical: the tangent of the tilt is multiplied
    by S. A view from straight above reproduces the stuck diagram.
  - At S = 1 that extra weight near vertical is what lets today's sampler beat uniform
    rotations. Under a small S it is wasted.
- **The exponent may be too shallow between 300 and 3,000 crossings.**
  - At depths 1–8, fixed S = 0.01 beats 1/√n there (S ≈ 0.027 at 1,400 crossings) by 1.28
    [1.22, 1.37].
  - They tie above 3,000, and 0.01 is slightly worse at depth 0 (0.97).
  - The steeper rules `size` 3:0.7 and 10:0.85 belong in the cluster run.
- **The large bands are still thin.**
  - All six source knots with stuck diagrams over 300 crossings gain at least 2.8 times under
    both 1/√n settings, so the direction is firm.
  - The size of the gain is not. With three source knots, the knot-level interval above 3,000
    reaches 1,000.

**Next (proposed):**
1. **The cluster run,** with `--shared-embeddings`. Specs: today; uniform rotations with `size`
   1:0.5, 3:0.7 and 10:0.85; `acg` 0.01; and `reaprsize` 1:0.5. It needs JHC's OK. Planned in
   the next section: it needs new source knots, not just the pilot's stuck diagrams.
2. **End-to-end.** Stage C: the whole of Simplify, uniform rotations with the size rule
   against today's defaults.

### The view-direction cluster run (2026-12-13 to 14: jobs 51030473–6)

**Why new knots.** The laptop sweep above already covered every pilot stuck diagram with 30 or
more crossings at n = 410,000 (4 relabelings × 12 embeddings × 25 rotations), and all 15 at box
L = 52 (1 × 4 × 10). Rerunning them on the cluster would narrow the per-diagram intervals but not
the source-knot ones, which is where the large bands are weak: three knots each. The pilot also
has a hole in the box sizes. L = 16 leaves at most 170 stuck crossings and L = 52 leaves 13k–39k,
so above 300 crossings the bands confound size with family.

**The run** (`study_plan.py --scale views`, new corpus under `$STUDY_OUT/corpus_views/`, seeds
10001 and up, so the pilot's corpus is untouched):

| corpus | new source knots | stuck crossings | note |
|---|---|---|---|
| box L = 16 | 30 | ≤ 170 | |
| box L = 24 | 20 | 500–950 (laptop, 2 knots) | new size |
| box L = 36 | 12 | 2.9k–6.6k (laptop, 2 knots) | new size |
| box L = 52 | 12 | 13k–39k | one task per sample |
| equilateral n = 6,200 | 30 | ≤ 140 | |
| equilateral n = 410,000 | 12 | 29–3.2k, ~25 summands of 30+ per knot and depth | |
| pilot stuck corpora (L = 16, 52; n = 6,200, 410,000) | 3–10 each | as above | trials only |

1. **Generate** (6 tasks): as the pilot. n = 410,000 is the slow one, about 11 minutes a sample,
   so about 2.2 hours for this phase.
2. **Stuck corpora** (74 tasks): one Simplify run per sample and depth, `--relabelings 1
   --warmups 0 --fingerprint`: depth 0 (Reapr off), then Reapr budgets of 1, 2, 4 and 8
   embeddings. L = 52 runs took 11–27 minutes each in the pilot, so each L = 52 sample gets its
   own tasks. L = 36 took 30–100 s at depth 8 on the laptop.
3. **Paired trials** (85 tasks, plus 30 on the pilot corpora that can start at once):
   `simplify_study reapr --shared-embeddings --fingerprint`, 4 relabelings × 12 embeddings ×
   25 rotations, the six specs above (`configs/views.txt`). One task per depth, and per sample at
   L = 52.
4. **Report:** `test/cluster/views_report.py`, the laptop analysis made path-agnostic. It takes
   each diagram's source knot from its path, so the pilot's knots and the new ones stay apart,
   and exits 1 on any fingerprint disagreement or failed task. On the laptop sweep's L = 16 and
   n = 6,200 output it gives the same rates and ratios as `analyze_crn2.py`.

**Cost (estimated from the pilot and the laptop):**
- About 16 CPU-hours for the stuck corpora, nearly all at L = 52.
- About 95 for the paired trials. Of that, about 90 is the 75 L = 52 diagrams, at roughly 90 s
  per embedding for all six specs (36 s on the laptop for eight specs with 10 rotations).
- Wall clock about 5–7 hours if the queue runs some 100 single-core tasks at once.
- Memory: under 1 GB per task in the pilot's Stage A at L = 52. The request stays at 16 GB, as
  in the pilot.

**What was done (2026-12-13, with JHC's OK):**
1. `simplify-study` pushed at 19f4b624. On sapelo2, `~/simplify-study/Knoodle` was updated to it,
   with the local Tensors patch dropped: the pinned Tensors (8224f7c, "Removed memory leak by
   fine-grained RAII design") frees the old UMFPACK numeric object first. The cluster has no
   GitHub SSH key and the submodule URLs are `git@github.com:`, so the fetch and the submodule
   update ran with `git -c url.https://github.com/.insteadOf=git@github.com:`. The pilot's
   binaries are kept as `$STUDY_OUT/bin_pilotB_5bd07cb4`.
2. Built on a Milan node (`study.sh build`, UMFPACK=1; VERSIONS: `v1.2.1-61-g19f4b624`, clean),
   with `~/.config/knoodle/cluster-views.conf`: `STUDY_TIME=12:00:00`, `STUDY_MEM=16G`,
   `EXCLUSIVE=0`.
3. `--scale views-smoke` through `study.sh submit` (jobs 51030266, 51030267, 51030269): 53 of 53
   tasks exited 0; 131,955 fingerprinted projections, 0 disagreements.
4. The full run, from `$STUDY_OUT/plan_views/`: `views_generate` 51030473 (6 tasks),
   `views_stuck` 51030474 (74, after generate), `views_paired` 51030475 (85, after stuck) and
   `views_paired_pilot` 51030476 (30, at once). Report: `python3 test/cluster/views_report.py
   $STUDY_OUT/plan_views/configs/views.txt $STUDY_OUT/views_paired $STUDY_OUT/views_paired_pilot`.

**How it ran (2026-12-14).**
- All 195 tasks exited 0. 9,548 stuck diagrams; 60,699,918 fingerprinted projections, 0
  disagreements. The report is `$STUDY_OUT/views_report.txt`.
- 9.2 hours from submission to the last task (estimated 5–7), and 138 CPU-hours (estimated about
  113). Peak memory 483 MB.
- The long poles ran one after another: generating n = 410,000 (about 2 h 15 min), the stuck
  task for L = 52 sample 8 (2 h 35 min), then the n = 410,000 depth-8 paired task (4 h 31 min),
  which holds all 1,393 stuck diagrams of the 12 knots. A rerun should split n = 410,000 paired
  tasks by sample.
- Stuck sizes at depths 1–8 (medians): L = 24, 536–567; L = 36, 2.8k–3.3k; L = 52, 15k–18k;
  n = 410,000 and n = 6,200, 17 and 21, up to 1,479 and 212. The two new box sizes fill the
  hole: above 300 crossings the bands now have 43 and 25 source knots, against 3 and 3 on the
  laptop.

**Depths 1–8, by stuck size, all corpora pooled** (rate as a multiple of today's; 95% interval
by source knot; all uniform rotations except the last column):

| crossings (stuck diagrams; source knots) | S = 1/√n | S = 3·n^−0.7 | S = 10·n^−0.85 | S = 0.01 | today's sampler, S = 1/√n |
|---|---|---|---|---|---|
| < 30 (5,455; 46) | 1.00 [0.91, 1.08] | 1.02 [0.97, 1.08] | 1.13 [1.07, 1.19] | 0.18 | 0.79 [0.70, 0.88] |
| 30–100 (1,390; 47) | 1.23 [1.11, 1.35] | 1.26 [1.16, 1.35] | 1.25 [1.18, 1.31] | 0.51 | 0.92 [0.84, 1.00] |
| 100–300 (396; 47) | 3.18 [2.83, 3.50] | 3.10 [2.76, 3.40] | 2.75 [2.46, 3.03] | 2.66 | 2.33 [2.09, 2.55] |
| 300–3,000 (191; 43) | 31 [23, 38] | 36 [26, 45] | 33 [24, 42] | 39 [30, 49] | 26 [19, 33] |
| ≥ 3,000 (82; 25) | 21 [18, 27] | 23 [19, 28] | 23 [19, 28] | 21 [17, 25] | 21 [18, 25] |

**Depth 0, same columns:**

| crossings (stuck diagrams; source knots) | S = 1/√n | S = 3·n^−0.7 | S = 10·n^−0.85 | S = 0.01 | today's sampler, S = 1/√n |
|---|---|---|---|---|---|
| < 30 (1,478; 49) | 1.12 | 1.10 | 1.07 | 0.53 | 1.03 |
| 30–100 (373; 42) | 1.18 | 1.19 | 1.16 | 0.63 | 0.97 |
| 100–300 (113; 53) | 1.65 | 1.67 | 1.63 | 0.96 | 1.31 |
| 300–3,000 (42; 31) | 1.79 | 1.76 | 1.79 | 1.40 | 1.47 |
| ≥ 3,000 (28; 28) | 1.22 [1.14, 1.33] | 1.06 [0.98, 1.15] | 1.00 [0.93, 1.10] | 1.28 [1.19, 1.38] | 1.10 [1.02, 1.21] |

The three size rules' intervals at depth 0 are all above 1 except the two at ≥ 3,000 that reach
below it.

**What it shows.**
- **The laptop's findings hold on new knots.** Uniform rotations with a size rule beat today in
  every band. The exception is below 30 crossings at depths 1–8, where they tie or gain up to
  13%: today makes progress in 775 of 261,840 embeddings there, so those diagrams are probably
  close to minimal.
- **The big-diagram gain is now measured, and it is smaller than the laptop's three knots
  suggested:** 21–23 times today above 3,000 crossings (interval 18–28), against 39–48 on the
  laptop. Between 300 and 3,000 it is 31–36 times.
- **Both parts of the change are still needed.** Uniform rotations with 1/√n beat today's
  sampler with 1/√n by 3–36% in every band (ratios of the table's columns; no interval of their
  own). Today's sampler with 1/√n loses to today below 100 crossings at depths 1–8 (0.79 and
  0.92).
- **A fixed scale is wrong.** S = 0.01 loses to today below 100 crossings (0.18–0.63). It wins
  only between 300 and 3,000 at depths 1–8 (39) and on the largest depth-0 diagrams (1.28).
- **Among the size rules, 3·n^−0.7 is the most robust.** The three are within 15% of each other
  in most bands. Over every corpus-and-depth row and pooled band where today made progress in at
  least 100 embeddings, as a fraction of the best of the three:
  - 3·n^−0.7 never falls below 0.87, at depth 0 above 3,000 crossings (box L = 52).
  - 1/√n falls to 0.71–0.79 at L = 36 depths 4 and 8 and L = 52 depth 8, and to 0.86 in the
    pooled 300–3,000 band. Its exponent is too shallow there, as the laptop suggested.
  - 10·n^−0.85 falls to 0.81–0.86 in at least seven places, among them L = 24 depths 2 and 4, depth 0
    above 3,000, and the pooled 100–300 band at depths 1–8.
  - 3·n^−0.7 gives S ≈ 0.47 at 14 crossings, 0.11 at 113, 0.019 at 1,400 and 0.0036 at 15,000.
- **Depth 0 again prefers larger tilts on huge diagrams.** A diagram fresh out of the first round
  takes larger tilts than a stuck one of half its size. A rule in n alone can't fit both. Using
  3·n^−0.7 costs up to 13% there.
- **One pilot corpus has nothing left to remove.** At n = 6,200 depths 4 and 8, no spec made
  progress in any of 864 embeddings (18 diagrams of 8–122 crossings). They are probably minimal.
  The new n = 6,200 corpus at those depths made a little progress (10 and 13 of 3,072 embeddings
  for today).

**Next (proposed):**
1. **End-to-end.** Stage C: the whole of Simplify with uniform rotations and S = 3·n^−0.7 (1/√n
   alongside), against today's defaults. This run measured only the re-embedding step on stuck
   diagrams; Stage C measures what a user sees.
2. **The deck for Henrik** needs these numbers. Any note to him must pair uniform rotations with
   the size rule: neither part works alone. Done 2026-12-14 (next section).

### The two samplers as distributions of tilt (2026-12-14)

Written for the deck for Henrik, where JHC asked for a clean statement of how the proposed sampler
differs from today's. `test/cluster/view_tilt_laws.py` computes every number here by exact
integration (no simulation), and `test/cluster/view_tilt_figs.py` draws the deck's two figures.

**What a retry chooses.**
- Rotating an embedding by R and projecting to the xy-plane views it along v = R⁻¹e_z. The rest
  of R spins the picture in its plane and doesn't change the diagram. So a rotation sampler
  matters only through its law on the view axis.
- Both samplers are unchanged by rotations about the vertical, and the axis is unoriented. So each
  is described by one law: the tilt θ of the axis from vertical, in [0°, 90°].
- Heights scaled by S (`scaling`, or `z_grid_size`) turn a view at tilt θ into one at tilt θ′ with
  tan θ′ = S tan θ. On a log tan θ axis that is a shift by log S, so S moves a tilt law without
  changing its shape.
- θ = 0 gives back the stuck diagram, so tilt acts like a step size.

**Today's sampler** (`Reapr::RandomRotation`: a uniform axis u, an angle α uniform on [0, π],
S = 1). The view axis has cos γ = 1 − (1 − u_z²)(1 − cos α), and θ = arccos |cos γ|.

**Uniform rotations** have angle density (1 − cos α)/π, and their view axis is uniform on the
sphere: cos θ is uniform on [0, 1]. With heights scaled by S, P(θ ≤ φ) = 1 − 1/√(1 + tan²φ/S²),
the angular central Gaussian with covariance diag(1, 1, S⁻²). Its median is arctan(√3 S).

| S = 1 | P(θ < 1°) | P(θ < 10°) | P(θ < 45°) | tilt at 10%, 25%, 50%, 75%, 90% | tan θ, 90% over 10% |
|---|---|---|---|---|---|
| today's sampler | 0.88% | 9.1% | 46% | 11°, 26°, 49°, 70°, 82° | 36 |
| uniform rotations | 0.02% | 1.5% | 29% | 26°, 41°, 60°, 76°, 84° | 20.5 |

**The difference has two parts.**
- **Where the tilts sit.** Today's law is the same for every diagram: median 49°. The proposed one,
  uniform rotations with S = 3·n^−0.7, slides toward vertical as n grows: median 46° at 10
  crossings, 12° at 100, 2.4° at 1,000, 0.47° at 10,000. This is most of the measured gain (21–36
  times today above 300 crossings, at depths 1–8).
- **How spread out they are.** Today's law is wider: its middle 80% spans a factor of 36 in
  tan θ, against 20.5. With the same S it also sits lower. At n = 1,000 (S = 0.024) today's
  rotations have median 1.5° and 10th percentile 0.26°, against 2.4° and 0.66° for uniform; views
  that close to vertical barely change the diagram. Spreading the draws over more step sizes
  plausibly explains why uniform rotations beat today's sampler at the same 1/√n by 3–36%, much
  as spreading S itself cost the `sizemix` mixture 20–37% against its centre. That cause is not
  measured directly.

**The deck** (a private claude.ai artifact, 2026-12-14) has six slides: the pilot's pipeline, the
pass phase, "A Reapr retry is a random view direction" (the height-scaling sketch), "Two samplers
of view directions" (both tilt laws on a log tan θ axis), the depths 1–8 table above, and
Stage C with three questions for Henrik: whether the angle uniform on [0, π] was deliberate,
whether he would take uniform rotations with `scaling` = 3·n^−0.7 if Stage C agrees, and whether
Height is still supported.

### Fixed z spacing (2026-12-14: jobs 51054788–91)

**Why.**
- Henrik prefers "uniform rotations on a fixed z grid" to a power law in n (JHC, 2026-12-14).
  The first is a rule anyone can state; the second keeps a fudge factor even if it fits better.
- Henrik treats the non-uniform `RandomRotation` as a bug: his next push makes it uniform
  (Haar), and he will not go back. So this run does not test today's sampler.
- **Caution for that push.** The laptop sweeps found uniform rotations at `scaling` = 1 at
  0.04–0.21 times today's rate above 300 crossings. The Haar fix alone slows Reapr on big
  diagrams until the z spacing changes too.

**Where 3·n^−0.7 comes from (laptop, 2026-12-14).**
- Reapr puts each arc at z = `scaling` · min(w, h) / (L_max − L_min) · level
  (`src/Reapr/Embedding.hpp`, `Embedding_VertexCoordinates`). So at height scale S, adjacent
  levels are S · min(W, H) / (level range) grid cells apart, W and H in OrthoDraw grid cells.
- Measured on every local stuck diagram (592 diagrams, 8–39,043 crossings, 3 embeddings each)
  at the views run's settings (Length_MCF compaction, `randomize_bends` 2, random virtual
  edges, TV levels), and again with `randomize_bends` 0:
  - **The layout is not compact:** min(W, H) ≈ 1.56 n^0.90 grid cells, about 0.6–1.25 n. It
    has about 3.3 n bends, each on its own grid line. With bends 0, ≈ 1.05 n^0.77: 3–7 times
    smaller.
  - **Levels grow slowly:** the level range is ≈ 1.65 n^0.27: 3 at about 10 crossings, 6 at
    120, 12 at 1,500 and 16–23 at 13k–39k. Every integer level in the range is used (all
    4,110 embeddings), and a typical crossing's two strands are one level apart. Bends do not
    change the levels.
- **So 3·n^−0.7 is a fixed spacing in disguise.** range / min(W, H) ≈ n^−0.63 to n^−0.68,
  and 3·n^−0.7 holds adjacent levels 1.7–2.6 grid cells apart in every size band: about
  `z_grid_size` = 40. A view tilted by θ slides a strand past the one a level below by
  (gap) · tan θ cells, so every neighbouring pair moves a few cells: a local rearrangement
  everywhere. Today's `scaling` = 1 slides them hundreds of cells on big diagrams.

| crossings (median) | ~10 | ~50 | ~120 | ~350 | ~1,500 | ~16,000 |
|---|---|---|---|---|---|---|
| gap, `scaling` 1 | 5 | 11 | 21 | 34 | 98 | 610 |
| gap, 3·n^−0.7 | 2.6 | 2.1 | 2.1 | 1.7 | 1.7 | 2.0 |
| gap, 1/√n | 1.4 | 1.5 | 1.8 | 1.8 | 2.5 | 4.7 |
| gap, 3·n^−0.7 with bends 0 | 1.2 | 0.85 | 0.73 | 0.66 | 0.55 | 0.30 |

- The last row: the size rule does not carry over between bend settings, while a fixed spacing
  does. Measured with a scratch program (Reapr's public `Levels` and OrthoDraw's `Width` and
  `Height`); the run below records the same shape for every embedding.

**Design.**
- `simplify_study reapr --shared-embeddings`, as in the views run: 4 relabelings × 12
  embeddings × 25 rotations, every projection fingerprinted, on the views run's stuck
  corpora and the pilot's (115 tasks per group).
- Two groups of shared embeddings, `randomize_bends` 2 and 0. Each has:
  - `size_3_0.7`: uniform directions with the views run's best rule. The bends-2 one is the
    report's baseline, which the views run already measured against today's sampler.
  - `zgrid_G` for G = 0.5, 1, 1.5, 2, 3, 4, 6 and 8: uniform directions with adjacent levels G
    grid cells apart, the same diagrams as Reapr's `z_grid_size` = 20 G. 6 and 8 were added
    after the smoke, where the rate on 11–21-crossing diagrams still rose at G = 4.
- New harness pieces:
  - `directions=zgrid:G`: S = G × grid / (the embedding's level spacing), not capped at 1;
  - reapr-mode columns `len_cells`, `width_cells` and `level_range`;
  - `views_report.py --baseline`, and its closing l : w : h table by size and bend group;
  - `study_plan.py --scale zgrid|zgrid-smoke`.
- The embedding's shape needs no arm of its own: every integer level is used, so at spacing G
  its height is G × (level range), and l : w : h = l : w : G·range.

**Checks.**
- Equivalence mode, `--zgrids 0.5,1,1.5,2,3,4`, on 18 stuck diagrams of 8–36,004 crossings:
  x and y identical and z within 3·10⁻¹⁶ of Reapr's own `z_grid_size` = 20 G embedding, and all
  1,440 projections the same diagram (long MacLeod code) both ways.
- Smoke (`--scale zgrid-smoke`, the views-smoke corpora: 20 stuck diagrams of 11–74 crossings,
  G up to 4): 50 of 50 tasks exit 0, 282,003 fingerprinted projections, 0 mismatches; the
  report runs with `--baseline size_3_0.7` and prints the l : w : h table.

**Cost.** The views run's 115 paired tasks took 109 CPU-hours: today's sampler 59, each uniform
arm 1.2–1.8 of rotations, embeddings 15 and fingerprints about 27. Without today's sampler, 9
uniform arms in each of 2 groups (230 tasks) should take about 120–180 CPU-hours, the longest
task well under the views run's 4.5 hours.

**Running it.** Committed and pushed as 1f77419f; built on sapelo2 as v1.2.1-64-g1f77419f in
`$STUDY_OUT/bin` (the views run's binaries kept in `bin_views_19f4b624`); plan
`$STUDY_OUT/plan_zgrid`, conf `cluster-views.conf` (12 h, 16 GB, not exclusive). Submitted
2026-12-14: `zgrid_b2` 51054788 (85 tasks), `zgrid_b2_pilot` 51054789 (30), `zgrid_b0` 51054790
(85) and `zgrid_b0_pilot` 51054791 (30). All 230 tasks' inputs exist: 7,771 views-run and 1,777
pilot stuck diagrams per group. Report:
`python3 test/cluster/views_report.py --baseline size_3_0.7 $STUDY_OUT/plan_zgrid/configs/zgrid_all.txt $STUDY_OUT/zgrid_b2 $STUDY_OUT/zgrid_b2_pilot $STUDY_OUT/zgrid_b0 $STUDY_OUT/zgrid_b0_pilot`.

**What it decides.** The spacing G for each bend setting, and whether 1, 2 and 3 grid cells
differ; what the fixed spacing gives up against the size rule; and l : w : h by size. Stage C
then runs the whole Simplify with Henrik's uniform sampler and the chosen `z_grid_size`. The
study branch's Rattle patch (uniform rotations and the size rule, with a per-call log) is set
aside in a git stash.

**Results (2026-12-14).**
- All 230 tasks exit 0: 85.8 CPU-hours, 5.1 hours of wall time, the longest task 4.9 hours. They
  cover the views run's 9,548 stuck diagrams, with 179,871,281 projections fingerprinted and 0
  mismatches. The report ran on the laptop from copies of the task files (8.6 minutes; a
  preliminary run took 24 minutes on the sapelo2 login node, too much for a login node). It is
  saved as `$STUDY_OUT/zgrid_report.txt`.
- **With bends 2, `z_grid_size` = 40 (G = 2) is the size rule.** It is 0.98–1.03 times
  `size_3_0.7` in all ten bands (geometric mean 1.004). G = 1 loses 3–14% in seven bands and
  gains 4–10% in the other three (100–3,000 crossings at depths 1–8, under 30 at depth 0). G = 3
  loses 13–14% at 100–3,000 crossings, depths 1–8.
- **Bends 0 is faster at every size, and its best spacing is one grid cell.** Rates as multiples
  of `size_3_0.7` with bends 2, on the same stuck diagrams (not the same embeddings):

| arm | 1–8: < 30 | 30–100 | 100–300 | 300–3k | ≥ 3k | 0: < 30 | 30–100 | 100–300 | 300–3k | ≥ 3k |
|---|---|---|---|---|---|---|---|---|---|---|
| diagrams (source knots) | 5,455 (46) | 1,390 (47) | 396 (47) | 191 (43) | 82 (25) | 1,478 (49) | 373 (42) | 113 (53) | 42 (31) | 28 (28) |
| G = 1, bends 2 | 0.91 | 0.92 | 1.10 | 1.09 | 0.94 | 1.04 | 0.97 | 0.93 | 0.86 | 0.91 |
| G = 2, bends 2 | 1.00 | 1.01 | 0.98 | 1.03 | 0.99 | 1.02 | 1.01 | 1.00 | 0.98 | 1.02 |
| G = 3, bends 2 | 1.04 | 1.02 | 0.87 | 0.86 | 0.98 | 1.00 | 0.99 | 1.00 | 1.03 | 1.09 |
| size rule, bends 0 | 1.52 | 1.45 | 1.52 | 1.66 | 1.79 | 1.12 | 1.05 | 1.26 | 1.53 | 1.36 |
| G = 0.5, bends 0 | 1.26 | 1.30 | 1.50 | 1.68 | 2.10 | 1.13 | 0.99 | 1.15 | 1.57 | 1.85 |
| **G = 1, bends 0** | **1.50** | **1.50** | **1.45** | **1.61** | **2.44** | **1.14** | **1.07** | **1.33** | **1.80** | **2.27** |
| G = 1.5, bends 0 | 1.53 | 1.58 | 1.35 | 1.37 | 2.44 | 1.13 | 1.09 | 1.39 | 1.94 | 2.48 |
| G = 2, bends 0 | 1.62 | 1.57 | 1.22 | 1.13 | 2.34 | 1.12 | 1.09 | 1.35 | 1.95 | 2.61 |
| G = 3, bends 0 | 1.64 | 1.56 | 1.02 | 0.76 | 2.04 | 1.12 | 1.07 | 1.27 | 1.91 | 2.77 |

- G = 1 and 1.5 tie overall with bends 0 (geometric means 1.56 and 1.57). G = 1 wins on deeply
  stuck diagrams of 300–3,000 crossings: 1.61 [1.47, 1.76] against 1.37 [1.23, 1.51] (by source
  knot). It is also the simplest rule: `z_grid_size` = `x_grid_size` = 20. G = 1.5 gains up to 9%
  at depth 0 above 300 crossings, inside the intervals there (e.g. [1.60, 3.28] for G = 1 at
  ≥ 3,000).
- G above 2 helps mainly fresh big diagrams (depth 0, ≥ 3,000 crossings: 1.2 times the size rule
  at G = 8 with bends 2, 2.91 with bends 0) and the smallest stuck ones (up to 8%). It loses 3–5
  times on deeply stuck diagrams of 300–3,000 crossings (0.36 at G = 8 with bends 2, 0.20 with
  bends 0). A fresh diagram takes larger tilts, as the paired sweep found.
- **Where bends 0's gain comes from** (mean seconds, `simplify_study` timings): above 3,000
  crossings an embedding takes 7.05 s with bends 2 and 2.51 s with bends 0, while one arm's
  rotations take 0.17–0.33 s per embedding. So there the gain is OrthoDraw's cheaper layout.
  Below 300 crossings the embedding is 10–15% of the time, and bends 0 wins with cheaper
  projections (under 30 crossings, 0.08 ms per try against 0.10–0.11) and more successes.
- **Against the previous `RandomRotation`.** Henrik's PR #72 makes `RandomRotation` Haar-uniform,
  so "today's sampler" above is now the previous `RandomRotation`, and the uniform view
  directions are the new one. The views run measured `size_3_0.7` against the previous sampler
  on these same diagrams, so the ratios chain (each one paired within its run). The new
  `RandomRotation` with `z_grid_size` = 20 and bends 0 runs at 1.53, 1.89, 4.5, 57 and 55 times
  the previous rate at depths 1–8, and 1.25, 1.27, 2.2, 3.2 and 2.4 times at depth 0. With
  `z_grid_size` = 40 and bends 2: 1.02, 1.27, 3.0, 37 and 22 times, and 1.08–1.73 at depth 0.
- **Shape** (medians per embedding, grid cells). The level range goes from 3 at 14 crossings to
  5 at 43, 6 at 127, 8 at 532, 10 at 2,637 and 17 at 16,403; the long side is about 1.1 times
  the short one. l : w : h:

| crossings (median) | 14 | 43 | 127 | 532 | 2,637 | 3,509 | 16,403 |
|---|---|---|---|---|---|---|---|
| bends 2, G = 2 | 3 : 3 : 1 | 5 : 5 : 1 | 12 : 10 : 1 | 31 : 28 : 1 | 100 : 87 : 1 | 129 : 118 : 1 | 321 : 290 : 1 |
| bends 0, G = 1 | 3 : 3 : 1 | 4 : 4 : 1 | 9 : 8 : 1 | 17 : 15 : 1 | 44 : 40 : 1 | 48 : 44 : 1 | 99 : 91 : 1 |

- **For Henrik:** the new `RandomRotation` (his PR #72), `z_grid_size` = 20 (equal to
  `x_grid_size`) and `randomize_bends` = 0 as the new default (2 is the old one). All three are
  fixed settings; no rule depends on n. Our bends-0 arms kept `permute_randomQ` and
  `randomize_virtual_edgesQ` on (main's `Simplify_Args_T` defaults), so each Reapr embedding of a
  diagram was a different one.
- **What PR #72 sets (corrected 2026-12-14).** An earlier version of this note said PR #72 leaves
  Reapr at `randomize_bends` = 2. That is true only of Reapr's own `Settings_T` defaults
  (`permute_randomQ` true, `randomize_bends` 2, `randomize_virtual_edgesQ` true, `scaling` 1,
  `z_grid_size` 0), which PR #72 does not change. Simplify builds its Reapr from
  `Simplify_Args_T`, and PR #72 changes those defaults to `randomize_bends` = 0,
  `permute_randomQ` = false and `randomize_virtual_edgesQ` = false, keeping `scaling` = 1 and
  `z_grid_size` = 0; knoodlesimplify starts from them unless a flag overrides. With all three
  randomizations off, Simplify's Reapr should build the same embedding of a diagram on every
  trial, so only the rotations vary (expected, not yet checked). No arm of this study ran that
  combination, nor bends 0 at `scaling` = 1. The new `RandomRotation` at `scaling` = 1 and
  bends 2 runs at 0.16–0.21 times the previous one above 300 crossings (laptop sweep). Stage C
  (next section) leaves PR #72's own defaults out: Henrik already knows the z scaling has to
  be added.
- **Summary figure** (one slide, house style): `test/cluster/study_summary_fig.py
  zgrid_report.txt views_report.txt OUT.svg`. A copy is in `$STUDY_OUT/study_summary.png`.

### Stage C: solver × randomization (designed 2026-12-14; built and checked 2026-12-15)

**Why one more run.** Stage B measured the speed of one Reapr retry on stuck diagrams. It did not
measure three things:

1. **How runs end.** Rattle gives up after `embedding_trials` embeddings without progress, so final
   crossings and unknots recognised depend on the whole chain of retries, not on the rate of one.
2. **Reapr's share of the time.** The pass phase is unchanged, so 57 times faster retries is a much
   smaller gain wherever the passes take most of the time.
3. **The real code path.** The harness set the z spacing by rescaling an embedding built at
   `scaling` = 1 (the equivalence check shows this gives the same diagrams), and it ran the pass
   phase to the end after each rotation. Stage C sets `z_grid_size` in Simplify's own arguments.

Two settings are still open: the solver (PR #72 adds RelaxIV as an option) and randomization (PR #72
turns it off in `Simplify_Args_T`; see "What PR #72 sets" above).

**Fixed in every arm** (passed explicitly, as everywhere in the study): the new `RandomRotation`
(Haar-uniform, PR #72), `randomize_bends` = 0, `z_grid_size` = 20 (so `scaling` is ignored),
`layout` Orthogonal, `local_opt_level` 0, and knoodlesimplify level 6's trial counts
(`embedding_trials` = 25, `rotation_trials` = 25).

**The arms**, a 2×2 (JHC, 2026-12-14):

|  | randomization on | randomization off |
|---|---|---|
| **MCFSimplex** | C1 | C2 |
| **RelaxIV** | C3 | C4 |

- **Solver.** MCFSimplex: `bend_method` = Bends_MCF_Simplex, `compaction_method` =
  Length_MCF_Simplex, `energy` = TV_MCF_Simplex. RelaxIV: the three `_RelaxIV` keys. The plain
  keys (Bends_MCF, Length_MCF, TV) mean "the default solver", which is MCFSimplex in PR #72. The arms
  name the solver, so a later change of default cannot move them.
- **Randomization.** On: `permute_randomQ` and `randomize_virtual_edgesQ` true, as in every bends-0
  arm of Stage B. Off: both false, PR #72's new `Simplify_Args_T` defaults. With bends 0 and both off,
  Reapr should build the same embedding of a diagram on every trial (checked first, below), so
  Rattle's later embedding trials are more rotations of one embedding.
- C1 is Stage B's recommendation.
- **No arm for PR #72 as it merges** (`scaling` = 1, `z_grid_size` = 0). JHC: it is a straw man;
  Henrik already knows the z scaling has to be added.

**Does randomization help? What Stage B's data says.** Every embedding in Stage B was a fresh one,
built from a randomly relabeled diagram. So the fixed-spacing run can compare two ways of spending 12
more rotations once an embedding has failed its first 12: (A) keep rotating it, or (B) take the next
fresh embedding of the same diagram and relabeling. At `z_grid_size` = 20 and bends 0:

| stuck diagrams | cases | A: same embedding, rotations 13–24 | B: fresh embedding, rotations 1–12 | B / A |
|---|---|---|---|---|
| depths 1–8, under 100 crossings | 299,149 | 0.003 | 0.004 | 1.2 |
| depths 1–8, 100–3,000 | 16,335 | 0.110 | 0.126 | 1.1 |
| depth 0, under 100 | 44,978 | 0.038 | 0.044 | 1.2 |
| depth 0, 100–3,000 | 90 | 0.48 | 0.58 | 1.2 |

At `z_grid_size` = 40 and bends 2, B / A is 1.2–1.3; with a window of 6 rotations, 1.0–1.1. Above
3,000 crossings there are almost no cases (7 at depths 1–8), because nearly every embedding makes
progress early. So within 25 rotations a fresh embedding is only 10–30% better than more rotations
of a failed one, and most of the variety is in the rotation. Not observed: rotations beyond 25 of one
embedding, which is what a stuck diagram gets in later trials with randomization off. If a failed
embedding's chances keep falling, the loss compounds and shows in how runs end.
`test/cluster/fresh_vs_more.py RUN_DIR[,RUN_DIR...] CONFIG K` computes the table from a run's task files.

**Does the solver lose ground? (JHC's concern.)** RelaxIV solves faster than MCFSimplex, and its
solution is optimal too, but not the same optimum. With bends 0 the bend costs are not randomized, so
the solver breaks the ties among optimal layouts. With randomization on, the relabeling changes the
input on every trial and spreads those tie-breaks out. With it off, the solver's one choice is the
only embedding a diagram ever gets. So the cell to watch is C4, and the interaction: the solver
effect with randomization off against the solver effect with it on. Randomization off may also make
embeddings cheaper: Rattle's comments say some OrthoDraw work can be cached when `permute_randomQ`
is false.

**Two layers.**

1. **Retries** (`simplify_study reapr`, the 9,548 stuck diagrams of the fixed-spacing run, every
   depth). For each arm, report the parts as well as the rate:
   - seconds per embedding;
   - the chance that an embedding (with its 25 rotations) makes progress;
   - crossings removed per success;
   - crossings removed per second.

   Embeddings cannot be shared across arms, since the solver and the randomization change the
   embedding. So arms are paired by diagram, relabeling and seeds instead (common random numbers for
   the rotations). Embeddings run in sequence, and the report reads them as Rattle would: in order,
   stopping at the first that makes progress. With `--embeddings 8`, the randomization-off arms
   then show up to 200 rotations of one embedding: report the chance of progress by rotation
   number.
2. **End to end** (`simplify_study time`, whole knots). Fresh samples with new seeds, every family
   and size of section 2, three relabelings each. For each arm:
   - wall time (the harness times the whole of Simplify; Reapr's own cost comes from the retries
     layer);
   - final crossings and summands;
   - unknots recognised;
   - diagrams left stuck;
   - peak memory.

   Fingerprint every output (section 4).

**Built (2026-12-14/15).**

- PR #72's branch `ortho_draw_layout3` is merged into `simplify-study` (96d623fb). Its Tensors pin
  already contains the leak fix this branch had pinned. Nothing here goes to `main`.
- The harness takes `bend_method` (Bends_MCF, Bends_MCF_Simplex, Bends_MCF_RelaxIV, Bends_CLP),
  `layout`, and the new `energy` (TV_MCF_Simplex, TV_MCF_RelaxIV) and `compaction_method`
  (Length_MCF_Simplex, Length_MCF_RelaxIV) names. Its Reapr now gets `bend_method` and `layout` as
  Simplify's does; before, it would have dropped them.
- `simplify_study embed-check` embeds a diagram several times with one Reapr, as Rattle does, and
  hashes each embedding's coordinates.
- `study_plan.py --scale stagec` writes the run. The arms are `rand_simplex` (C1), `fixed_simplex`
  (C2), `rand_relaxiv` (C3) and `fixed_relaxiv` (C4), in `configs/stagec.txt`. Every arm sets every
  key that differs between arms or that PR #72 changed in `Simplify_Args_T`.

**Checks (laptop, 2026-12-15).** `embed-check` on six stuck diagrams of 61 to 15,383 crossings,
three embeddings each:

- With both randomizations off, all three embeddings of every diagram were identical, under both
  solvers. With them on, all three differed.
- Bends_MCF, Length_MCF and TV gave the same embeddings as the `_Simplex` names: the plain names are
  MCFSimplex. Switching any one of the three solves to RelaxIV changed the embedding of every
  diagram, so each key reaches its solver.
- Seconds per embedding at 13–15k crossings: 0.38–0.51 with MCFSimplex, 0.06–0.08 with RelaxIV for
  all three. Nearly all of the saving is in the levels (TV_MCF_RelaxIV alone: 0.06–0.08); RelaxIV
  for the bends or the compaction alone saves nothing measurable.

The smoke plan (`--scale stagec-smoke`: 25 retry tasks on the views-smoke corpora, 5 generate and
6 end-to-end tasks, box, equilateral and PolyFold) ran on the laptop with every task exiting 0:
54,430 fingerprinted projections, 0 mismatches. In the retries, the 8 embeddings of each
relabeling had one shape (length, width, levels) in all 80 relabelings under the fixed arms, and
more than one in 75 and 76 of 80 under the random arms. In the end-to-end runs every arm and relabeling of each knot
gave the same fingerprint.

**Running it.** 180 retry tasks (140 on the views run's corpora, 40 on the pilot's; L52 and n410000
one task per sample and depth), 7 generate tasks and 40 end-to-end tasks (L36, L52 and n410000 one
per sample). The retries start at once; the end-to-end tasks wait for the fresh samples and get a
48-hour limit. The views run's L52 Simplify runs peaked at 504 MiB.

`test/cluster/stagec_report.py RUN_DIR...` reports both layers (it tells them apart by the task files'
headers). The retries finished on 2026-12-15 with every task exiting 0. Six end-to-end tasks (box L52
samples 2–6 and 11) were caught in a cluster-wide SLURM suspension that began at about 10:29Z. The
harness times runs by the wall clock, so the run each task was in the middle of carries the pause.
Those six runs are listed in `$STUDY_OUT/stagec_e2e/untimed_runs.tsv`. The report leaves those knot
and relabeling pairs out of every arm's timing and keeps them for outcomes and fingerprints.

**What it decides.** Which solver, and whether to randomize, go into the proposal to Henrik with the
new `RandomRotation`, bends 0 and `z_grid_size` = 20. The end-to-end numbers are the demo for merging
the new defaults. If randomization matters, a follow-up separates relabeling from virtual-edge
randomization. If RelaxIV loses ground, a follow-up switches the three solves one at a time.

### Stage D: randomization, timed fairly (designed 2026-12-15)

**Why one more run.** Stage C's two layers disagree about randomization.

- **Retries** (complete). With randomization off, crossings come off more slowly on stuck diagrams
  under 3,000 crossings: off/on is 0.86–0.94 with MCFSimplex and 0.82–0.91 with RelaxIV, and most
  intervals exclude 1. A repeated embedding helps less often once the first has failed (at
  300–3,000 crossings, the fourth embedding helps 7–9% of the time with randomization off and 20–21%
  with it on). Above 3,000 crossings randomization makes no difference: the first embedding always
  helps.
- **End to end** (120 complete knots of 126). With randomization off, Simplify takes 0.62 of the
  time with MCFSimplex and 0.73 with RelaxIV, and ends with 0.6% and 0.1% more crossings (more in
  122 runs and fewer in 71 of 360 with MCFSimplex; 109 and 82 with RelaxIV).

Three things in Stage C's end-to-end layer keep it from settling the question:

1. **Order.** Every process ran rand_simplex, rand_relaxiv, fixed_simplex and fixed_relaxiv in that
   order, so both randomized arms always ran before both fixed ones. The first run of a process is
   slow, and the per-sample tasks had no warm-up: at L36, rand_simplex's relabeling 0 took 1.44 times
   as long as its other two.
2. **Clock.** Wall time counts the SLURM suspension of 2026-12-15 and anything else that stalls a
   task.
3. **No breakdown.** Randomization reaches only Reapr, but the harness timed the whole of Simplify.
   The pass phase dilutes the comparison, and nothing says where a difference comes from.

"Randomization off gives up sooner" is not the explanation. Rattle tries all `embedding_trials` ×
`rotation_trials` projections of a diagram before it gives up on it, in every arm. One explanation
that fits is the cost of an embedding. Rattle compresses a diagram before embedding it when
`permute_randomQ` is off; with it on, Reapr embeds a randomly relabeled copy. The laptop's
`embed-check` follows Rattle's path, and at 13,000–15,000 crossings it took 20–40% longer per
embedding with randomization on (MCFSimplex 0.61–0.72 s against 0.49–0.52 s; RelaxIV 0.084–0.088 s
against 0.070–0.072 s; two diagrams, three embeddings each). Stage C's retries layer could not see
this, because its fixed arms embedded randomly relabeled diagrams too.

**Questions.**

1. With the order balanced and CPU time, what does randomization cost or gain end to end, under
   each solver?
2. Which setting carries the cost, and which the benefit: `permute_randomQ` or
   `randomize_virtual_edgesQ`?
3. How much of Simplify's time is the pass phase, which no arm changes, and how do the arms compare
   on the rest?
4. What does each setting cost per embedding, by size, as Rattle builds them?

**Arms.** Two solvers × four randomization settings = 8 arms, named `pPvV_SOLVER`: P is
`permute_randomQ`, V is `randomize_virtual_edgesQ`, and the solver is `simplex` or `relaxiv` (all
three solves, as in Stage C). p1v1 is Stage C's "rand" and p0v0 its "fixed". Everything else is as
in Stage C. The baseline is p0v0_simplex, which is what `main` does once PR #72 merges.

**End-to-end layer.** It uses Stage C's samples (`corpus_stagec/`, all seven corpora), seeds and
three relabelings, so every run has a twin in Stage C.

- **One process per knot and relabeling.** It first runs Simplify with Reapr off
  (`embedding_trials` = 0) twice: once untimed, as the warm-up, then timed (`pass_phase`). Then it
  runs the 8 arms in the order of one row of a Williams Latin square. Across a corpus, each arm runs
  equally often (±1) in each position, and directly after each other arm equally often.
- **What each run records:** CPU time (user + system, from `getrusage`) and wall time, its position,
  its own peak memory (Linux: VmHWM after a reset through `/proc/self/clear_refs`), and the node.
- **The report** (`test/cluster/staged_report.py`) gives:
  - CPU time against p0v0_simplex, with intervals by knot;
  - the same for the time after the pass phase (each run's total minus its process's
    `pass_phase`);
  - the effect of each setting within each solver;
  - final crossings, paired run by run;
  - a fit of log time on process + arm + position, which shows the position effect directly;
  - runs whose wall time exceeds their CPU time by more than 5% + 1 s, listed as stalled and left out
    of wall timing.
- **Checks.** OrthoDraw seeds its own generator from `std::random_device`, and at bends 0 only
  `randomize_virtual_edgesQ` uses it, so p0v0 and p1v0 are deterministic. p0v0 must reproduce Stage C's fixed arms' final crossings exactly, and every run's
  fingerprint must agree with the others of its knot. Each arm's time against its Stage C twin, by
  the twin's position, measures Stage C's order bias.

**Per-embedding layer.** `embed-check` (Rattle's path: compress, then Reapr) on the box stuck
diagrams of the views and pilot runs at L24, L36 and L52 (all five depths; 500 to 42,000
crossings). All 8 arms, 4 embeddings each, CPU and wall time per embedding. Arms run in one Williams
row per task, and the report leaves out each arm's first embedding.

**Cost.** About twice Stage C's end-to-end layer plus the pass phases: 90–100 CPU-hours. The longest
tasks (one L52 knot and relabeling, ten runs of Simplify) take 2–4 hours. The per-embedding layer
needs a few CPU-hours. Limits: 12 hours, 16 GB, shared Milan nodes (`cluster-views.conf`).

**Not covered.** There is no retries layer for the arms with one setting on. RelaxIV with a larger
retry budget (JHC's "loses ground" question) needs its own arms.

**What it decides.** Whether PR #72's defaults (both settings off) stand, or one or both go back on.
The end-to-end numbers also become the demo for merging the new defaults.

**Built (2026-12-15).**

- `simplify_study time` takes `--relabeling R`, `--order i,j,...` (the configurations by 0-based
  index), `--pass-phase` and `--no-header`. Every row now ends with `position`, `cpu_seconds`,
  `run_peak_rss_mib` and `host`. Without the new options it runs as before.
- `simplify_study embed-check` takes `--order` and `--no-header`, and reports `position` and
  `cpu_seconds`.
- `study_plan.py --scale staged|staged-smoke` writes `configs/staged.txt` (the 8 arms),
  `1_staged_e2e.tasks` (64 tasks: one per corpus for L16, L24, n6200 and PolyFold; one per knot for
  L36 and n410000; one per knot and relabeling for L52), `2_staged_embed.tasks` (20 tasks: one per
  corpus and depth) and SUBMIT. A process's Williams row is its number within its corpus, mod 8.
- `test/cluster/staged_report.py E2E_DIR [--embed DIR] [--stagec DIR]` is the report.

**Checks (laptop smoke, 2026-12-15).** `--scale staged-smoke` ran on stagec-smoke's samples and the
views-smoke stuck corpora: 21 tasks, all exiting 0.

- 30 processes of nine rows each, and no stray header lines.
- p0v0 reproduced Stage C's fixed arms exactly in all 30 runs under both solvers, and all runs of a
  knot agreed on the fingerprint.
- CPU time matched wall time, so Simplify runs on one thread.
- With p0v0, every diagram got the same embedding four times; with p1v0, p0v1 or p1v1, the
  embeddings differed.
- The report exits 0.

The laptop was busy, so the smoke's times mean nothing. Even after the warm-up, the first arm of a
process ran slower than the rest, which is why the order is balanced.

**Running it (needs JHC's OK).**

1. Stage C's six suspended tasks still run `$STUDY_OUT/bin/simplify_study`, and `study.sh build`
   copies over it, which Linux refuses for a running program. So first
   `mv $STUDY_OUT/bin $STUDY_OUT/bin_stagec_c7c9866d`, then pull and build.
2. `python3 test/cluster/study_plan.py --out $STUDY_OUT/plan_staged --scale staged`.
3. Submit both task files from `$STUDY_OUT/plan_staged/SUBMIT` with
   `KNOODLE_CLUSTER_CONF=~/.config/knoodle/cluster-views.conf`.

They do not wait for Stage C's six tasks: those read only their own samples. The report runs on the
laptop after an rsync, with `--stagec` pointed at Stage C's end-to-end run.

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
