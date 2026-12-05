# Test architecture: careful make + manifest

Status: BUILT, 2026-08-15. All eleven steps of §10 are done; this now
describes the suite as it is, not as it was planned. Measurements are real.

## Why

Three concrete failures motivate this, all found in the 2026-08-14/15 sweep:

1. **Stale binaries.** `test/Makefile` and `tools/Makefile` have no `-MMD -MP`.
   Prerequisites name `Knoodle.hpp` but not `src/`, so editing a library header
   leaves every test binary stale. This bit twice in one session:
   `local_moves_check` reported a pre-fix result after Henrik's fix was merged.
2. **Orphan targets.** `all` builds 2 of 23 test binaries. The other 21 are built
   only when someone names them. Consequence: `klut_identify_check` no longer
   compiles (`undeclared identifier 'ScopedUnlock'`) and nobody noticed, and
   `link_alex_probe` exits 1 with `3/5 links passed invariance`.
3. **A regression the suite could not see.** GitHub #33 (R_IIa half-applies on a
   locked diagram; `-s=3` silently returns a different knot) survived because the
   corpus never exercises the local tiers: `local_moves_check` reports that they
   changed the answer on **1 of 581** diagrams.

The design below is aimed at those three, in that order.

## 1. The manifest

One file, `test/manifest.tsv`, as the single source of truth. Columns:

    target  kind  needs  source  light-args  heavy-args  work  group

(`source`, `work` and `group` were added later; `work` is §7, `group` is §3a.)

* `kind` ∈ `test` | `tool` | `bench` | `script`. This distinction is the one the
  sweep proved we need: `reapr_corner_probe` requires a `FILE.tsv` argument (it
  is a tool), and `klut_bench` / `klut_bench_boost` are benchmarks. Mixing them
  with tests is why "just run everything" has never worked. `script` (added
  2026-08-15) covers Python tests, which compile to nothing but must still be
  listed -- `cli_stdin_check.py` sat outside the manifest entirely, which is
  precisely the orphan condition the manifest exists to prevent.
* `needs` ∈ `-` | `homfly` | `umfpack` | `homfly,umfpack` | `klut`. Drives both
  the link line and CI skips on platforms lacking a dependency.
* `light-args` / `heavy-args`: the argv for each tier. Empty means "no arguments".

Consumed by the Makefile (via `$(eval)`) and by `run_tests.py`. Two lints, run as
part of `make check`:

* a `test/*_check.cpp` with no manifest row fails;
* a manifest row with no source file fails.

That is what makes orphans structurally impossible rather than a matter of
remembering.

## 2. Makefile

1. **`DEPFLAGS = -MMD -MP` plus `-include $(wildcard build/*.d)`.** Already
   written and reviewed on `orthodecorate`; merge to `dev_prosector` and `main`.
   Fixes failure (1) outright and is independent of everything else here.
2. **Collapse 23 recipes into ~4 pattern rules**, keyed on `needs`. The sweep
   found the 23 recipes already reduce to 4 distinct shapes.
3. **`all:` builds every manifest binary** — tests, tools and benches alike.
   Fixes failure (2).
4. **`make check`** = `all` + light tier. **`make check-full`** = `all` + heavy tier.
   (Since 2026-11-12 `make check` builds `light`, which leaves out the tools
   and benches; see §3a.)
5. Keep the hand-rolled brew discovery. Library dependencies are brew's job; a
   test or tool that needs more elaborate provisioning than that is not a test or
   tool, it is a separate project that deserves its own repo.
6. `-j` is already safe (`| build` is order-only) and stays that way.

## 3. Tiers

Measured at defaults on 2026-08-15: **186 s total run time**, of which six tests
are 178 s and the other fifteen sum to 4.4 s.

The light tier **reduces** every test; it never skips one. Skipping is how the 21
orphans happened.

### Light (`make check`) — budget: build time + 30 s of run time

**BUILT 2026-08-15.** `make check` = `all` + `tools` + `lint` + `run_tier.py
--tier=light`. Measured over 27 runnable targets:

| | measured |
|---|---|
| **wall, 4 workers** | **15.0 s** |
| cpu across workers | 23.4 s |
| slowest: `embedding_check` | 15.0 s |
| next: `plantri_check --up-to-crossing=6` | 1.6 s |
| everything else (25 targets) | ≈ 7 s cpu |

`embedding_check` alone now sets the wall time, so more workers buy nothing until
that one test is reduced. The ~10 s `nearmiss_sphere` fixture is the lever if the
budget ever gets tight.

Two reductions were verified to still do real work rather than becoming no-ops:
the reduced `inflate_check` prints `1/1 trials passed` with HOMFLY preserved, and
the reduced `klut_check` prints `PASS: KLUT is consistent`.

`embedding_check` resists reduction: `--rotation-steps=6 --rotations=1` **exits
1**, because the rotation tier's trend statistic compares quarter-means and six
steps make the quarters too small to be meaningful. It therefore runs full in the
light tier at 15 s, half the budget. About 10 s of that is `nearmiss_sphere`;
regenerating it at K = 24 buys back ~7 s and keeps the f32 story intact, if the
polygon corpus needs the headroom.

`klut_bench`, `klut_bench_boost` and `reapr_corner_probe` are not tests and run in
neither tier. They are still built by `all`, so they cannot rot.

