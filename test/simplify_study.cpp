/**
 * @file simplify_study.cpp
 * @brief The harness for the Simplify options study (docs/simplify-defaults-study.md).
 *
 * Five modes. Each prints one TSV row per measurement to stdout, with a header
 * line first; progress and problems go to stderr.
 *
 *   simplify_study gen-equilateral --edges N --count K --seed S
 *       K random equilateral closed polygons with N edges (the progressive
 *       action-angle sampler), as 3D records on stdout: one `x y z` line per
 *       vertex, then a line `k`. Nothing else goes to stdout in this mode.
 *
 *   simplify_study project --out-dir DIR --seed S [--family F] FILE...
 *       Read 3D records (lines of `x y z`, records ended by a line `k` or the
 *       end of the file, `%` comment lines ignored: what disco-backbiting's
 *       loop writer, PolyFold's -P and gen-equilateral write). Project each
 *       after a random rotation and write the diagram as a PD-code file,
 *       DIR/<file stem>_<record>.pd. A record that projects with no crossings
 *       writes no file.
 *
 *   simplify_study time --configs CFG --seed S [--relabelings 3] [--warmups 1]
 *                       [--family F] [--write-stuck DIR [--stuck-config A,B,...]]
 *                       [--fingerprint] [--relabeling R] [--order i,j,...]
 *                       [--pass-phase] [--no-header] PDFILE...
 *       Stages A, C and D. For each PD file, configuration and relabeling:
 *       relabel the diagram at random, run PlanarDiagramComplex::Simplify with
 *       that configuration and a seeded Reapr, and report the time and the
 *       result. Each file first gets --warmups untimed runs of the first
 *       configuration run. Each row has the wall time (seconds) and the CPU
 *       time (cpu_seconds, user + system), the run's place among the file's
 *       timed runs (position), the process's peak memory so far and, on Linux,
 *       the run's own peak (run_peak_rss_mib), and the node (host).
 *       For Stage D: --relabeling R runs relabeling R only; --order runs the
 *       configurations in that order (0-based indices into CFG, a
 *       permutation); --pass-phase (needs --relabeling) first runs Simplify
 *       with Reapr off (embedding_trials = 0) twice, untimed as a warm-up and
 *       then timed, as the row `pass_phase` at position 0; --no-header leaves
 *       out the header line, for tasks that run several processes.
 *       --write-stuck writes, from relabeling 0 of each configuration named
 *       in --stuck-config (default: the first one), every summand that ended
 *       not proven minimal, as DIR/<config>/<file stem>_s<k>.pd: the stuck
 *       corpora for Stage B. Configurations with Reapr budgets of 1, 2, 4
 *       and 8 embeddings give stuck diagrams from several depths of the
 *       Reapr chain (docs/simplify-defaults-study.md, section 5).
 *
 *   simplify_study reapr --configs CFG --seed S [--relabelings 3]
 *                        [--embeddings 4] [--rotations 25] [--family F]
 *                        [--fingerprint] [--shared-embeddings] PDFILE...
 *       Stage B, on stuck diagrams. For each PD file, configuration,
 *       relabeling and embedding: build one Reapr embedding, then try up to
 *       --rotations random projections of it, simplifying each without Reapr,
 *       and stop at the first that makes progress. Reports the embedding time,
 *       which rotation made progress (0 if none) and the time the rotations
 *       took, so p(R) and the time to progress can be read off for every R up
 *       to --rotations. Also reports the embedding's aspect (z extent over the
 *       smaller of the x and y extents), the common axis of `scaling` and
 *       `z_grid_size`. --fingerprint checks every simplified projection
 *       against the input's Alexander fingerprint, reports how many it checked
 *       and how many disagreed, and names each disagreement on stderr; its
 *       time is left out of rotation_seconds. A configuration's `directions=`
 *       key (below) sets how view directions are drawn; view_scale reports
 *       the scale of the projection that made progress. With
 *       --shared-embeddings, which needs configurations that differ only in
 *       `directions=`, each embedding is built once and tried under every
 *       configuration with the same random draws (common random numbers);
 *       its embed_seconds is repeated on every configuration's row. The
 *       last three columns describe the embedding: len_cells and width_cells,
 *       its longer and shorter horizontal extents in OrthoDraw grid cells, and
 *       level_range, its number of level steps (L_max - L_min). Every integer
 *       level in that range is used, so at z spacing G cells its height is
 *       G × level_range cells.
 *
 *   simplify_study equivalence --seed S [--scalings 0.001,0.01,0.1,3]
 *                              [--zgrids 0.5,1,2,4] [--rotations 20] PDFILE...
 *       Checks the claim behind `directions=`. With OrthoDraw's randomness
 *       off, the embedding at `scaling` = s must equal the one at `scaling` = 1
 *       with z multiplied by s. Its projection after a random rotation R must
 *       be the same oriented diagram (long MacLeod code) as the `scaling` = 1
 *       embedding viewed along D_s⁻¹ Rᵀ e_z (same_diagram), and as the
 *       `scaling` = 1 embedding transformed by R·D_s, which is what
 *       directions=reapr:S does (same_R_Ds). Exits 1 if any fails. Each
 *       --zgrids value G checks zgrid:G the same way: the embedding at
 *       `z_grid_size` = G × (OrthoDraw's grid size) against the `scaling` = 1
 *       embedding with z multiplied by the S that zgrid:G computes from it
 *       (rows labelled zgrid:G in the scaling column).
 *
 *   simplify_study embed-check --configs CFG --seed S [--embeddings 3]
 *                              [--order i,j,...] [--no-header] PDFILE...
 *       For Stage C's checks and Stage D's per-embedding layer. For each PD
 *       file and configuration, one Reapr built as Simplify builds it embeds
 *       the compressed diagram --embeddings times in a row, as Rattle does
 *       with a stuck diagram, and prints the wall and CPU time, the
 *       configuration's place in --order (as for `time`), and a hash of each
 *       embedding's coordinates (FNV-1a over their bytes). Equal hashes within a configuration mean Reapr
 *       built the same embedding every time. Different hashes between two
 *       configurations that differ in one solver key mean that key reached a
 *       different solver; equal ones, between Bends_MCF and
 *       Bends_MCF_Simplex say, that the two name the same solver.
 *
 * Configuration file: one configuration per line, `name key=value ...`, with
 * `#` comments. Unset keys keep the library defaults (Simplify_Args_T{}).
 * PR #72 changed three of them (permute_randomQ and randomize_virtual_edgesQ
 * true -> false, randomize_bends 2 -> 0); configurations written before it
 * was merged into this branch assumed the old ones, so set them explicitly.
 * Keys: local_opt_level, compress_initialQ, compressQ, compression_threshold,
 * permute_randomQ, scaling, z_grid_size, randomize_bends,
 * randomize_virtual_edgesQ, energy (TV, TV_MCF, TV_MCF_Simplex,
 * TV_MCF_RelaxIV, Dirichlet, Bending, Height, TV_CLP), compaction_method
 * (TopologicalNumbering, TopologicalOrdering, Length_MCF, Length_MCF_Simplex,
 * Length_MCF_RelaxIV, Length_CLP, AreaAndLength_CLP), bend_method (Bends_MCF,
 * Bends_MCF_Simplex, Bends_MCF_RelaxIV, Bends_CLP), layout (Orthogonal,
 * Rectangular, NorthEast), embedding_trials, rotation_trials, disconnectQ,
 * splitQ, rerouteQ, canonicalizeQ. The plain MCF names (TV, TV_MCF,
 * Length_MCF, Bends_MCF) mean the library's default solver, MCFSimplex.
 * Booleans are 0/1 or false/true. Stage B also takes `directions=` (reapr,
 * reapr:S, reaprsize:C:A, uniform, acg:S, logmix:LO:HI, widen:S0:F, size:C:A,
 * sizemix:C:A:W, zgrid:G; see
 * struct Directions), which only the harness reads: Simplify itself always
 * uses Reapr::RandomRotation.
 *
 * Randomness. Every relabeling and every Reapr engine is seeded from --seed,
 * the PD file's name and the relabeling number, and NOT from the
 * configuration, so that every configuration sees the same relabelings
 * (common random numbers). OrthoDraw seeds its own generator from
 * std::random_device for each embedding (src/OrthoDraw.hpp), so runs with
 * randomize_bends > 0 or randomize_virtual_edgesQ are not exactly
 * reproducible; everything else is.
 *
 * Note on relabeling. Simplify starts by compressing every diagram when
 * compress_initialQ is set (the default), and Compress renumbers in traversal
 * order. So under the default the relabelings differ only in the arc the
 * traversal starts from.
 *
 * Build: `make -C test simplify_study` (kind=bench in manifest.tsv: built,
 * never run by the tiers). `make -C test simplify_study_plain` builds the same
 * program without UMFPACK, for machines that lack it; it refuses --fingerprint.
 * On a SLURM cluster, test/cluster/study.sh builds everything the study needs.
 *
 * Library routines used rather than written here: LinkEmbedding::FromInString
 * (3D records), Reapr::RandomRotation and LinkEmbedding::SetTransformationMatrix
 * (rotation), PlanarDiagramComplex(LinkEmbedding&) (projection),
 * PlanarDiagramComplex::WriteToFile/FromFile (PD codes),
 * PlanarDiagram::CreatePermutedRandom (relabeling), ActionAngleSampler (polygons),
 * OutString::FromMatrix (writing coordinates), Tools::FromChars (numbers),
 * test/link_alexander.hpp (fingerprint).
 */

