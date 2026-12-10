/**
 * @file simplify_study.cpp
 * @brief The harness for the Simplify options study (docs/simplify-defaults-study.md).
 *
 * Four modes. Each prints one TSV row per measurement to stdout, with a header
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
 *                       [--fingerprint] PDFILE...
 *       Stages A and C. For each PD file, configuration and relabeling: relabel
 *       the diagram at random, run PlanarDiagramComplex::Simplify with that
 *       configuration and a seeded Reapr, and report the time and the result.
 *       Each file first gets --warmups untimed runs of the first configuration.
 *       --write-stuck writes, from relabeling 0 of each configuration named
 *       in --stuck-config (default: the first one), every summand that ended
 *       not proven minimal, as DIR/<config>/<file stem>_s<k>.pd: the stuck
 *       corpora for Stage B. Configurations with Reapr budgets of 1, 2, 4
 *       and 8 embeddings give stuck diagrams from several depths of the
 *       Reapr chain (docs/simplify-defaults-study.md, section 5).
 *
 *   simplify_study reapr --configs CFG --seed S [--relabelings 3]
 *                        [--embeddings 4] [--rotations 25] [--family F] PDFILE...
 *       Stage B, on stuck diagrams. For each PD file, configuration,
 *       relabeling and embedding: build one Reapr embedding, then try up to
 *       --rotations random projections of it, simplifying each without Reapr,
 *       and stop at the first that makes progress. Reports the embedding time,
 *       which rotation made progress (0 if none) and the time the rotations
 *       took, so p(R) and the time to progress can be read off for every R up
 *       to --rotations.
 *
 * Configuration file: one configuration per line, `name key=value ...`, with
 * `#` comments. Unset keys keep the library defaults (Simplify_Args_T{}).
 * Keys: local_opt_level, compress_initialQ, compressQ, compression_threshold,
 * permute_randomQ, scaling, z_grid_size, randomize_bends,
 * randomize_virtual_edgesQ, energy (TV, TV_MCF, Dirichlet, Bending, Height,
 * TV_CLP), compaction_method (TopologicalNumbering, TopologicalOrdering,
 * Length_MCF, Length_CLP, AreaAndLength_CLP), embedding_trials,
 * rotation_trials, disconnectQ, splitQ, rerouteQ, canonicalizeQ.
 * Booleans are 0/1 or false/true.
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

#include <algorithm>
#include <complex>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <map>
#include <optional>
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
    static const std::vector<std::string> kFlags = { "fingerprint" };

    if (argc < 2) { Die("usage: simplify_study {gen-equilateral|project|time|reapr} [options] [files]"); }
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
            o.values[k] = argv[++i];
        }
        else
        {
            o.files.push_back(a);
        }
    }
    return o;
}

// ---- Configurations ---------------------------------------------------------

struct Config
{
    std::string name;
    Args_T      args;
};

std::optional<Energy_T> ParseEnergy(std::string_view s)
{
    if (s == "TV")        { return Energy_T::TV; }
    if (s == "TV_MCF")    { return Energy_T::TV_MCF; }
    if (s == "TV_CLP")    { return Energy_T::TV_CLP; }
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
            if (eq == std::string::npos
                || !SetKey(c.args, std::string_view(kv).substr(0, eq), std::string_view(kv).substr(eq + 1)))
            {
                Die(path + ":" + std::to_string(line_number) + ": bad setting " + kv);
            }
        }
        for (const Config& d : configs)
        {
            if (d.name == c.name) { Die(path + ":" + std::to_string(line_number) + ": repeated name " + c.name); }
        }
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
        .ortho_draw_settings = {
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
// configuration.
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
// Alexander polynomial is multiplicative under connected sum). Every run on
// the same input must give the same fingerprint; the analysis checks that.
std::string Fingerprint(const PDC_T& pdc)
{
#ifdef KNOODLE_USE_UMFPACK
    static const knoodle_test::LinkAlexander<std::complex<double>, Int> alexander;
    std::vector<double> sum(alexander.Args().size(), 0.0);
    for (Int i = 0; i < pdc.DiagramCount(); ++i)
    {
        const PD_T& pd = pdc.Diagram(i);
        if (pd.CrossingCount() == 0) { continue; }
        const auto v = alexander(pd);
        if (!v.ok) { return "fail"; }
        for (std::size_t j = 0; j < sum.size(); ++j) { sum[j] += v.logdet[j]; }
    }
    std::string s;
    char buf[32];
    for (std::size_t j = 0; j < sum.size(); ++j)
    {
        std::snprintf(buf, sizeof buf, "%s%.6f", j ? "," : "", sum[j]);
        s += buf;
    }
    return s;
#else
    (void)pdc;
    return "-";   // unreachable: Time() refuses --fingerprint in this build
#endif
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

    std::cout << "family\tfile\tconfig\trelabeling\tin_crossings\tout_crossings\tsummands"
                 "\tproven_minimal\tstuck\tstuck_crossings\tmax_summand\tsummand_list"
                 "\tseconds\tpeak_rss_mib\tfingerprint\n";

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
            Reapr_T reapr = MakeReapr(configs.front().args, seed, Stream(stem, w, 5));
            pdc.Simplify(reapr, configs.front().args);
        }

        for (const Config& c : configs)
        {
            for (Int r = 0; r < relabelings; ++r)
            {
                PRNG_T relabel_rng(seed, Stream(stem, r, 0));
                PDC_T pdc(pd0.CreatePermutedRandom(relabel_rng));
                Reapr_T reapr = MakeReapr(c.args, seed, Stream(stem, r, 1));

                const double t0 = Now();
                pdc.Simplify(reapr, c.args);
                const double seconds = Now() - t0;

                const Outcome out = Summarize(pdc);
                std::cout << family << "\t" << file << "\t" << c.name << "\t" << r << "\t"
                          << pd0.CrossingCount() << "\t" << out.crossings << "\t" << out.summands << "\t"
                          << out.proven_minimal << "\t" << out.stuck << "\t" << out.stuck_crossings << "\t"
                          << out.max_summand << "\t" << out.summand_list << "\t"
                          << seconds << "\t" << PeakRSS_MiB() << "\t"
                          << (fingerprintQ ? Fingerprint(pdc) : std::string("-")) << "\n" << std::flush;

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

    std::cout << "family\tfile\tconfig\trelabeling\tembedding\tin_crossings\tembed_seconds"
                 "\trotations_tried\tfirst_progress\trotation_seconds\tout_crossings\tout_summands"
                 "\tprojection_retries\n";

    for (const std::string& file : o.files)
    {
        const PDC_T input = LoadOneDiagram(file);
        const PD_T& pd0 = input.Diagram(0);
        const Int in_crossings = pd0.CrossingCount();
        const std::string stem = Stem(file);
        for (const Config& c : configs)
        {
            // Simplify each projection with the configuration's pass settings and
            // no Reapr, as Rattle does with SimplifyDiagrammatically. Ours runs
            // the pass phase to the end, so it can find progress that Rattle's
            // single non-exhaustive round would leave to the next round.
            Args_T pass_args = c.args;
            pass_args.embedding_trials = 0;

            for (Int r = 0; r < relabelings; ++r)
            {
                PRNG_T relabel_rng(seed, Stream(stem, r, 0));
                const PD_T pd = pd0.CreatePermutedRandom(relabel_rng);
                Reapr_T reapr = MakeReapr(c.args, seed, Stream(stem, r, 2));

                for (Int e = 0; e < embeddings; ++e)
                {
                    const double t0 = Now();
                    LinkEmb_T emb = reapr.Embedding(pd);
                    const auto x = Coordinates(emb);
                    const double embed_seconds = Now() - t0;

                    Int tried = 0, first_progress = 0, retries = 0;
                    Outcome out { .crossings = in_crossings, .summands = 1 };
                    const double t1 = Now();
                    while (tried < rotations && first_progress == 0)
                    {
                        ++tried;
                        const int k = ProjectRandom(emb, x, reapr);
                        if (k < 0) { Die(file + ": no generic projection in 10 rotations"); }
                        retries += k;
                        PDC_T pnew(emb);
                        pnew.Simplify(pass_args);
                        const Outcome o_new = Summarize(pnew);
                        if (o_new.crossings < in_crossings || o_new.summands > 1)
                        {
                            first_progress = tried;
                            out = o_new;
                        }
                    }
                    const double rotation_seconds = Now() - t1;

                    std::cout << family << "\t" << file << "\t" << c.name << "\t" << r << "\t" << e << "\t"
                              << in_crossings << "\t" << embed_seconds << "\t" << tried << "\t"
                              << first_progress << "\t" << rotation_seconds << "\t" << out.crossings << "\t"
                              << out.summands << "\t" << retries << "\n" << std::flush;
                }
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
    Die("unknown mode " + o.mode + " (gen-equilateral, project, time, reapr)");
}