### Heavy (`make check-full`) — budget: hours are fine

**BUILT 2026-08-15**, measured at **242 s wall / 428 s cpu**, 27 passed. Heavy is
not merely "the defaults" -- the manifest's `heavy-args` column expands coverage:
`inflate_check --trials=5`, `link_inflate_check --trials=3`,
`plantri_check --up-to-crossing=7` (26 s on its own),
`embedding_check --coords=f64,f32,i32,i64 --rotations=8`.

Four minutes is comfortably short of the budget, so this has room to grow as the
corpus does.

It has grown: at the v1.1.0 release (2026-11-06) it was **39 passed in 761 s wall
/ 1012 s cpu** (about 14 minutes with the build). Nearly all of that is one test:
`inflate_check --trials=5` took 757 s (526 s in a run the same hour on another
checkout -- each trial inflates to ~100k crossings at random, so it is noisy).
Next were `link_inflate_check` (66 s), `klut_check` (61 s) and `plantri_check`
(38 s). Still well inside the budget, but `inflate_check` is where to look
first if the heavy tier ever needs to get faster.

## 3a. Build time: groups, `light` and `all` (2026-11-12)

By November the wait on a push was the **build**, not the tests. Measured on
`main`: the light tier ran for 24 s, and building what it ran took 477
CPU-seconds (68 s wall on ten cores, about 130 s on a CI runner). The stack is
header-only, so each of the 41 drivers recompiled all of it, and about 70% of
each compile was optimization (`local_moves_check`: 2.4 s to parse, 11.3 s at
`-O3`). A precompiled header saves only the parse, about 1 s per driver, and was
not adopted.

Three changes, none of which drops a test:

1. **Groups.** The manifest has an eighth column, `group`. Tests of one group
   are compiled as a single translation unit, `build/group_<name>`, generated by
   `test/gen_group.py`; the runner calls it as `build/group_<name> <test>
   <args>`. Each member sits in its own namespace, so file-scope names may
   repeat, and each still passes, fails and logs by itself. The header of
   `gen_group.py` says what cannot be grouped. All 35 compiled tests are
   grouped, one group per link shape.
2. **`make light` and `make all`.** `light` builds what the tiers run. `all`
   adds the `tool` and `bench` rows, which no tier runs. `make check` builds
   `light`; `make check-full` and CI outside pull requests build `all`, which
   is where the tools and benches are kept from rotting. `make standalone`
   builds every target as its own binary, as `all` used to.
3. **ccache**, used for the group compiles when it is installed. CI installs it
   on the host runners and keeps the cache between runs, keyed by CPU model
   because the build is `-march=native`. The tools are not cached: they get the
   commit hash through `-DGIT_VERSION`, so no two commits compile alike.

| build, from scratch | CPU | wall, ten cores |
|---|---|---|
| before: every target alone | 477 s | 68 s |
| `make light` | 79 s | 29 s |
| `make all` | 175 s | 36 s |

The cost: editing one test recompiles its group (23–30 s) rather than that test
(3–30 s). `make <test>` still builds one test alone for that. And a grouped test
can lean on a header that only a neighbour names; `make standalone` is the check.

CI also skips pushes and pull requests that touch only `docs/`.

### Run time (same day)

The light tier's run went from 19–24 s to about 12 s wall (4 workers, quiet
machine; 15–18 s with the machine busy). Three changes:

* **`cli_contract_check` and `lattice_input_check` run their test functions
  side by side** (`test/concurrent_checks.py`), with the output printed in the
  original order; it is byte-identical to a sequential run. About 190 of their
  launches are `knoodleidentify`, each 0.1 s of loading the 12- and 13-crossing
  tables, so the time was spent waiting on child processes. 11.8 → 6.3 s and
  9.7 → 3.2 s. A Python-to-C++ translation would not have helped.
* **`embedding_check --symmetry-images=6`** in the light tier: 6 of the 24 cube
  rotations per fixture, 13.5 → 7.5 s. The heavy tier still checks all 24. This
  one is a real reduction in what a push checks.
* **`key_roundtrip_probe --up-to-crossing=12`** in the light tier: 6 → 0.7 s.
  The 13-crossing table is 1.5 M of the 1.8 M keys; the heavy tier reads all.

Raising the runner from 4 workers to 8 was tried and measured: no gain, once
the scripts overlap their own launches. The default stays 4.

### Three tiers (same day)

`inflate_check --trials=5` was 428 s of the heavy tier's 442 s, which made the
heavy tier something to run once per release and never otherwise. It is now two:

| tier | make target | what | run time |
|---|---|---|---|
| light | `make check` | every test, reduced | about 12 s |
| full | `make check-full` | every test at full settings, `inflate_check` to 20k crossings (3 trials) | about 100 s |
| release | `make check-release` | the full tier, `inflate_check` to 50k crossings (5 trials) | about 2 min (see below) |

Cutting `inflate_check` to one trial was not enough: a single trial at the
default 100k target took 88, 140 and 266 s on three runs (the inflation
overshoots at random, and the last rounds are nearly all of the time). To 20k
crossings, three trials take about 20 s.