#include "../Knoodle.hpp"

#ifdef KNOODLE_USE_UMFPACK
#include "link_alexander.hpp"
#endif

#include <sys/resource.h>
#include <unistd.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <map>
#include <optional>
#include <random>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

using Int        = std::int64_t;
using Real       = double;
using PDC_T      = Knoodle::PlanarDiagramComplex<Int>;
using PD_T       = PDC_T::PD_T;
using Reapr_T    = PDC_T::Reapr_T;
using LinkEmb_T  = Reapr_T::LinkEmbedding_T;
using PRNG_T     = Knoodle::PRNG_T;
using Args_T     = PDC_T::Simplify_Args_T;
using Energy_T   = PDC_T::Energy_T;
using Compact_T  = PDC_T::Compaction_T;
using Bend_T     = PDC_T::BendMethod_T;
using Layout_T   = PDC_T::Layout_T;
using Sampler_T  = Knoodle::ActionAngleSampler<Real, Int, PRNG_T, true>;

namespace fs = std::filesystem;

namespace
{

[[noreturn]] void Die(const std::string& message)
{
    std::cerr << "simplify_study: " << message << "\n";
    std::exit(2);
}

double Now()
{
    return std::chrono::duration<double>(
        Tools::Clock::now().time_since_epoch()).count();
}

// The process's peak resident set so far, in MiB.
double PeakRSS_MiB()
{
    struct rusage u;
    getrusage(RUSAGE_SELF, &u);
#ifdef __APPLE__
    return static_cast<double>(u.ru_maxrss) / (1024.0 * 1024.0);   // bytes
#else
    return static_cast<double>(u.ru_maxrss) / 1024.0;              // KiB
#endif
}

template<typename T>
bool ParseNumber(std::string_view s, T& x)
{
    if (s.empty()) { return false; }
    const Tools::FromCharResult r = Tools::FromChars<T>{}(s.data(), s.data() + s.size(), x);
    return !r.failedQ && (r.ptr == s.data() + s.size());
}

bool ParseBool(std::string_view s, bool& b)
{
    if (s == "1" || s == "true")  { b = true;  return true; }
    if (s == "0" || s == "false") { b = false; return true; }
    return false;
}

// Stage D's per-run measurements. Nothing in Knoodle, Tensors or Tools reads
// CPU time, the host name or VmHWM (Tools::Time and Tools::Clock are wall
// clocks), so these are written here.

// The process's CPU time so far, user + system, in seconds. A SLURM suspension
// stops this clock but not the wall clock.
double CpuSeconds()
{
    struct rusage u;
    getrusage(RUSAGE_SELF, &u);
    return static_cast<double>(u.ru_utime.tv_sec + u.ru_stime.tv_sec)
         + 1e-6 * static_cast<double>(u.ru_utime.tv_usec + u.ru_stime.tv_usec);
}

// Linux only: set the process's peak resident set (VmHWM) back to its current
// resident set, so that RunPeakRSS_MiB() after a run reads that run's peak.
// False where the kernel offers no such reset (macOS), or if it fails.
bool ResetPeakRSS()
{
#ifdef __linux__
    std::ofstream f("/proc/self/clear_refs");
    f << "5" << std::flush;
    return static_cast<bool>(f);
#else
    return false;
#endif
}

// VmHWM from /proc/self/status, in MiB; negative where unavailable.
double RunPeakRSS_MiB()
{
#ifdef __linux__
    std::ifstream f("/proc/self/status");
    for (std::string line; std::getline(f, line);)
    {
        if (!line.starts_with("VmHWM:")) { continue; }
        std::string_view s(line);   // "VmHWM:     123456 kB"
        s.remove_prefix(6);
        while (!s.empty() && (s.front() == ' ' || s.front() == '\t')) { s.remove_prefix(1); }
        s = s.substr(0, s.find(' '));
        double kib = 0;
        return ParseNumber(s, kib) ? kib / 1024.0 : -1.0;
    }
#endif
    return -1.0;
}

std::string HostName()
{
    char buf[256] = {};
    if (gethostname(buf, sizeof buf - 1) != 0) { return "-"; }
    return buf;
}

// ---- Command line -------------------------------------------------------------

struct Options
{
    std::string mode;
    std::vector<std::string> files;
    std::map<std::string, std::string> values;   // --key value
    std::vector<std::string> flags;              // --key with no value

    bool Has(const std::string& k) const
    {
        return values.contains(k) || std::find(flags.begin(), flags.end(), k) != flags.end();
    }

    std::string Get(const std::string& k, const std::string& fallback = "") const
    {
        auto it = values.find(k);
        return it == values.end() ? fallback : it->second;
    }

    template<typename T>
    T Number(const std::string& k, T fallback) const
    {
        auto it = values.find(k);
        if (it == values.end()) { return fallback; }
        T x {};
        if (!ParseNumber(it->second, x)) { Die("--" + k + ": not a number: " + it->second); }
        return x;
    }