**2026-11-13: the Alexander check has a size cap.** The release tier then took
362 s one evening and 819 s the next morning, all of it `inflate_check`. Timing
the parts of a round showed why: the per-round Alexander check was two thirds
of a trial (1.3 s at 21k crossings, 12 s at 64k, 97 s at 141k, against 32 s for
the embedding in that last round). It now runs only on rounds of at most
`--alexander-max` crossings (default 25000; 0 means every round). A change of
knot type in a larger round is still caught, by the Alexander and HOMFLY
comparison on the diagram that Simplify recovers; what is lost is which round
did it, and a failure says to rerun with `--alexander-max=0`. Five trials at
100k took 272 s after the change. What remains is the embedding of the last
round or two (12 to 77 s per trial), and it is as random as before.

A second thing the timing showed: a run is NOT reproducible from `--seed`. Two
runs with the same seed gave different crossing counts from round 1. The
per-round reseeding of the Reapr engine does not cover every source of
randomness in an embed-and-reproject round. Not chased yet.

**Same day: the release target is 50k, not 100k.** With the Alexander cap in,
the release tier still took 513 s, 506 of it `inflate_check` (one trial: 291 s).
The time left is the embedding, and it depends on the size of the diagram being
EMBEDDED, roughly as its square: 0.75 s at 11k crossings, 12 s at 44k, 21 s at
55k, 77 s at 96k. So how far the last round overshoots the target costs nothing
(that diagram is only simplified, in 0.1 s); what costs is every round whose
input is just under the target, and a trial can have several, since a round can
shrink the diagram. A cap on round size would therefore save nothing, and the
target is the only lever. At `--target=50000` five trials took 57, 59 and 63 s
on three runs. The test's own default is still 100000.

The manifest has a `release-args` column; `=` means "as in the full tier",
which is every row but one. The `v*` tag gate now wants the **release** stamp.
Nothing requires the full tier: it is for before a merge to `main`, or after
touching the core.

### The tools and the version (same day)

Each tool used to be compiled with `-DGIT_VERSION=<git describe>`. That had two
costs. No two commits compiled alike, so nothing could be cached (41 s per CI
leg). And make compares dates, not flags, so locally a tool was NOT rebuilt
after a commit and went on reporting the old one.

The version now lives in `tools/knoodle_version.cpp`, compiled once per tool
into `tools/build/<tool>_version.o` and linked in. `tools/build/version.txt`
holds the version text and is rewritten only when it changes, which is what
triggers the recompile of that one small file and a relink. `knoodle_io.hpp`
reads the linked value under `KNOODLE_VERSION_LINKED` and the `GIT_VERSION`
macro otherwise, so other users of the header are unchanged. The tool compiles
go through ccache when it is installed. `devel/PolyFold` still takes the
version on its command line.

## 4. The random-polygon corpus (new)

This is the fix for failure (3). Hard unknots are *built* to resist local moves,
which is exactly why they do not exercise them. Random equilateral polygons of a
few hundred edges do.

* **Location** `test/polygons/`, alongside the existing `test/embeddings/`
  convention. **Extension `.crd`, not `.tsv`** — `.gitattributes` routes all
  `*.tsv` through Git LFS, and putting kilobyte text files in LFS is both wasteful
  and a CI checkout dependency we do not want.
* **Size** 10–20 polygons, mixed edge counts (roughly 8 × 60, 8 × 120, 4 × 240),
  coordinates at ~9 significant digits. About 100 KB total.
* **Generator** `test/polygons/make_polygons.cpp`, a one-off built by
  `make polygons` and not run by either tier. It uses
  `Sampler_T::RandomEquilateralLink`, the same sampler `klut_bench
  --polygon-edges` already drives, with a fixed seed recorded in each file's
  header. Checked in for provenance; the corpus itself is the artifact.
* **Expected answers.** Random 150-gons are mostly but not entirely unknots, so
  the corpus cannot assert "unknot". Each `.crd` gets an `.expect` recording the
  raw diagram's crossing count, its Alexander |det| fingerprint, and its HOMFLY
  when the simplified diagram is small enough to trust.
* **The test** `polygon_levels_check`: for every polygon, sweep
  `PDC_T::Simplify_Args_T` over `local_opt_level` ∈ {0, 1, 2, 4} crossed with the
  `rerouteQ` / `disconnectQ` / `compressQ` settings the `-s` presets select, and
  require every result to agree with the reference invariant. Alexander is the
  tripwire on large outputs (the pattern `inflate_check` already uses); HOMFLY is
  the oracle once the diagram is under the verifiable cap. This is precisely the
  shape that catches GH #33: level 0 and level 4 must return the same knot.

**Entirely in-process — no `knoodlesimplify` invocations.** This test is about
`PlanarDiagramComplex::Simplify`, and the CLI is a different contract with its own
suite (§5). Shelling out would confuse the two: a failure would not say whether
the library computed the wrong answer or the tool passed the wrong arguments.

## 5. Tool contract tests

A test suite for `knoodlesimplify` and a test suite for
`PlanarDiagramComplex::Simplify` are different things. The tool's contract is
narrow and has exactly three clauses:

1. parse input correctly,
2. be a faithful CLI for the library call,
3. write output correctly.

Nothing in that list is "compute the right knot". So the tool suite must never
deduce what call was made by inspecting the mathematics of the output — that
conflates the two contracts and makes every failure ambiguous.

### 5a. Flag wiring — `simplify_config_check`

The good news from the survey: clause 2 is already **two pure functions**.

    ParseArguments(argc, argv)  ->  std::optional<Config>
    BuildSimplifyArgs(config)   ->  PDC_T::Simplify_Args_T

`knoodlesimplify.cpp:656` then does `const PDC_T::Simplify_Args_T args =
BuildSimplifyArgs(config);` and passes it straight through. So the whole
argv → arguments path can be tested by **calling those two functions directly and
comparing structs field by field** — no intercept, no debug output to parse, and
crucially no second code path that could drift from the real one. A print-and-
compare debug mode would be strictly weaker: it tests the printer as much as the
wiring, and it can only check the fields somebody remembered to print.

What this buys that output-inspection cannot:

* every field of `Simplify_Args_T` asserted, including the ones the flag under
  test is *not* supposed to touch — the "`--local-opt-level=2` must not perturb
  `rerouteQ`" class of bug;
* the preset ladder (`-s=0..5`) asserted as a table, which is where
  `simplify-level-wiring` found levels 1/2/3 were silently no-ops;
* rejection paths asserted — `--local-opt-level=7` must yield `nullopt`, not a
  clamped value;
* flag-over-preset precedence asserted, which is the whole point of the
  `has_value()` cascade at lines 585–600.

**DONE 2026-08-15.** `Config`, `ParseArguments` and `BuildSimplifyArgs` extracted
to `tools/knoodlesimplify_config.hpp`; `test/simplify_config_check` has 129
checks. Verified behaviour-preserving against a pre-refactor binary: identical
on 147 diagram runs, 19 flag runs, and `--help`.

### 5a-bis. The other two tools have DIFFERENT contracts

Not the same treatment, despite the same file shape. Revised 2026-08-15 (JHC);
deferred to a later pass.

**`knoodledraw` → `OrthoDraw`.** Same contract as `knoodlesimplify` and the same
argument for testing it: its flags must reach `OrthoDraw_T::Settings_T`
faithfully. Cheaper than expected -- **`BuildSettings(const Config&) ->
OrthoDraw_T::Settings_T` already exists** (`knoodledraw.cpp:1941`), so no code
needs restructuring to produce the struct; it only needs extracting to a header,
exactly as `knoodlesimplify` was. One extra worth covering that
`knoodlesimplify` has no analogue for: `ValidateCLPSettings` refuses the CLP
methods in a build without CLP, so refusal is part of this contract in a way it
was not there. (`ValidateSettingsCombinations`, which refused
`--no-redistribute-bends` with `--no-saturate-regions`, went in 2026-12 along
with the `--turn-regularize`, `--saturate-regions` and `--saturate-exterior`
flags: OrthoDraw only guarantees an embedded layout at those settings'
defaults, so `knoodledraw` no longer exposes them.)

**`knoodleidentify` → `ki::Identify`.** A much narrower surface, and narrow
**by design** rather than by omission:

* There *is* an argument struct -- `ki::IdentifyParams` (`cap`, `deep_cx`, `rot`,
  plus `n0` and `base` which are not exposed) -- but it is built inline in `main`
  from three Config fields, not by a function. Testing it means extracting that
  three-line construction first.
* It exposes **no** simplification options at all, and must not start.
  `knoodleidentify`'s core *is* a structured simplification-and-Reapr-escalation
  policy that has to be controlled directly; handing users the generic simplify
  knobs would let them defeat it. So "the CLI does not forward these" is the
  contract, and a test here should assert their **absence** rather than their
  wiring.

**Plus a small debug flag, for the one thing purity does not cover:** that `main`
really does pass that struct to `Simplify` unmodified. A hidden
`--debug-print-simplify-args` that dumps the struct *immediately before the call*,
from the same object that is passed, keeps it to one code path and doubles as a
user-facing debugging aid. This is belt-and-braces — the variable is already
`const` — but it is cheap and it pins the call site.

### 5b. Input parsing — `knoodle_io_check`

Clause 1, and this one needs **no refactor at all**. `tools/knoodle_io.hpp` is a
header; its anonymous namespace is per-TU, so a test that includes it gets its own
copy and can call everything directly: `ParseNumericLine`, `CleanLine`,
`DetectFormat`, `CreateDiagramFrom3D`, `CreateDiagramFromPDCode`, `ReadKnot`.

Unit tests, not corpus tests: malformed lines, comment and blank handling, the
4/5/6/7-column discrimination in `DetectFormat`, float-vs-integer detection,
blank-line component separation, and the failure paths. Fast — this belongs in
the light tier's 4.4 s bucket.

### 5c. Output and exit codes — `cli_contract_check`

Clause 3. Assertions on shape rather than mathematics:

* output re-reads as input, and a second `-s=0` pass is a fixed point;
* **column counts** — and the rule is NOT what the shorthand says. It is
  `knoodlesimplify.cpp:820`:

      colored_output = (input_column_count >= 6) || split_into_summands

  Colors are written when they carry information: when the input had them, or
  when splitting means the reader needs to know which summands were once one
  component. **A 5-column LINK comes back as 5 columns.** "5 for knots, 7 for
  links" is wrong, and believing it is what made the 2026-08-14 misreading easy;
  all four branches of the real condition are asserted separately.