    template<typename T>
    T Required(const std::string& k) const
    {
        if (!values.contains(k)) { Die("missing --" + k); }
        return Number<T>(k, T{});
    }
};

Options ParseCommandLine(int argc, char** argv)
{
    // Options that are flags (take no value).
    static const std::vector<std::string> kFlags = { "fingerprint", "shared-embeddings", "pass-phase", "no-header" };

    if (argc < 2) { Die("usage: simplify_study {gen-equilateral|project|time|reapr|equivalence|embed-check} [options] [files]"); }
    Options o;
    o.mode = argv[1];
    for (int i = 2; i < argc; ++i)
    {
        std::string a = argv[i];
        if (a.starts_with("--"))
        {
            std::string k = a.substr(2);
            if (std::find(kFlags.begin(), kFlags.end(), k) != kFlags.end()) { o.flags.push_back(k); continue; }
            if (i + 1 >= argc) { Die("--" + k + " needs a value"); }
            // A value never starts with "--": that is a flag missing from kFlags.
            if (std::string_view(argv[i + 1]).starts_with("--")) { Die("--" + k + " needs a value, not " + argv[i + 1]); }
            o.values[k] = argv[++i];
        }
        else
        {
            o.files.push_back(a);
        }
    }
    return o;
}

// --order i,j,...: the configurations' 0-based indices, in their file's order,
// listed in the order to run them; a permutation of 0..n-1. Without it, the
// file's order. Stage D gives each process one row of a Williams Latin square.
std::vector<std::size_t> ConfigOrder(const Options& o, std::size_t n)
{
    std::vector<std::size_t> order;
    if (!o.Has("order"))
    {
        for (std::size_t i = 0; i < n; ++i) { order.push_back(i); }
        return order;
    }
    std::istringstream items(o.Get("order"));
    for (std::string item; std::getline(items, item, ',');)
    {
        Int i = -1;
        if (!ParseNumber(item, i) || i < 0 || static_cast<std::size_t>(i) >= n)
        {
            Die("--order: " + item + " is not a configuration index 0.." + std::to_string(n - 1));
        }
        order.push_back(static_cast<std::size_t>(i));
    }
    std::vector<std::size_t> sorted = order;
    std::sort(sorted.begin(), sorted.end());
    for (std::size_t i = 0; i < n; ++i)
    {
        if (sorted.size() != n || sorted[i] != i)
        {
            Die("--order: " + o.Get("order") + " is not a permutation of the " + std::to_string(n) + " configurations");
        }
    }
    return order;
}

// ---- Configurations ---------------------------------------------------------

// How Stage B picks each projection's view direction (the key `directions=`).
//
// A projection's diagram depends only on the view direction w, the unit vector
// the rotation sends to e_z: turning the image plane changes nothing, and an
// oblique parallel projection along w differs from the orthogonal one by an
// affine map of the plane. Scaling the embedding by D_s = diag(1, 1, s) and
// viewing along u gives the same oriented diagram as viewing the unscaled
// embedding along D_s⁻¹u. So `scaling` and `z_grid_size` only choose a
// distribution of view directions, and these specs choose one directly
// (docs/simplify-defaults-study.md, "Audit of scaling and z_grid_size"):
//
//   reapr          Reapr::RandomRotation, today's sampler (the default)
//   reapr:S        Reapr::RandomRotation R applied as R·D_S: exactly what
//                  Reapr does with `scaling` = S (the embedding's z times S,
//                  then rotated). reapr:1 repeats reapr draw for draw.
//   reaprsize:C:A  reapr:S with S = min(1, C · n^(-A)), n as for size:C:A:
//                  today's sampler with a per-diagram `scaling`
//   uniform        uniform on the sphere (the same as acg:1)
//   acg:S          w ∝ (g0, g1, g2 / S) for a standard Gaussian g: what
//                  `scaling` = S gives with uniform rotations. Median tilt
//                  from vertical: atan(√3 S).
//   logmix:LO:HI   acg:S with S log-uniform on [LO, HI], drawn per projection
//   widen:S0:F     acg:S with S = min(1, S0 · F^(k-1)) for the k-th rotation
//                  of an embedding
//   size:C:A       acg:S with S = min(1, C · n^(-A)), n the crossing count of
//                  the diagram being re-embedded
//   sizemix:C:A:W  acg:S with S log-uniform on [S_n / W, S_n · W] (capped at
//                  1), S_n = C · n^(-A): a mixture centred on the size rule
//   zgrid:G        uniform view directions on the embedding with its heights
//                  rescaled so that adjacent levels are G OrthoDraw grid cells
//                  apart: acg:S with S = G × grid / (the embedding's level
//                  spacing), not capped at 1. The same diagram as Reapr's
//                  `z_grid_size` = G × grid (checked by the equivalence mode).
//                  Assumes integer levels, as the TV energies give.
//
// The view scale S multiplies whatever `scaling` the embedding already has, so
// direction experiments leave `scaling` at 1.
struct Directions
{
    enum class Kind { Reapr, ReaprScaled, ReaprSize, ACG, LogMix, Widen, Size, SizeMix, ZGrid };
    Kind   kind   = Kind::Reapr;
    double s      = 1;   // reapr:S, acg: S; widen: S0; reaprsize, size, sizemix: C; zgrid: G
    double lo     = 1;   // logmix
    double hi     = 1;   // logmix
    double factor = 1;   // widen: F; reaprsize, size, sizemix: A
    double width  = 1;   // sizemix: W
};

std::optional<Directions> ParseDirections(std::string_view v)
{
    std::vector<std::string_view> f;
    for (std::size_t start = 0;;)
    {
        const std::size_t colon = v.find(':', start);
        f.push_back(v.substr(start, colon == std::string_view::npos ? std::string_view::npos : colon - start));
        if (colon == std::string_view::npos) { break; }
        start = colon + 1;
    }
    auto positive = [](std::string_view t, double& x) { return ParseNumber(t, x) && x > 0; };
    Directions d;
    if (f[0] == "reapr" && f.size() == 1) { return d; }
    if (f[0] == "reapr" && f.size() == 2 && positive(f[1], d.s)) { d.kind = Directions::Kind::ReaprScaled; return d; }
    if (f[0] == "reaprsize" && f.size() == 3 && positive(f[1], d.s) && ParseNumber(f[2], d.factor))
    {
        d.kind = Directions::Kind::ReaprSize;
        return d;
    }
    if (f[0] == "uniform" && f.size() == 1) { d.kind = Directions::Kind::ACG; d.s = 1; return d; }
    if (f[0] == "acg" && f.size() == 2 && positive(f[1], d.s)) { d.kind = Directions::Kind::ACG; return d; }
    if (f[0] == "logmix" && f.size() == 3 && positive(f[1], d.lo) && positive(f[2], d.hi) && d.lo <= d.hi)
    {
        d.kind = Directions::Kind::LogMix;
        return d;
    }
    if (f[0] == "widen" && f.size() == 3 && positive(f[1], d.s) && positive(f[2], d.factor))
    {
        d.kind = Directions::Kind::Widen;
        return d;
    }
    if (f[0] == "size" && f.size() == 3 && positive(f[1], d.s) && ParseNumber(f[2], d.factor))
    {
        d.kind = Directions::Kind::Size;
        return d;
    }
    if (f[0] == "zgrid" && f.size() == 2 && positive(f[1], d.s)) { d.kind = Directions::Kind::ZGrid; return d; }
    if (f[0] == "sizemix" && f.size() == 4 && positive(f[1], d.s) && ParseNumber(f[2], d.factor)
        && ParseNumber(f[3], d.width) && d.width >= 1)
    {
        d.kind = Directions::Kind::SizeMix;
        return d;
    }
    return std::nullopt;
}

struct Config
{
    std::string name;
    Args_T      args;
    Directions  dirs;
    std::vector<std::string> settings;   // the key=value words other than directions=, sorted
};

std::optional<Energy_T> ParseEnergy(std::string_view s)
{
    if (s == "TV")        { return Energy_T::TV; }
    if (s == "TV_MCF")    { return Energy_T::TV_MCF; }
    if (s == "TV_CLP")    { return Energy_T::TV_CLP; }
    if (s == "TV_MCF_Simplex") { return Energy_T::TV_MCF_Simplex; }
    if (s == "TV_MCF_RelaxIV") { return Energy_T::TV_MCF_RelaxIV; }
    if (s == "Dirichlet") { return Energy_T::Dirichlet; }
    if (s == "Bending")   { return Energy_T::Bending; }
    if (s == "Height")    { return Energy_T::Height; }
    return std::nullopt;
}

std::optional<Compact_T> ParseCompaction(std::string_view s)
{
    if (s == "TopologicalNumbering") { return Compact_T::TopologicalNumbering; }
    if (s == "TopologicalOrdering")  { return Compact_T::TopologicalOrdering; }
    if (s == "Length_MCF")           { return Compact_T::Length_MCF; }
    if (s == "Length_CLP")           { return Compact_T::Length_CLP; }
    if (s == "AreaAndLength_CLP")    { return Compact_T::AreaAndLength_CLP; }
    if (s == "Length_MCF_Simplex")   { return Compact_T::Length_MCF_Simplex; }
    if (s == "Length_MCF_RelaxIV")   { return Compact_T::Length_MCF_RelaxIV; }
    return std::nullopt;
}

std::optional<Bend_T> ParseBendMethod(std::string_view s)
{
    if (s == "Bends_MCF")         { return Bend_T::Bends_MCF; }
    if (s == "Bends_CLP")         { return Bend_T::Bends_CLP; }
    if (s == "Bends_MCF_Simplex") { return Bend_T::Bends_MCF_Simplex; }
    if (s == "Bends_MCF_RelaxIV") { return Bend_T::Bends_MCF_RelaxIV; }
    return std::nullopt;
}

std::optional<Layout_T> ParseLayout(std::string_view s)
{
    if (s == "Orthogonal")  { return Layout_T::Orthogonal; }
    if (s == "Rectangular") { return Layout_T::Rectangular; }
    if (s == "NorthEast")   { return Layout_T::NorthEast; }
    return std::nullopt;
}

// Set one key of `a`; false if the key or the value is not recognized.
bool SetKey(Args_T& a, std::string_view key, std::string_view v)
{
    auto boolean = [&](bool& field) { return ParseBool(v, field); };
    auto size    = [&](Knoodle::Size_T& field) { return ParseNumber(v, field); };

    if (key == "local_opt_level")
    {
        int level = 0;
        if (!ParseNumber(v, level) || level < 0 || level > 4) { return false; }
        a.local_opt_level = static_cast<std::uint8_t>(level);
        return true;
    }
    if (key == "compress_initialQ")        { return boolean(a.compress_initialQ); }
    if (key == "compressQ")                { return boolean(a.compressQ); }
    if (key == "compression_threshold")    { return ParseNumber(v, a.compression_threshold); }
    if (key == "permute_randomQ")          { return boolean(a.permute_randomQ); }
    if (key == "scaling")                  { return ParseNumber(v, a.scaling); }
    if (key == "z_grid_size")              { return ParseNumber(v, a.z_grid_size); }
    if (key == "randomize_bends")          { return ParseNumber(v, a.randomize_bends); }
    if (key == "randomize_virtual_edgesQ") { return boolean(a.randomize_virtual_edgesQ); }
    if (key == "embedding_trials")         { return size(a.embedding_trials); }
    if (key == "rotation_trials")          { return size(a.rotation_trials); }
    if (key == "disconnectQ")              { return boolean(a.disconnectQ); }
    if (key == "splitQ")                   { return boolean(a.splitQ); }
    if (key == "rerouteQ")                 { return boolean(a.rerouteQ); }
    if (key == "canonicalizeQ")            { return boolean(a.canonicalizeQ); }
    if (key == "energy")
    {
        auto e = ParseEnergy(v);
        if (!e) { return false; }
        a.energy = *e;
        return true;
    }
    if (key == "compaction_method")
    {
        auto c = ParseCompaction(v);
        if (!c) { return false; }
        a.compaction_method = *c;
        return true;
    }
    if (key == "bend_method")
    {
        auto b = ParseBendMethod(v);
        if (!b) { return false; }
        a.bend_method = *b;
        return true;
    }
    if (key == "layout")
    {
        auto l = ParseLayout(v);
        if (!l) { return false; }
        a.layout = *l;
        return true;
    }
    return false;
}

// Not Tools::InString: the file is a few lines of whitespace-separated words,
// and a std::istringstream per line is all it needs.
std::vector<Config> ReadConfigs(const std::string& path)
{
    std::ifstream in(path);
    if (!in) { Die("cannot open the configuration file " + path); }
    std::vector<Config> configs;
    std::string line;
    int line_number = 0;
    while (std::getline(in, line))
    {
        ++line_number;
        if (auto hash = line.find('#'); hash != std::string::npos) { line.resize(hash); }
        std::istringstream words(line);
        Config c;
        if (!(words >> c.name)) { continue; }
        std::string kv;
        while (words >> kv)
        {
            const auto eq = kv.find('=');
            const std::string_view key = std::string_view(kv).substr(0, eq == std::string::npos ? 0 : eq);
            const std::string_view value = std::string_view(kv).substr(eq == std::string::npos ? kv.size() : eq + 1);
            bool ok = (eq != std::string::npos);
            if (ok && key == "directions")
            {
                const auto d = ParseDirections(value);
                ok = d.has_value();
                if (ok) { c.dirs = *d; }
            }
            else if (ok)
            {
                ok = SetKey(c.args, key, value);
                c.settings.push_back(kv);
            }
            if (!ok) { Die(path + ":" + std::to_string(line_number) + ": bad setting " + kv); }
        }
        for (const Config& d : configs)
        {
            if (d.name == c.name) { Die(path + ":" + std::to_string(line_number) + ": repeated name " + c.name); }
        }
        std::sort(c.settings.begin(), c.settings.end());
        configs.push_back(std::move(c));
    }
    if (configs.empty()) { Die(path + ": no configurations"); }
    return configs;
}

// The Reapr that PlanarDiagramComplex::Simplify(args) would build from `args`
// (src/PlanarDiagramComplex/Simplify.hpp). We build it ourselves only so that
// its generator can be seeded; Simplify(reapr, args) then uses it.
Reapr_T MakeReapr(const Args_T& args, std::uint64_t seed, std::uint64_t stream)
{
    Reapr_T reapr ({
        .permute_randomQ     = args.permute_randomQ,
        .energy              = args.energy,
        .ortho_draw_settings = {   // as Simplify(args) builds it
            .bend_method              = args.bend_method,
            .layout                   = args.layout,
            .randomize_bends          = args.randomize_bends,
            .randomize_virtual_edgesQ = args.randomize_virtual_edgesQ,
            .compaction_method        = args.compaction_method
        },
        .scaling             = args.scaling,
        .z_grid_size         = args.z_grid_size
    });
    reapr.RandomEngine() = PRNG_T(seed, stream);
    return reapr;
}

// The generator stream for (file, relabeling, purpose); the same for every
// configuration. `purpose` has two bits: 4 and up overlap the relabeling bits
// (Time's warm-ups use 4 and 5, which only repeats relabelings in untimed
// runs). New uses take a stem of their own instead, e.g. stem + "#views".
std::uint64_t Stream(const std::string& file_stem, std::uint64_t relabeling, std::uint64_t purpose)
{
    return (static_cast<std::uint64_t>(std::hash<std::string>{}(file_stem)) << 8)
         ^ (relabeling << 2) ^ purpose;
}

// ---- 3D records -------------------------------------------------------------

std::string ReadWholeFile(const std::string& path)
{
    std::ifstream in(path, std::ios::binary);
    if (!in) { Die("cannot open " + path); }
    std::ostringstream s;
    s << in.rdbuf();
    return s.str();
}

// Split `text` into records: runs of coordinate lines ended by a line `k` or
// by the end of the text, with `%` comment lines and blank lines dropped.
// Each record comes back as its coordinate lines, ready for
// LinkEmbedding::FromInString, which accepts neither `k` nor `%` lines.
// (Records here are single closed curves; a blank line would start a new
// component for FromInString, so blank lines are dropped too.)
std::vector<std::string> SplitRecords(const std::string& text)
{
    std::vector<std::string> records;
    std::string current;
    std::size_t pos = 0;
    while (pos < text.size())
    {
        std::size_t end = text.find('\n', pos);
        if (end == std::string::npos) { end = text.size(); }
        std::string_view line(text.data() + pos, end - pos);
        pos = end + 1;
        if (!line.empty() && line.back() == '\r') { line.remove_suffix(1); }
        std::size_t first = line.find_first_not_of(" \t");
        if (first == std::string_view::npos) { continue; }   // blank
        line.remove_prefix(first);                            // FromInString rejects leading blanks
        if (line[0] == '%') { continue; }
        if (line == "k")
        {
            if (!current.empty()) { records.push_back(std::move(current)); current.clear(); }
            continue;
        }
        current.append(line.data(), line.size());
        current.push_back('\n');
    }
    if (!current.empty()) { records.push_back(std::move(current)); }
    return records;
}

// Project `emb` after random rotations until a projection is generic (at most
// 10 tries, as in PlanarDiagramComplex::Rattle). Returns the number of failed
// tries, or -1 if all failed.
int ProjectRandom(LinkEmb_T& emb, const Knoodle::Tensor2<Real, Int>& x, Reapr_T& rotator)
{
    for (int tries = 0; tries < 10; ++tries)
    {
        emb.SetTransformationMatrix(rotator.RandomRotation());
        emb.template ReadVertexCoordinates<true>(x.data());
        if (emb.RequireIntersections() == 0) { return tries; }
    }
    return -1;
}

Knoodle::Tensor2<Real, Int> Coordinates(const LinkEmb_T& emb)
{
    Knoodle::Tensor2<Real, Int> x(emb.EdgeCount(), Int(3));
    emb.WriteVertexCoordinates(x.data());
    return x;
}

// A rotation whose third row is the unit vector w, so that projecting after it
// views along w. The first row is the coordinate axis least aligned with w,
// made orthogonal to w; the second is w × (first row), so the determinant is +1.
// Not Reapr::RandomRotation: that draws the direction for us. Not
// Tiny::Matrix::SetHouseholderReflector (or ClisbyTree's HouseholderReflector):
// a reflection has determinant -1 and would give the mirror diagram.
Reapr_T::Matrix_T ViewRotation(const std::array<double, 3>& w)
{
    int i = 0;
    for (int k = 1; k < 3; ++k) { if (std::abs(w[k]) < std::abs(w[i])) { i = k; } }
    std::array<double, 3> a { 0, 0, 0 };
    a[i] = 1;
    const double aw = a[0] * w[0] + a[1] * w[1] + a[2] * w[2];
    for (int k = 0; k < 3; ++k) { a[k] -= aw * w[k]; }
    const double an = std::sqrt(a[0] * a[0] + a[1] * a[1] + a[2] * a[2]);
    for (int k = 0; k < 3; ++k) { a[k] /= an; }
    const std::array<double, 3> b { w[1] * a[2] - w[2] * a[1], w[2] * a[0] - w[0] * a[2], w[0] * a[1] - w[1] * a[0] };
    Reapr_T::Matrix_T Q;
    for (int k = 0; k < 3; ++k)
    {
        Q[0][k] = a[k];
        Q[1][k] = b[k];
        Q[2][k] = w[k];
    }
    return Q;
}

// The view scale S of `d` for the k-th rotation (from 1) of an embedding of a
// diagram with n crossings; u in [0, 1) is the draw the mixtures use;
// cell_scale is the S that puts the embedding's adjacent levels one grid cell
// apart (EmbeddingShape::cell_scale).
double ViewScale(const Directions& d, Int k, Int n, double u, double cell_scale)
{
    auto log_uniform = [u](double lo, double hi) { return std::exp(std::log(lo) + u * (std::log(hi) - std::log(lo))); };
    const double s_n = d.s * std::pow(static_cast<double>(std::max(n, Int(1))), -d.factor);
    switch (d.kind)
    {
        case Directions::Kind::ReaprScaled: return d.s;
        case Directions::Kind::ReaprSize:   return std::min(1.0, s_n);
        case Directions::Kind::ACG:     return d.s;
        case Directions::Kind::LogMix:  return log_uniform(d.lo, d.hi);
        case Directions::Kind::Widen:   return std::min(1.0, d.s * std::pow(d.factor, static_cast<double>(k - 1)));
        case Directions::Kind::Size:    return std::min(1.0, s_n);
        case Directions::Kind::SizeMix: return std::min(1.0, log_uniform(s_n / d.width, s_n * d.width));
        case Directions::Kind::ZGrid:   return d.s * cell_scale;
        default:                        return 1.0;
    }
}

// Project `emb` along a view direction drawn from `d` (k-th rotation of this
// embedding), retrying up to 10 times for a generic projection as
// ProjectRandom does. Returns the failed tries, or -1 if all failed, and sets
// `s_used` to the view scale of the projection it kept (1 for `reapr`).
//
// The reapr specs draw their rotations from `reapr` exactly as ProjectRandom
// does (one Reapr::RandomRotation per try), so they share draws with each
// other. Every other spec takes the same draws from `rng` (one uniform, then
// three Gaussians, per try), so specs given equally seeded generators see the
// same random numbers: common random numbers across specs.
int ProjectView(LinkEmb_T& emb, const Knoodle::Tensor2<Real, Int>& x, Reapr_T& reapr,
                const Directions& d, Int k, Int n, double cell_scale, PRNG_T& rng, double& s_used)
{
    if (d.kind == Directions::Kind::Reapr) { s_used = 1; return ProjectRandom(emb, x, reapr); }
    if (d.kind == Directions::Kind::ReaprScaled || d.kind == Directions::Kind::ReaprSize)
    {
        // R·D_S: scale the third column of R. LinkEmbedding reads y = A·x with
        // any matrix A, so this is the scaled embedding, rotated.
        const double s = ViewScale(d, k, n, 0.0, cell_scale);
        for (int tries = 0; tries < 10; ++tries)
        {
            Reapr_T::Matrix_T A = reapr.RandomRotation();
            for (int i = 0; i < 3; ++i) { A[i][2] *= s; }
            emb.SetTransformationMatrix(A);
            emb.template ReadVertexCoordinates<true>(x.data());
            if (emb.RequireIntersections() == 0) { s_used = s; return tries; }
        }
        return -1;
    }
    std::uniform_real_distribution<double> unif(0.0, 1.0);
    std::normal_distribution<double> gauss(0.0, 1.0);
    for (int tries = 0; tries < 10; ++tries)
    {
        const double s = ViewScale(d, k, n, unif(rng), cell_scale);
        const double g0 = gauss(rng), g1 = gauss(rng), g2 = gauss(rng);
        std::array<double, 3> w { g0, g1, g2 / s };
        const double n = std::sqrt(w[0] * w[0] + w[1] * w[1] + w[2] * w[2]);
        if (!(n > 0) || !std::isfinite(n)) { continue; }
        for (double& c : w) { c /= n; }
        emb.SetTransformationMatrix(ViewRotation(w));
        emb.template ReadVertexCoordinates<true>(x.data());
        if (emb.RequireIntersections() == 0) { s_used = s; return tries; }
    }
    return -1;
}

// Whether two complexes hold the same oriented diagrams, in order, up to
// relabeling: the same crossing counts and the same long MacLeod codes.
bool SameDiagrams(const PDC_T& p, const PDC_T& q)
{
    if (p.DiagramCount() != q.DiagramCount()) { return false; }
    for (Int i = 0; i < p.DiagramCount(); ++i)
    {
        const PD_T& a = p.Diagram(i);
        const PD_T& b = q.Diagram(i);
        if (a.CrossingCount() != b.CrossingCount()) { return false; }
        if (a.CrossingCount() == 0) { continue; }
        const auto ca = a.LongMacLeodCode();
        const auto cb = b.LongMacLeodCode();
        if (ca.Size() != cb.Size() || !std::equal(ca.data(), ca.data() + ca.Size(), cb.data())) { return false; }
    }
    return true;
}

// ---- Results ----------------------------------------------------------------

struct Outcome
{
    Int crossings      = 0;   // total
    Int summands       = 0;   // diagrams with crossings
    Int proven_minimal = 0;
    Int stuck          = 0;   // summands not proven minimal
    Int stuck_crossings = 0;
    Int max_summand    = 0;
    std::string summand_list;   // sorted crossing counts, "3,3,7"
};

Outcome Summarize(const PDC_T& pdc)
{
    Outcome o;
    std::vector<Int> sizes;
    for (Int i = 0; i < pdc.DiagramCount(); ++i)
    {
        const PD_T& pd = pdc.Diagram(i);
        const Int c = pd.CrossingCount();
        if (c == 0) { continue; }
        ++o.summands;
        o.crossings += c;
        sizes.push_back(c);
        o.max_summand = std::max(o.max_summand, c);
        if (pd.ProvenMinimalQ()) { ++o.proven_minimal; }
        else                     { ++o.stuck; o.stuck_crossings += c; }
    }
    std::sort(sizes.begin(), sizes.end());
    for (std::size_t k = 0; k < sizes.size(); ++k)
    {
        o.summand_list += (k ? "," : "") + std::to_string(sizes[k]);
    }
    if (o.summand_list.empty()) { o.summand_list = "-"; }
    return o;
}

// log10|Δ| at five points of the unit circle, summed over the summands (the
// Alexander polynomial is multiplicative under connected sum), or nothing if
// a determinant fails. Every run on the same input must give the same
// fingerprint; the analysis checks that.
std::optional<std::vector<double>> FingerprintValues(const PDC_T& pdc)
{
#ifdef KNOODLE_USE_UMFPACK
    static const knoodle_test::LinkAlexander<std::complex<double>, Int> alexander;
    std::vector<double> sum(alexander.Args().size(), 0.0);
    for (Int i = 0; i < pdc.DiagramCount(); ++i)
    {
        const PD_T& pd = pdc.Diagram(i);
        if (pd.CrossingCount() == 0) { continue; }
        const auto v = alexander(pd);
        if (!v.ok) { return std::nullopt; }
        for (std::size_t j = 0; j < sum.size(); ++j) { sum[j] += v.logdet[j]; }
    }
    return sum;
#else
    (void)pdc;
    return std::nullopt;   // unreachable: Time() and ReaprTrials() refuse --fingerprint in this build
#endif
}

std::string Fingerprint(const PDC_T& pdc)
{
    const auto sum = FingerprintValues(pdc);
    if (!sum) { return "fail"; }
    std::string s;
    char buf[32];
    for (std::size_t j = 0; j < sum->size(); ++j)
    {
        std::snprintf(buf, sizeof buf, "%s%.6f", j ? "," : "", (*sum)[j]);
        s += buf;
    }
    return s;
}

// The same tolerance as test/cluster/study_report.py: 1e-5 in each number.
bool FingerprintsAgree(const std::vector<double>& a, const std::vector<double>& b)
{
    if (a.size() != b.size()) { return false; }
    for (std::size_t j = 0; j < a.size(); ++j)
    {
        if (!(std::abs(a[j] - b[j]) <= 1e-5)) { return false; }
    }
    return true;
}

// How flat an embedding is: its z extent over the smaller of its x and y
// extents. Reapr's `scaling` sets this directly (scaling = 1 makes it 1);
// `z_grid_size` = g gives g × (levels used) / min(width, height), which
// depends on the diagram. So this is the one axis both settings move along.
double Aspect(const Knoodle::Tensor2<Real, Int>& x)
{
    const Int n = x.Dim(0);
    if (n == 0) { return 0.0; }
    const Real* p = x.data();
    Real lo[3] = { p[0], p[1], p[2] }, hi[3] = { p[0], p[1], p[2] };
    for (Int i = 1; i < n; ++i)
    {
        for (int k = 0; k < 3; ++k)
        {
            lo[k] = std::min(lo[k], p[3 * i + k]);
            hi[k] = std::max(hi[k], p[3 * i + k]);
        }
    }
    return static_cast<double>(hi[2] - lo[2]) / static_cast<double>(std::min(hi[0] - lo[0], hi[1] - lo[1]));
}

// An embedding's shape on OrthoDraw's grid. Reapr puts every arc at z = scale ×
// level, with integer levels for the TV energies, so the level spacing is the
// smallest gap between distinct heights (the gap between consecutive levels).
struct EmbeddingShape
{
    double len_cells   = 0;   // longer horizontal extent, in grid cells
    double width_cells = 0;   // shorter horizontal extent
    Int    level_range = 0;   // level steps, (z extent) / spacing
    double cell_scale  = 1;   // the height scale S that makes the spacing one grid cell
};

EmbeddingShape ShapeOf(const Knoodle::Tensor2<Real, Int>& x, Reapr_T& reapr)   // Reapr::Settings() is not const
{
    const auto& od = reapr.Settings().ortho_draw_settings;
    if (od.x_grid_size != od.y_grid_size) { Die("zgrid: OrthoDraw's x and y grid sizes differ"); }
    const double grid = static_cast<double>(od.x_grid_size);
    EmbeddingShape sh;
    const Int n = x.Dim(0);
    if (n == 0) { return sh; }
    const Real* p = x.data();
    Real lo[2] = { p[0], p[1] }, hi[2] = { p[0], p[1] };
    std::vector<double> z(static_cast<std::size_t>(n));
    for (Int i = 0; i < n; ++i)
    {
        for (int k = 0; k < 2; ++k)
        {
            lo[k] = std::min(lo[k], p[3 * i + k]);
            hi[k] = std::max(hi[k], p[3 * i + k]);
        }
        z[static_cast<std::size_t>(i)] = p[3 * i + 2];
    }
    sh.len_cells   = std::max(hi[0] - lo[0], hi[1] - lo[1]) / grid;
    sh.width_cells = std::min(hi[0] - lo[0], hi[1] - lo[1]) / grid;
    std::sort(z.begin(), z.end());
    const double extent = z.back() - z.front();
    const double tol = 1e-9 * std::max(extent, 1.0);
    double spacing = 0;
    for (std::size_t i = 1; i < z.size(); ++i)
    {
        const double g = z[i] - z[i - 1];
        if (g > tol && (spacing == 0 || g < spacing)) { spacing = g; }
    }
    if (spacing > 0)
    {
        sh.level_range = static_cast<Int>(std::llround(extent / spacing));
        sh.cell_scale  = grid / spacing;
    }
    return sh;
}

PDC_T LoadOneDiagram(const std::string& path)
{
    PDC_T pdc = PDC_T::FromFile(path);
    if (pdc.DiagramCount() != 1) { Die(path + ": expected one diagram, found " + std::to_string(pdc.DiagramCount())); }
    return pdc;
}

std::string Stem(const std::string& path) { return fs::path(path).stem().string(); }

// ---- Modes --------------------------------------------------------------------

int GenEquilateral(const Options& o)
{
    const Int n     = o.Required<Int>("edges");
    const Int count = o.Required<Int>("count");
    const auto seed = o.Required<std::uint64_t>("seed");
    if (n < 3 || count < 0) { Die("need --edges >= 3 and --count >= 0"); }

    Sampler_T sampler { PRNG_T(seed) };
    std::vector<Real> p(static_cast<std::size_t>(3 * n));
    for (Int k = 0; k < count; ++k)
    {
        sampler.WriteRandomEquilateralPolygon(p.data(), n, {});
        std::cout << Tools::OutString::FromMatrix<Tools::Format::Matrix::TSV>(p.data(), n, Int(3)) << "\nk\n";
    }
    std::cout << std::flush;
    return std::cout ? 0 : 1;
}

int Project(const Options& o)
{
    const fs::path out_dir = o.Get("out-dir");
    if (out_dir.empty()) { Die("missing --out-dir"); }
    const auto seed = o.Required<std::uint64_t>("seed");
    const std::string family = o.Get("family", "-");
    fs::create_directories(out_dir);

    std::cout << "family\tfile\trecord\tvertices\tcrossings\tprojection_retries\tseconds\tpd_file\n";
    int status = 0;
    for (const std::string& file : o.files)
    {
        const std::vector<std::string> records = SplitRecords(ReadWholeFile(file));
        for (std::size_t r = 0; r < records.size(); ++r)
        {
            const double t0 = Now();
            Tools::InString in(records[r]);
            LinkEmb_T emb = LinkEmb_T::FromInString(in);
            if (emb.EdgeCount() == 0)
            {
                std::cerr << file << " record " << r + 1 << ": LinkEmbedding::FromInString refused it\n";
                status = 1;
                continue;
            }
            Reapr_T rotator = MakeReapr(Args_T{}, seed, Stream(Stem(file), r, 3));
            const auto x = Coordinates(emb);
            const int retries = ProjectRandom(emb, x, rotator);
            if (retries < 0)
            {
                std::cerr << file << " record " << r + 1 << ": no generic projection in 10 rotations\n";
                status = 1;
                continue;
            }
            emb.DeleteTree();
            PDC_T pdc(emb);
            const Int crossings = pdc.TotalCrossingCount();
            std::string pd_file = "-";
            if (crossings > 0)
            {
                pd_file = (out_dir / (Stem(file) + "_" + std::to_string(r + 1) + ".pd")).string();
                if (!pdc.WriteToFile(pd_file)) { Die("cannot write " + pd_file); }
            }
            std::cout << family << "\t" << file << "\t" << r + 1 << "\t" << emb.EdgeCount() << "\t"
                      << crossings << "\t" << retries << "\t" << Now() - t0 << "\t" << pd_file << "\n"
                      << std::flush;
        }
    }
    return status;
}

int Time(const Options& o)
{
    const std::vector<Config> configs = ReadConfigs(o.Get("configs"));
    const auto seed        = o.Required<std::uint64_t>("seed");
    const Int  relabelings = o.Number<Int>("relabelings", 3);
    const Int  warmups     = o.Number<Int>("warmups", 1);
    const std::string family = o.Get("family", "-");
    const bool fingerprintQ  = o.Has("fingerprint");
#ifndef KNOODLE_USE_UMFPACK
    if (fingerprintQ) { Die("--fingerprint needs the UMFPACK build (make simplify_study, not simplify_study_plain)"); }
#endif
    const fs::path stuck_dir = o.Get("write-stuck");
    std::vector<std::string> stuck_configs;
    {
        std::istringstream names(o.Get("stuck-config", configs.front().name));
        for (std::string name; std::getline(names, name, ',');)
        {
            if (std::none_of(configs.begin(), configs.end(), [&](const Config& c) { return c.name == name; }))
            {
                Die("--stuck-config: no configuration named " + name);
            }
            stuck_configs.push_back(name);
        }
    }

    // Stage D's options (docs/simplify-defaults-study.md, "Stage D"). Without
    // them, every configuration in the file's order, each over relabelings
    // 0..R-1, as before.
    const std::vector<std::size_t> order = ConfigOrder(o, configs.size());
    const bool passQ = o.Has("pass-phase");
    std::vector<Int> rels;
    if (o.Has("relabeling"))
    {
        const Int r = o.Number<Int>("relabeling", Int{0});
        if (r < 0) { Die("--relabeling: needs a relabeling number >= 0"); }
        rels.push_back(r);
    }
    else
    {
        for (Int r = 0; r < relabelings; ++r) { rels.push_back(r); }
    }
    if (passQ && rels.size() != 1) { Die("--pass-phase needs --relabeling R (one relabeling per process)"); }
    const std::string host = HostName();

    if (!o.Has("no-header"))
    {
        std::cout << "family\tfile\tconfig\trelabeling\tin_crossings\tout_crossings\tsummands"
                     "\tproven_minimal\tstuck\tstuck_crossings\tmax_summand\tsummand_list"
                     "\tseconds\tpeak_rss_mib\tfingerprint\tposition\tcpu_seconds\trun_peak_rss_mib\thost\n";
    }

    for (const std::string& file : o.files)
    {
        const PDC_T input = LoadOneDiagram(file);
        const PD_T& pd0 = input.Diagram(0);
        const std::string stem = Stem(file);

        // Untimed warm-up runs of the first configuration: the first Simplify
        // on a file is consistently slower (first-touch allocation), which
        // would otherwise count against whichever configuration comes first.
        for (Int w = 0; w < warmups; ++w)
        {
            PRNG_T relabel_rng(seed, Stream(stem, w, 4));
            PDC_T pdc(pd0.CreatePermutedRandom(relabel_rng));
            Reapr_T reapr = MakeReapr(configs[order.front()].args, seed, Stream(stem, w, 5));
            pdc.Simplify(reapr, configs[order.front()].args);
        }

        // One timed run of relabeling r under `args`, printed as `name` at
        // `position` (its place among this file's timed runs; 0 for the pass
        // phase). Returns the simplified complex.
        auto timed = [&](const std::string& name, const Args_T& args, Int r, Int position)
        {
            PRNG_T relabel_rng(seed, Stream(stem, r, 0));
            PDC_T pdc(pd0.CreatePermutedRandom(relabel_rng));
            Reapr_T reapr = MakeReapr(args, seed, Stream(stem, r, 1));

            const bool rss_resetQ = ResetPeakRSS();
            const double c0 = CpuSeconds();
            const double t0 = Now();
            pdc.Simplify(reapr, args);
            const double seconds = Now() - t0;
            const double cpu_seconds = CpuSeconds() - c0;
            const double run_peak = rss_resetQ ? RunPeakRSS_MiB() : -1.0;

            const Outcome out = Summarize(pdc);
            std::cout << family << "\t" << file << "\t" << name << "\t" << r << "\t"
                      << pd0.CrossingCount() << "\t" << out.crossings << "\t" << out.summands << "\t"
                      << out.proven_minimal << "\t" << out.stuck << "\t" << out.stuck_crossings << "\t"
                      << out.max_summand << "\t" << out.summand_list << "\t"
                      << seconds << "\t" << PeakRSS_MiB() << "\t"
                      << (fingerprintQ ? Fingerprint(pdc) : std::string("-")) << "\t"
                      << position << "\t" << cpu_seconds << "\t";
            if (run_peak >= 0) { std::cout << run_peak; } else { std::cout << "-"; }
            std::cout << "\t" << host << "\n" << std::flush;
            return pdc;
        };

        // The pass phase: Simplify with Reapr off, which no arm changes (the
        // solver and randomization keys reach only Reapr). Once untimed, as
        // the process's warm-up, then timed.
        if (passQ)
        {
            Args_T pass_args = configs[order.front()].args;
            pass_args.embedding_trials = 0;
            const Int r = rels.front();
            {
                PRNG_T relabel_rng(seed, Stream(stem, r, 0));
                PDC_T pdc(pd0.CreatePermutedRandom(relabel_rng));
                Reapr_T reapr = MakeReapr(pass_args, seed, Stream(stem, r, 1));
                pdc.Simplify(reapr, pass_args);
            }
            timed("pass_phase", pass_args, r, 0);
        }

        Int position = 0;
        for (const std::size_t ci : order)
        {
            const Config& c = configs[ci];
            for (const Int r : rels)
            {
                PDC_T pdc = timed(c.name, c.args, r, ++position);

                if (!stuck_dir.empty() && r == 0
                    && std::find(stuck_configs.begin(), stuck_configs.end(), c.name) != stuck_configs.end())
                {
                    const fs::path dir = stuck_dir / c.name;
                    fs::create_directories(dir);
                    Int k = 0;
                    for (Int i = 0; i < pdc.DiagramCount(); ++i)
                    {
                        const PD_T& pd = pdc.Diagram(i);
                        if (pd.CrossingCount() == 0 || pd.ProvenMinimalQ()) { continue; }
                        const fs::path out_file = dir / (stem + "_s" + std::to_string(++k) + ".pd");
                        if (!PDC_T(pd).WriteToFile(out_file)) { Die("cannot write " + out_file.string()); }
                    }
                }
            }
        }
    }
    return 0;
}

int ReaprTrials(const Options& o)
{
    const std::vector<Config> configs = ReadConfigs(o.Get("configs"));
    const auto seed        = o.Required<std::uint64_t>("seed");
    const Int  relabelings = o.Number<Int>("relabelings", 3);
    const Int  embeddings  = o.Number<Int>("embeddings", 4);
    const Int  rotations   = o.Number<Int>("rotations", 25);
    const std::string family = o.Get("family", "-");
    if (embeddings < 1 || rotations < 1) { Die("need --embeddings >= 1 and --rotations >= 1"); }
    const bool fingerprintQ  = o.Has("fingerprint");
#ifndef KNOODLE_USE_UMFPACK
    if (fingerprintQ) { Die("--fingerprint needs the UMFPACK build (make simplify_study, not simplify_study_plain)"); }
#endif
    const bool sharedQ = o.Has("shared-embeddings");
    if (sharedQ)
    {
        for (const Config& c : configs)
        {
            if (c.settings != configs[0].settings)
            {
                Die("--shared-embeddings: configuration " + c.name + " differs from " + configs[0].name
                    + " in more than directions=");
            }
        }
    }

    std::cout << "family\tfile\tconfig\trelabeling\tembedding\tin_crossings\tembed_seconds"
                 "\trotations_tried\tfirst_progress\trotation_seconds\tout_crossings\tout_summands"
                 "\tprojection_retries\taspect\tfp_checked\tfp_mismatches\tview_scale"
                 "\tlen_cells\twidth_cells\tlevel_range\n";

    for (const std::string& file : o.files)
    {
        const PDC_T input = LoadOneDiagram(file);
        const PD_T& pd0 = input.Diagram(0);
        const Int in_crossings = pd0.CrossingCount();
        const std::string stem = Stem(file);
        // Streams for the view directions. Stream() leaves only two bits for
        // its purpose, all taken, so these use a stem of their own.
        const std::string view_stem = stem + "#views";
        std::vector<double> fp_in;
        if (fingerprintQ)
        {
            auto f = FingerprintValues(input);
            if (!f) { Die(file + ": cannot fingerprint the input"); }
            fp_in = std::move(*f);
        }

        // Try up to `rotations` projections of one embedding under configuration
        // `c`, stop at the first that makes progress, and print the row.
        auto run = [&](const Config& c, Int r, Int e, LinkEmb_T& emb, const Knoodle::Tensor2<Real, Int>& x,
                       const EmbeddingShape& shape, double embed_seconds, Reapr_T& rotator, PRNG_T& dir_rng)
        {
            // Simplify each projection with the configuration's pass settings and
            // no Reapr, as Rattle does with SimplifyDiagrammatically. Ours runs
            // the pass phase to the end, so it can find progress that Rattle's
            // single non-exhaustive round would leave to the next round.
            Args_T pass_args = c.args;
            pass_args.embedding_trials = 0;

            Int tried = 0, first_progress = 0, retries = 0;
            Int fp_checked = 0, fp_mismatches = 0;
            double fp_seconds = 0;   // left out of rotation_seconds
            double view_scale = 0;   // of the projection that made progress
            Outcome out { .crossings = in_crossings, .summands = 1 };
            const double t1 = Now();
            while (tried < rotations && first_progress == 0)
            {
                ++tried;
                double s_used = 1;
                const int k = ProjectView(emb, x, rotator, c.dirs, tried, in_crossings, shape.cell_scale,
                                          dir_rng, s_used);
                if (k < 0) { Die(file + ": no generic projection in 10 rotations"); }
                retries += k;
                PDC_T pnew(emb);
                pnew.Simplify(pass_args);
                const Outcome o_new = Summarize(pnew);
                if (fingerprintQ)
                {
                    // Every projection tried, not only the ones that make progress.
                    const double tf = Now();
                    ++fp_checked;
                    const auto f = FingerprintValues(pnew);
                    if (!f || !FingerprintsAgree(fp_in, *f))
                    {
                        ++fp_mismatches;
                        std::cerr << "fingerprint mismatch: " << file << " config " << c.name
                                  << " relabeling " << r << " embedding " << e << " rotation " << tried
                                  << ": " << Fingerprint(input) << " -> " << Fingerprint(pnew)
                                  << " (" << o_new.summand_list << " crossings)\n";
                    }
                    fp_seconds += Now() - tf;
                }
                if (o_new.crossings < in_crossings || o_new.summands > 1)
                {
                    first_progress = tried;
                    out = o_new;
                    view_scale = s_used;
                }
            }
            const double rotation_seconds = Now() - t1 - fp_seconds;

            std::cout << family << "\t" << file << "\t" << c.name << "\t" << r << "\t" << e << "\t"
                      << in_crossings << "\t" << embed_seconds << "\t" << tried << "\t"
                      << first_progress << "\t" << rotation_seconds << "\t" << out.crossings << "\t"
                      << out.summands << "\t" << retries << "\t" << Aspect(x) << "\t"
                      << (fingerprintQ ? std::to_string(fp_checked) : std::string("-")) << "\t"
                      << (fingerprintQ ? std::to_string(fp_mismatches) : std::string("-")) << "\t";
            if (first_progress > 0) { std::cout << view_scale; } else { std::cout << "-"; }
            std::cout << "\t" << shape.len_cells << "\t" << shape.width_cells << "\t" << shape.level_range
                      << "\n" << std::flush;
        };

        for (Int r = 0; r < relabelings; ++r)
        {
            PRNG_T relabel_rng(seed, Stream(stem, r, 0));
            const PD_T pd = pd0.CreatePermutedRandom(relabel_rng);

            if (sharedQ)
            {
                // One embedding per (relabeling, e), tried under every
                // configuration with equally seeded generators, so that the
                // configurations differ only in how they turn the same random
                // numbers into view directions (common random numbers).
                Reapr_T reapr = MakeReapr(configs[0].args, seed, Stream(stem, r, 2));
                for (Int e = 0; e < embeddings; ++e)
                {
                    const double t0 = Now();
                    LinkEmb_T emb = reapr.Embedding(pd);
                    const auto x = Coordinates(emb);
                    const double embed_seconds = Now() - t0;
                    const EmbeddingShape shape = ShapeOf(x, reapr);
                    const auto es = static_cast<std::uint64_t>(r * embeddings + e);
                    for (const Config& c : configs)
                    {
                        Reapr_T rotator = MakeReapr(c.args, seed, Stream(view_stem, es, 1));
                        PRNG_T dir_rng(seed, Stream(view_stem, es, 0));
                        run(c, r, e, emb, x, shape, embed_seconds, rotator, dir_rng);
                    }
                }
                continue;
            }

            for (const Config& c : configs)
            {
                Reapr_T reapr = MakeReapr(c.args, seed, Stream(stem, r, 2));
                PRNG_T dir_rng(seed, Stream(view_stem, r, 0));   // view directions, unless `reapr`
                for (Int e = 0; e < embeddings; ++e)
                {
                    const double t0 = Now();
                    LinkEmb_T emb = reapr.Embedding(pd);
                    const auto x = Coordinates(emb);
                    const double embed_seconds = Now() - t0;
                    run(c, r, e, emb, x, ShapeOf(x, reapr), embed_seconds, reapr, dir_rng);
                }
            }
        }
    }
    return 0;
}

// The claim behind `directions=`: the embedding at `scaling` = s, rotated by R
// and projected, is the same oriented diagram as the embedding at `scaling` = 1
// viewed along D_s⁻¹ Rᵀ e_z. With OrthoDraw's randomness off, check both that
// the two embeddings differ only by z → s z, and that the two projections agree.
int Equivalence(const Options& o)
{
    const auto seed      = o.Required<std::uint64_t>("seed");
    const Int  rotations = o.Number<Int>("rotations", 20);
    auto positive_list = [&](const std::string& key, const std::string& fallback)
    {
        std::vector<double> v;
        std::istringstream list(o.Get(key, fallback));
        for (std::string t; std::getline(list, t, ',');)
        {
            double x = 0;
            if (!ParseNumber(t, x) || !(x > 0)) { Die("--" + key + ": not a positive number: " + t); }
            v.push_back(x);
        }
        return v;
    };
    const std::vector<double> scalings = positive_list("scalings", "0.001,0.01,0.1,3");
    const std::vector<double> zgrids   = positive_list("zgrids", "0.5,1,2,4");

    std::cout << "file\tin_crossings\tscaling\tcoords_same\tmax_rel_z_error\tprojections\tsame_diagram"
                 "\tsame_R_Ds\tmin_crossings\tmax_crossings\n";
    int status = 0;
    for (const std::string& file : o.files)
    {
        const PDC_T input = LoadOneDiagram(file);
        const PD_T& pd = input.Diagram(0);
        const std::string stem = Stem(file);

        Args_T a;
        a.permute_randomQ          = false;
        a.randomize_bends          = 0;
        a.randomize_virtual_edgesQ = false;
        a.scaling                  = 1;
        Reapr_T r1 = MakeReapr(a, seed, Stream(stem + "#equivalence", 0, 0));
        LinkEmb_T e1 = r1.Embedding(pd);
        const auto x1 = Coordinates(e1);
        double z1_max = 0;
        for (Int i = 0; i < x1.Dim(0); ++i) { z1_max = std::max(z1_max, std::abs(x1.data()[3 * i + 2])); }

        // The embedding built with `as` must be the scaling-1 embedding with z
        // multiplied by s, and project to the same diagrams.
        // Numbers in labels as the stream prints them (0.001, not 0.001000).
        auto num = [](double v) { std::ostringstream t; t << v; return t.str(); };
        auto check = [&](const std::string& label, const Args_T& as, double s)
        {
            Reapr_T rs = MakeReapr(as, seed, Stream(stem + "#equivalence", 0, 0));
            LinkEmb_T es = rs.Embedding(pd);
            const auto xs = Coordinates(es);

            bool coords_same = (xs.Dim(0) == x1.Dim(0));
            double z_err = 0;
            for (Int i = 0; coords_same && i < xs.Dim(0); ++i)
            {
                const Real* p = xs.data() + 3 * i;
                const Real* q = x1.data() + 3 * i;
                coords_same = (p[0] == q[0]) && (p[1] == q[1]);
                z_err = std::max(z_err, std::abs(p[2] - s * q[2]) / (s * std::max(z1_max, 1.0)));
            }

            Reapr_T rot = MakeReapr(Args_T{}, seed, Stream(stem + "#equivalence", 0, 1));
            Int projections = 0, same = 0, same_rds = 0, cmin = -1, cmax = -1;
            for (Int k = 0; coords_same && k < rotations; ++k)
            {
                const auto R = rot.RandomRotation();
                es.SetTransformationMatrix(R);
                es.template ReadVertexCoordinates<true>(xs.data());
                if (es.RequireIntersections() != 0) { continue; }
                std::array<double, 3> w { R[2][0], R[2][1], R[2][2] / s };
                const double n = std::sqrt(w[0] * w[0] + w[1] * w[1] + w[2] * w[2]);
                for (double& c : w) { c /= n; }
                e1.SetTransformationMatrix(ViewRotation(w));
                e1.template ReadVertexCoordinates<true>(x1.data());
                if (e1.RequireIntersections() != 0) { continue; }
                ++projections;
                PDC_T ps(es), p1(e1);
                const Int c = ps.CrossingCount();
                cmin = (cmin < 0) ? c : std::min(cmin, c);
                cmax = std::max(cmax, c);
                if (SameDiagrams(ps, p1)) { ++same; }
                // What reapr:S does: R·D_s on the scaling-1 embedding.
                auto RDs = R;
                for (int i = 0; i < 3; ++i) { RDs[i][2] *= s; }
                e1.SetTransformationMatrix(RDs);
                e1.template ReadVertexCoordinates<true>(x1.data());
                if (e1.RequireIntersections() != 0) { continue; }
                PDC_T p2(e1);
                if (SameDiagrams(ps, p2)) { ++same_rds; }
            }
            if (!coords_same || same != projections || same_rds != projections) { status = 1; }
            std::cout << file << "\t" << pd.CrossingCount() << "\t" << label << "\t" << (coords_same ? 1 : 0) << "\t"
                      << z_err << "\t" << projections << "\t" << same << "\t" << same_rds << "\t" << cmin << "\t" << cmax
                      << "\n" << std::flush;
        };

        for (const double s : scalings)
        {
            Args_T as = a;
            as.scaling = s;
            check(num(s), as, s);
        }
        // zgrid:G: Reapr's own z_grid_size against the S that the harness
        // computes from the scaling-1 embedding.
        const EmbeddingShape shape = ShapeOf(x1, r1);
        const double grid = static_cast<double>(r1.Settings().ortho_draw_settings.x_grid_size);
        for (const double g : zgrids)
        {
            const double zg = g * grid;
            if (zg != std::round(zg)) { Die("--zgrids: " + num(g) + " × grid " + num(grid) + " is not an integer"); }
            Args_T as = a;
            as.z_grid_size = static_cast<Int>(zg);
            check("zgrid:" + num(g), as, g * shape.cell_scale);
        }
    }
    return status;
}

// FNV-1a, 64 bits, over the bytes of n doubles.
std::uint64_t HashDoubles(const Real* x, std::size_t n)
{
    std::uint64_t h = 14695981039346656037ull;
    const auto* b = reinterpret_cast<const unsigned char*>(x);
    for (std::size_t i = 0; i < n * sizeof(Real); ++i)
    {
        h ^= b[i];
        h *= 1099511628211ull;
    }
    return h;
}

int EmbedCheck(const Options& o)
{
    const std::vector<Config> configs = ReadConfigs(o.Get("configs"));
    const auto seed       = o.Required<std::uint64_t>("seed");
    const Int  embeddings = o.Number<Int>("embeddings", 3);
    if (embeddings < 1) { Die("need --embeddings >= 1"); }

    const std::vector<std::size_t> order = ConfigOrder(o, configs.size());

    if (!o.Has("no-header"))
    {
        std::cout << "file\tconfig\tembedding\tin_crossings\tedges\tembed_seconds\thash\tposition\tcpu_seconds\n";
    }
    for (const std::string& file : o.files)
    {
        const PDC_T input = LoadOneDiagram(file);
        PD_T pd = input.Diagram(0);
        // As Rattle does: Reapr's Embedding needs a compressed diagram when
        // permute_randomQ is false (src/PlanarDiagramComplex/Simplify.hpp).
        pd.Compress();
        const std::string stem = Stem(file);
        Int position = 0;
        for (const std::size_t ci : order)
        {
            const Config& c = configs[ci];
            ++position;
            Reapr_T reapr = MakeReapr(c.args, seed, Stream(stem, 0, 2));
            for (Int e = 0; e < embeddings; ++e)
            {
                const double c0 = CpuSeconds();
                const double t0 = Now();
                LinkEmb_T emb = reapr.Embedding(pd);
                const auto x = Coordinates(emb);
                const double seconds = Now() - t0;
                const double cpu_seconds = CpuSeconds() - c0;
                char hex[17];
                std::snprintf(hex, sizeof hex, "%016llx",
                              static_cast<unsigned long long>(HashDoubles(x.data(), static_cast<std::size_t>(emb.EdgeCount()) * 3)));
                std::cout << file << "\t" << c.name << "\t" << e << "\t" << pd.CrossingCount() << "\t"
                          << emb.EdgeCount() << "\t" << seconds << "\t" << hex << "\t"
                          << position << "\t" << cpu_seconds << "\n" << std::flush;
            }
        }
    }
    return 0;
}

} // namespace

int main(int argc, char** argv)
{
    const Options o = ParseCommandLine(argc, argv);
    if (o.mode == "gen-equilateral") { return GenEquilateral(o); }
    if (o.mode == "project")         { return Project(o); }
    if (o.mode == "time")            { return Time(o); }
    if (o.mode == "reapr")           { return ReaprTrials(o); }
    if (o.mode == "equivalence")     { return Equivalence(o); }
    if (o.mode == "embed-check")     { return EmbedCheck(o); }
    Die("unknown mode " + o.mode + " (gen-equilateral, project, time, reapr, equivalence, embed-check)");
}