* the fail-loud contract from `cli-fail-loud-contract`, observed **from outside
  the process**: nonzero exit *and* empty stdout *and* something on stderr.
  `error_tap_check` already pins the mechanism (CerrErrorTap, AtomicOutFile) in
  process; nobody had checked the assembled tool behaves that way.
* `--help` exits 0 and documents every flag **read out of the parser source**, so
  a flag added without documentation fails here. 37 flags found; verified
  non-vacuous by confirming the deliberately hidden
  `--debug-print-simplify-args` is what the lint reports when unexempted.
* `knoodledraw` works as a Unix filter on `knoodlesimplify`'s output, and refuses
  garbage rather than drawing it.

### 5d. What the Homebrew formula builds — `polyfold_check`, `release_tarball_check`

**Added at v1.1.0.** Until then the suite tested the four `tools/` binaries
built from a checkout, and nothing else the formula ships. PolyFold was built
only by the formula, and the release tarball only by the release workflow --
both from a tag, after it was public. So both broke unseen: PolyFold did not
compile at all (a path left behind by the move to `devel/PolyFold`, and a
dangling `hierarchicalQ` from a later commit), and the tarball script's
allowlist still named two paths that no longer existed.

* `make -C test tools` builds `devel/PolyFold` as well as `tools/`, so a
  PolyFold compile error fails both tiers before any test runs. Its makefile
  now has `-MMD -MP` header tracking like `tools/Makefile`, so an edit in
  `src/` rebuilds it (verified by putting the `hierarchicalQ` line back).
  `polyfold_check` then runs the formula's own smoke invocation and asserts on
  the `Info.m` it writes (2 samples, each with a squared gyradius), plus
  `--help` and the `--extend` output path. `needs=boost_umfpack`, so CI skips
  it, and says so.
* `release_tarball_check` has two depths. **Light**, and CI: a static check, no
  network, well under a second -- every entry of the script's `SHIP` list
  exists and is tracked, the formula's build entry points are inside it, and no
  quoted `#include` in shipped code resolves to a file outside it. Verified
  non-vacuous: the pre-v1.1.0 allowlist fails it 5 ways. **Heavy**
  (`--build`): run the script, unpack the tarball, build the four tools and
  PolyFold from the unpacked tree with `KNOODLE_VERSION` unset, and run the
  formula's checks against those binaries (`--help`, `knoodleidentify` finding
  its KLUT from a scratch directory, the PolyFold smoke run, the tarball's
  `VERSION` compiled into every binary). The release gate requires the heavy
  tier, so a tag can no longer go out with a tarball that does not build.

## 6. The stderr scan

"Silently refused" is the wrong description of a locked complex, and it has been
repeated in several commit messages including our own. `Push` on a locked
`PlanarDiagramComplex` calls `wprint`, which writes to **`std::cerr`** (and to the
log file) with a `WARNING: ` prefix. The library says exactly what is wrong. We
have not been reading it.

The mechanism is uniform and machine-readable (`Tools/src/Profiler_Singleton.hpp`,
`Tools/src/Logger.hpp`):

| call | goes to | prefix |
|---|---|---|
| `wprint` | `std::cerr` + log file | `WARNING: ` |
| `eprint` | `std::cout` **and** `std::cerr` + log file | `ERROR: ` |
| `nprint` | **log file only** | `NOTE: ` |

**The tools do not use those.** `knoodle_io.hpp`'s `LogError` writes
`"Error: "` -- mixed case, not `ERROR:` -- to `*g_log_stream`, which is stderr
by default but is redirected to a file in streaming mode (its own comment says
"the tap on cerr won't see it"). So a scan must match `^(ERROR|Error|WARNING):`
to catch both layers, and for the tools it must also know where the log stream
was pointed. Found while writing `knoodle_io_check` (§5b), whose refusal cases
emit six `Error:` lines that a naive `^ERROR:` scan reports as zero.

So a scan of stderr for `^WARNING:` and `^ERROR:` costs nothing and needs no
change to any test. `nprint` is the gap: NOTE-level output reaches no stream at
all, so a stream scan cannot see it and anything important must not be reported
that way.

### What the suite does today

Measured 2026-08-15, stderr only:

| | exit | WARNING | ERROR |
|---|---|---|---|
| 10 of 12 fast tests | 0 | 0 | 0 |
| `intersection3d_check` | 0 | 48 | 48 |
| `link_color_roundtrip` | 0 | 0 | 2 |
| `inflate_check`, `link_inflate_check`, `klut_check`, `plantri_check` (reduced) | 0 | 0 | 0 |
| `embedding_check` | 0 | **16993** | **473** |

The two small hits are correct: both tests deliberately provoke a refusal and are
asserting that it happens. `embedding_check`'s volume is also accounted for — all
four ERROR shapes and every frequent WARNING shape come from its degenerate
fixtures (`ComputeEdgeEdgeIntersection`, `DegenerateEdges`, `FindIntersections`),
which is what those fixtures exist to trigger. Nothing unexplained turned up.

That is the encouraging part: the baseline is nearly clean, so switching the scan
on is cheap rather than a flood to triage.

### Design

* The manifest gains a **`stderr-policy`** column: `clean` (the default -- any
  `WARNING:`/`ERROR:` line fails the test) or a path to an allow-file.
* An allow-file lists permitted message **shapes** as regexes, not counts. Counts
  would be brittle: `embedding_check`'s 16993 will move with any fixture edit,
  and a count that must be updated constantly gets updated without being read.
* The runner captures stderr per test, normalizes numbers, and fails on any line
  no shape matches.
* **The allow-file is itself an assertion.** A permitted shape that stops
  appearing means a fixture stopped provoking what it was built to provoke --
  the same signal an XPASS gives, and it should be reported the same way.

### Why this is worth doing now

It would have caught `klut_identify_check`'s locking bug the moment it appeared:
seven `WARNING: ...Push: ...currently locked...` lines on stderr, and exit 0. The
test reported a green connect-sum group while every `Push` did nothing. Under this
scan that is a failure at the first run, not a discovery weeks later.

## 7. The no-op guard

**BUILT 2026-08-15.** The manifest has a seventh column, `work`: a regex that the
run's stdout must match, in both tiers. `run_tier.py` reports a test that exits 0
without matching it as **"did no work"** and fails the run.

This is not hypothetical. `klut_check --up-to-crossing=2` — one notch below the
c=3 floor of the table — examines **zero keys**, prints `PASS: KLUT is
consistent`, and **exits 0**. Under the guard it is caught:

    0 passed, 0 failed, 1 did no work, 0 not built
      - klut_check: stdout never matched /klut_check: [1-9][0-9]* keys/

**The pattern must match a count of work actually done** — `tested=51416`,
`314 keys`, `1/1 trials passed`, `sampled 3 of 34 keys`. A "0 failures" line is
exactly the wrong thing to match: it is most true when nothing ran.

The lint enforces the pairing: a `kind=test` row with reduced arguments and no
`work` pattern fails, since that is the combination that can hollow out
unnoticed. It caught `klut_e2e` the moment it was switched on.

## 7a. When a test fails: the report and the logs

**BUILT 2026-11-06**, after a red push reported `embedding_check` as three lines
of its *known* failures. The runner used to print the last three lines of a
failing test's stdout and throw the rest away. `embedding_check` ends with its
xfail list, so the four real failures were above the cut, and nothing was left
on disk to go back to.

**Every test's whole output is kept.** `run_tier.py` writes
`test/logs/<tier>/<target>.log` as each test finishes, pass or fail: a header
(command, how it ended) and then stdout and stderr under their own headings. The
directory is cleared at the start of each run, so it always holds exactly one
run. Gitignored; `make clean` removes it.

**`test/logs/<tier>/failed.txt`** lists the tests that did not pass (failed, did
no work, or not built), one per line, in manifest order. It is written on every
run, so an empty file means green and a missing one means `run_tier.py` never
got that far (the build or a lint stopped `make check` first).

**The report shows the failure lines, not the last lines.** For each failing
test the summary prints how it ended (`exit 1`, or `killed by SIGSEGV` rather
than `-11`), the path of its log, and an excerpt:

* every stdout line containing a failure word (`FAIL`, `FAILED`, `XPASS`,
  `ERROR`, `error:`, `Assertion`, `terminate called`, `Segmentation fault`),
  each with up to two more-indented lines after it for the detail, capped at 12;
  `XFAIL` deliberately does not match;
* if there are none, the last 5 lines of stdout, labelled as such;
* the last 5 lines of stderr, where crashes and assertions land.

The first real report under this rule (dev_prosector before PR #48):

```
failed:
  - embedding_check: exit 1   full output: test/logs/light/embedding_check.log
      FAIL  cross nearmiss_sphere[rot0] LE2 vs LE3
            first difference at position 113: edge 2 x edge 33 (over, handedness -1)  vs  edge 2 x edge 53 (over, handedness 1)
      FAIL  cross nearmiss_sphere[rot0] LE3 vs LE4
      ...
      stderr:
        WARNING: ...RequireIntersections: Detected at least 1 self-intersections ...
```

A test that wants its failures found should print them on lines containing
`FAIL` (or `XPASS` for a stale xfail marker) and put the detail on indented
lines under them. `embedding_check` now also prints its known failures first and
its real failures last, so even a reader of the raw log sees them at the end.

**`run_tier_check`** keeps this true. It builds a fake suite in a temporary
directory -- a test that fails early and ends with an xfail list, one that is
killed by a signal after an assertion (SIGTERM, never `abort()`, which files a
macOS crash report on every run), one that fails without ever printing `FAIL`,
one that does no work, one never built -- runs the real runner on it
(`--manifest`, `--log-dir`) and checks what the report and the logs say.

Three runner bugs were fixed alongside:

* **Git's hook environment is stripped.** Inside a hook git exports `GIT_DIR`
  (and sometimes `GIT_WORK_TREE`, `GIT_INDEX_FILE`, ...). A `git` run from
  `test/` with those set took `test/` for the top of the worktree, so the
  runner's own clean-tree check failed and **the stamp was never written in the
  hook** -- every push re-ran the tier. The runner now removes those variables
  for its own git calls and for every test it starts.
* **`--only` no longer stamps.** A run of one test used to write the stamp for
  the whole tier. Stamps are now written only for a full, unskipped run of the
  real manifest.
* **A stamp names the commit the run started at.** HEAD used to be read when
  the run ended, so a commit made during a 12-minute heavy run was stamped as
  if it had been tested. The runner now records HEAD and the clean-tree state
  at the start and stamps only if both are unchanged at the end.

## 8. Push policy and hooks

### Rules

| action | what runs | if red |
|---|---|---|
| local commit, any branch including `main` | nothing | — commits are free; `main` may carry WIP history |
| push to a feature branch | light tier | **warn**, push proceeds; Claude-authored commits must say so in the message (below) |
| push to `main` | light tier | **refuse**; explicit override required, for everybody including Henrik. Also refuses if the pushed commit cannot be tested here (not the clean `HEAD`, no stamp) |
| push a `v*` tag | heavy-tier stamp check | **refuse** unless a clean heavy run is recorded for that exact commit |

The tag case is where the release gate belongs: a versioned GitHub release starts
with a tag push, so gating the tag is simpler and harder to route around than
wrapping `gh release create`.

### The refusal message for `main`

Verbatim shape, so it tells the reader what to do rather than just saying no:

```
Tests failed: local_moves_check, embedding_check, polygon_levels_check

Pushing red tests to main is blocked. Recommend investigating before pushing to
main, or pushing this commit to a branch instead.

  To push to main anyway:
      KNOODLE_PUSH_RED=1 git push origin main

  To put it on a branch instead:
      git push origin HEAD:refs/heads/<branch-name>
```

The override is an environment variable, **not** `--no-verify`, because
`--no-verify` also skips the Git LFS pre-push hook and would corrupt an LFS push.

### The WIP-marker rule

When the light tier is red and the push is to a branch, the hook warns. If the
commits being pushed carry the `Prepared with Claude Code` credit line — i.e. they
are ours — the hook additionally requires the message to say plainly that this is
a WIP push that does not pass testing, and refuses with an `git commit --amend`
instruction otherwise. Overridable by the same variable.

This reuses a marker that is already mandatory (see `CLAUDE.md`), so it costs
nothing to detect.

**Decided: enforced, not merely warned.** The intended dynamic is that the hook is
a timely reminder rather than a request for a decision — Claude sees the refusal,
amends the message to say WIP, and re-pushes without asking. That behaviour needs
to be written down in two places to be reliable:

* `CLAUDE.md`, so the WIP line is written the first time when the tier is already
  known to be red;
* the refusal message itself, which should give the literal
  `git commit --amend` invocation rather than describing it.

The human-facing half is unchanged: for Henrik, or for a hand-written commit, this
is a warning-shaped refusal with an obvious one-line fix.

### Mechanics

* **Hooks are versioned.** `scripts/githooks/`, activated by
  `git config core.hooksPath scripts/githooks` from a `make hooks` target. This is
  what lets Henrik get the same policy.
* **Chain to LFS.** This repo's current `pre-push`, `post-commit`, `post-merge`
  and `post-checkout` hooks are git-lfs's. Moving `core.hooksPath` disables
  them, so the versioned `pre-push` must call `git lfs pre-push "$@"` first and
  the other three must be carried over verbatim. Getting this wrong breaks LFS
  silently, so it needs a test of its own.
* **Stamps.** A clean tier run writes `test/.stamps/<tier>-<sha>`, but only if
  the worktree is clean **and nothing was skipped**: a stamp against a dirty tree
  would certify code that was never run, and a platform-limited subset covered
  less than the tier claims. HEAD must also be the commit the run started at
  (§7a). The hook skips the tier for a pushed commit that has a stamp.
  One mechanism serves both the push gate and the release gate. Gitignored --
  a stamp certifies one checkout, not a commit in the abstract.
* **The tier answers only for the commit it tested.** It tests the checked-out
  working tree, so a run vouches for a pushed commit only when that commit is
  the clean `HEAD`. Each pushed commit is *stamped* (green), *runnable* (it is
  the clean `HEAD`: the tier runs, once per push) or *untested* (anything else,
  e.g. `git push origin main` from a checkout on another branch, or with
  uncommitted tracked changes). Untested refuses for `main`, with the same
  `KNOODLE_PUSH_RED=1` override, and warns for a branch. Until 2026-11-14 the
  hook tested `HEAD` whatever was pushed, so `main` could go out on another
  branch's stamp; 430df8ec did. `test/hooks_check` covers each case.
* **A red push leaves its evidence.** The hook keeps the whole `make check`
  transcript as `test/logs/pre-push.log`, next to the per-test logs (§7a), and
  prints where both are. It takes the failing tests' names for the message from
  `test/logs/light/failed.txt` -- it used to run the tier a second time to
  scrape them, which cost another 15 s and could disagree with the first run.
  With no `failed.txt` it says the build or a lint failed before any test ran.
* **CI.** Done. `scripts/ci-build-and-test.sh` used to hard-code three drivers;
  it now runs `run_tier.py --tier=light`, so there is one definition of the tier
  instead of two that drift. Coverage went 3 -> 12 tests.

  **One definition, two platforms.** CI genuinely cannot run everything: several
  images have no SuiteSparse, and it does not fetch the Git-LFS data. Rather
  than keep a second list, both the build and the run filter on the manifest's
  own `needs` column -- `make all EXCLUDE_NEEDS=...` for what gets BUILT,
  `run_tier.py --exclude-needs=...` for what gets RUN, so the two cannot
  disagree. `--exclude` covers runtime requirements the column cannot express
  (the KLUT data; `cli_stdin_check`, which needs a pty).

  Every skip is printed in the summary under "SKIPPED on this platform (this run
  covered less than a full tier)". A subset run must never read as a full one --
  that is the same failure mode as a reduced test silently becoming a no-op.

## 9. Prerequisite cleanups

These are not extras. Each is a test that currently cannot participate in any
tier, and the first two must be resolved before a hook can gate on the suite.

* **`klut_identify_check` does not compile** — `undeclared identifier
  'ScopedUnlock'`, plus a PDC constructor mismatch. Rotted precisely because
  nothing builds it. Fix or retire.
* **`link_alex_probe` exits 1**: `3/5 links passed invariance`. **Diagnosed
  2026-08-15, and it is not a library bug.** Two of its five hardcoded fixture
  paths do not exist: `data/diagrams/linktable/` names 3-component links with an
  extra index (`L6a4_0_0.tsv`, not `L6a4_0.tsv`). The probe prints
  `INVALID diagram, skipping` for a missing file, counts it as a non-pass and
  exits 1. The three links that do load pass invariance on all six rounds and
  produce 0 discrimination collisions. Fix the paths — better, glob the corpus so
  the list cannot drift again.

  **But note what the two broken names are:** precisely the links with mu >= 3. So
  the |det| fingerprint has never been exercised beyond two components, which is
  where its justification is least obviously safe (it rests on the reduced strand
  matrix degenerating at t = 1 to rank n - mu). Fixing the paths may convert a
  naming bug into a real one. Correct the paths early, because a red target left
  standing is what makes the push-hook override habitual; defer whatever they
  expose until the rest of the suite is in place to catch collateral damage.

  Note also that this file is a **prototype**, not a regression test — the idea it
  validated was adopted into `link_inflate_check`, which passes. The manifest
  should probably classify it accordingly.
* `reapr_corner_probe` → classify as `tool` in the manifest.
* `klut_bench --help` takes 10.3 s because it loads KLUT tables before parsing
  argv. Parse first.

## 10. Sequencing

1. ~~`DEPFLAGS` merged to both branches.~~ **DONE 2026-08-15** —
   `dev_prosector` 1578b908, `main` fabf4efa (rebased onto `origin/main`).
   Neither is pushed. A fresh `component_check` now tracks 364–376 of Knoodle's
   own `src/` headers where it previously tracked 1.
2. ~~Fix `link_alex_probe`'s fixture paths; fix or retire
   `klut_identify_check`.~~ **DONE 2026-08-15** — `dev_prosector` a70f1f58 +
   d5377afd, `main` ddcde7ab + abbb1579. Both green, neither pushed.

   The deferral clause turned out not to be needed: the corrected mu >= 3
   fixtures (Borromean rings and L6n1) **pass** invariance across all six
   reprojection rounds, so nothing was exposed that needs the net first.

   `klut_identify_check` did surface two src/ defects, now
   **[PR #35](https://github.com/HenrikSchumacher/Knoodle/pull/35)** against
   `dev_prosector` (issues 14 and 15 in `docs/upstream-issues.md`):
   `ScopedUnlock` is documented in `PlanarDiagram.hpp` and
   `PlanarDiagramComplex.hpp` but defined nowhere, and
   `PlanarDiagramComplex(const PD_T &)` (`:145`) delegates to a constructor that
   only takes `PD_T &&` (`:112`), so that overload cannot be instantiated. The
   PR adds `test/lock_api_check` alongside the fixes. Our tests work around both
   independently (`std::move`, `Unlock()`), so nothing here waits on the merge.
3. Manifest, pattern rules, `all` covering everything, the two lints.
4. `knoodle_io_check` — no refactor needed, so it is the cheapest real coverage
   available and should not wait behind anything.
5. The polygon corpus + `polygon_levels_check`; measure its runtime.
6. ~~Extract `knoodlesimplify_config.hpp`; `simplify_config_check`; the
   `--debug-print-simplify-args` flag.~~ **DONE 2026-08-15.** The other two
   tools are deferred to a later pass and want different contracts, not the
   same one -- see §5a-bis.
7. ~~`cli_contract_check`.~~ **DONE 2026-08-15**, as a `kind=script` Python
   test: 53 checks. Found that the column-count rule is not what we thought --
   see §5c.
8. ~~`make check` / `check-full`; point CI at `make check`.~~ **DONE
   2026-08-15.** CI coverage went from 3 hand-listed drivers to 12 tests, driven
   by the manifest. See "One definition, two platforms" below.
9. ~~Versioned hooks (with the LFS chain), push policy, stamps.~~ **DONE
   2026-08-15.** `make -C test hooks`; `test/hooks_check` has 33 checks. The
   release gate (item 10) came with it -- the tag case is part of the same
   policy script.
10. ~~Release gate on `v*` tags.~~ **DONE 2026-08-15**, as part of step 9: a
    `v*` tag push is refused unless `test/.stamps/heavy-<sha>` exists for that
    exact commit.
11. ~~Work guards in the reduced-argument tests.~~ **DONE 2026-08-15** — see §7.

Steps 1 and 2 are worth doing on their own merits regardless of whether the rest
lands.
