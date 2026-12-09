#pragma once
// Staging implementation of the KLUT identify protocol (docs/klut-identify-design.md).
// Lives in test/ (ours) for now; to be ported into src/ by Henrik, where the
// std::vector<PD_T> worklist becomes the PDC-as-worklist using PDC::Pop() (his
// impl) to avoid the boundary copies marked "// copy (Pop() will move)" below.
//
// The protocol: decompose the input into prime candidates (pass-only Simplify,
// canonicalize OFF — the hot-path optimization, verified safe), look each up; if
// not found, escalate Reapr (which also splits any under-decomposed composite).
// Reapr is reused across calls. Lookups are reentrant (own buffer) so the routine
// is thread-safe given a per-thread Reapr.
#include "../Knoodle.hpp"
#include <array>
#include <cstdint>
#include <utility>
#include <vector>

namespace klut_identify {

using Int     = std::int64_t;
using Real    = double;
using PDC_T   = Knoodle::PlanarDiagramComplex<Int>;
using PD_T    = PDC_T::PD_T;
using Reapr_T = Knoodle::Reapr<Real, Int>;
using Klut    = Knoodle::Klut;
using Code    = Klut::CodeInt;
using Size_T  = Knoodle::Size_T;

struct IdentifyParams
{
    Size_T n0     = 1;    // initial embedding_trials for the Reapr escalation
    Size_T cap    = 4;    // max escalation rounds per candidate. Rounds beyond
                          // `base` are BANDED (see deep_cx): they only run while
                          // the stalled diagram is near table range, so raising
                          // cap does not tax genuinely irreducible diagrams.
                          // (2026-08: cap=2 unbanded missed ~0.5% of in-table
                          // knots on census workloads; banded cap=4 recovers
                          // them at ~cap=2 cost.)
    Size_T base   = 2;    // escalation rounds always run, regardless of size
                          // (= the old tuned cap)
    Int    deep_cx = static_cast<Int>(Klut::max_crossing_count) + Int(3);
                          // rounds base..cap run only while the current stalled
                          // diagram has <= deep_cx crossings: a fixpoint close
                          // to table range plausibly hides a table knot (every
                          // recovered production miss stalled at 12-15); one
                          // far above it does not.
    Size_T rot    = 5;    // rotation_trials (reprojections) per embedding during escalation
                          // (tuned via klut_bench: ~all of rot=1's speed, 5x the margin)
    Int    max_cx = static_cast<Int>(Klut::max_crossing_count);  // 13

    // Seed-Simplify knobs (klut_bench's --seed-local-opt, --seed-local-opt-min-cx,
    // --seed-reroute). Below seed_local_opt_min_cx crossings the defaults are
    // the tuned small-diagram hot path: reroute, no local pass.
    //
    // Finding (2026-07, klut_bench): a local-only seed (seed_reroute=false,
    // seed_local_opt=4) beats the reroute seed only on trivially small diagrams
    // (~<=5 crossings: +15..32% at 3-4 crossings), and loses above that as local
    // moves stall and force Reapr escalation. Re-measured 2026-12 on the
    // klut_bench pool (6-24 crossings): adding R1+R2 to the reroute seed costs
    // +17% identify time, all local patterns +36% plus Reapr escalations.
    // (Level 4 could change the knot type from 2026-07-25 until e4ebccc3,
    // 2026-08-15: GitHub issue #33, now guarded by test/local_moves_check. The
    // July level-4 numbers above were measured in that window.)
    //
    // Large inputs are the other way round (2026-12, from a 33M-vertex
    // Clisby-smoothed polygon): on its 9.5M-crossing diagram the reroute
    // seed with no local pass took ~100 s against ~2 s with R1+R2 first, and the
    // gap grows with size on such kinky polygons (1.4x at 6k crossings, 8x at
    // 850k). On random-walk and lattice knots of 100k+ crossings the pass is
    // neutral. So the seed runs R1+R2 from seed_local_opt_min_cx crossings up,
    // and stays exactly as tuned (no local pass) below that.
    Size_T seed_local_opt = 2;  // local_opt_level for the seed on inputs of at least
                                // seed_local_opt_min_cx crossings: 0=off, 1=R1,
                                // 2=R1+R2 (default), 4=all local patterns.
    Int    seed_local_opt_min_cx = 10000;  // smaller inputs get local_opt_level 0.
                                // 0 = apply seed_local_opt at every size. Keep equal
                                // to knoodlesimplify's kLocalPassMinCrossings.
    bool   seed_reroute = true; // rerouteQ for the seed. false + seed_local_opt>0 = a
                                // local-only seed (no Dijkstra reroute).
};

struct Summand
{
    enum class Kind { Identified, Unidentified, Error };
    Kind             kind = Kind::Error;
    Klut::ID_T       id   = Klut::not_found;   // Identified: table id
    Int              crossings = 0;            // Unidentified / Error
    std::vector<Int> pd_code;                  // Unidentified / Error: flattened signed PD code
                                               // (5 cols/crossing) -- standard, lossless, for
                                               // offline analysis of what we could not identify
};

struct IdentifyResult
{
    enum class Status { Knot, LinkOutOfScope };
    Status               status = Status::Knot;
    std::vector<Summand> summands;        // status==Knot && empty  =>  the unknot
    bool                 component_error = false;  // Simplify changed component count (a bug)
    Size_T               reapr_calls = 0;          // escalation Simplify invocations (diagnostic)
    // A subtable failed to load (the lookup returned Klut::error): the table,
    // not the diagram, is at fault. Identify stops at once, so `summands` is
    // incomplete and must not be reported as an answer. Before this flag, the
    // error was treated as a miss, escalated, and came back as NotFound.
    bool                 table_error = false;
    Int                  table_error_crossings = 0;  // the subtable that failed
};

namespace detail
{
    inline bool Found(Klut::ID_T id)
    { return id != Klut::not_found && id != Klut::error && id != Klut::invalid; }

    // Reentrant lookup: write D's (canonical-by-construction) MacLeod code into a
    // local buffer and probe the table. {crossings, id}; not_found unless D is a
    // single-component knot with 3..max_cx crossings whose code is a key.
    inline std::pair<Int, Klut::ID_T>
    Lookup(Klut& table, const PD_T& D, Int max_cx)
    {
        if( !D.ValidQ() || D.LinkComponentCount() != Int(1) ) { return {Int(0), Klut::not_found}; }
        const Int c = D.CrossingCount();
        if( c < Int(3) || c > max_cx ) { return {c, Klut::not_found}; }
        std::array<Code, Klut::max_crossing_count> buf{};
        D.template WriteMacLeodCode<Code>(buf.data());
        auto [cc, id] = table.FindID(buf.data(), c);
        (void)cc;
        return {c, id};
    }
}

// Reusing core: the caller owns the scratch PDCs `work` (which holds the input
// diagram(s) on entry) and `temp`, plus the result `R`; all three are reset here
// and their heap capacity is reused across calls. This is the firehose path --
// it amortizes the scratch/result allocations over many identifications. Diagrams
// move between `work` and the one-candidate scratch `temp` via Pop()/Push() (no
// copies); `temp` holds exactly one candidate at a time and is Simplified in
// place during escalation. On return `work` and `temp` are empty (ready to reuse).
inline void
IdentifyInto(Klut& table, PDC_T& work, PDC_T& temp, Reapr_T& reapr,
             IdentifyResult& R, IdentifyParams q = {})
{
    using detail::Found; using detail::Lookup;

    R.summands.clear();                            // keep the vector's capacity
    R.status          = IdentifyResult::Status::Knot;
    R.component_error = false;
    R.reapr_calls     = Size_T{0};
    R.table_error     = false;
    R.table_error_crossings = Int(0);

    // Klut::error means the subtable for c crossings failed to load. Stop:
    // record it, leave both scratch complexes empty as promised, and return.
    auto table_failed = [&R, &work, &temp](Int c) {
        R.table_error = true;
        R.table_error_crossings = c;
        work.Clear();
        temp.Clear();
    };

    // Push()/Pop()/Clear() are lock-guarded: on a locked complex they do nothing
    // and warn, because they cannot verify that arc colors stay consistent
    // across the edit. Moving whole diagrams between two complexes we own keeps
    // each diagram's colors intact, so it is the sanctioned use -- and without
    // unlocking, the `while (work.DiagramCount() > 0)` drain loop below never
    // makes progress and spins forever.
    work.Unlock();
    temp.Unlock();

    temp.Clear();

    // ColorCount()==0 means work arrived with no diagrams at all (e.g. a bare
    // 's' unknot summand, which never reaches `work` in the first place --
    // see knoodleidentify.cpp's ReadKnot/unknot_colors split) -- there is
    // nothing to identify, but that is the unknot, not a link. Leave
    // R.status at its default (Knot) and R.summands empty so the caller's
    // own "no summands -> unknot" handling applies, instead of misreporting
    // it as LinkOutOfScope alongside genuine multi-component (>=2 colors)
    // input.
    if( work.ColorCount() == Int(0) ) { work.Clear(); return; }

    if( work.ColorCount() != Int(1) )              // a link (or multi-component) -> out of scope
    { R.status = IdentifyResult::Status::LinkOutOfScope; work.Clear(); return; }

    // Seed: pass-only decomposition, canonicalize OFF (hot path).
    {
        PDC_T::Simplify_Args_T a{};
        a.embedding_trials = Size_T{0};
        a.canonicalizeQ    = false;
        a.local_opt_level  = (work.TotalCrossingCount() >= q.seed_local_opt_min_cx)
                           ? static_cast<Knoodle::UInt8>(q.seed_local_opt)   // large input: R1+R2
                           : Knoodle::UInt8(0);                              // small: as tuned
        a.rerouteQ         = q.seed_reroute;                                 // default true: no-op
        work.Simplify(reapr, a);
        if( work.ColorCount() != Int(1) ) { R.component_error = true; }  // pass-reduce must preserve components
    }

    auto record_terminal = [&R, &q](const PD_T& D) {   // cap exhausted -> Unidentified / Error
        Summand s;
        s.crossings = D.CrossingCount();
        if( D.ValidQ() && D.LinkComponentCount() == Int(1) )
        {
            PD_T pd(D);   // PDCode is non-const
            auto code = pd.template PDCode<Int, {.signQ = true, .colorQ = false}>();
            const Int c = pd.CrossingCount();
            s.pd_code.reserve(static_cast<std::size_t>(5 * c));
            for( Int i = 0; i < c; ++i )
                for( int j = 0; j < 5; ++j ) { s.pd_code.push_back(code(i,j)); }
        }
        s.kind = (s.crossings > q.max_cx) ? Summand::Kind::Unidentified : Summand::Kind::Error;
        R.summands.push_back(std::move(s));
    };

    while( work.DiagramCount() > Int(0) )
    {
        temp.Push( work.Pop() );                   // MOVE one candidate into temp
        bool done = false;

        // (1) cheap path: look up the pass-reduced (un-canonicalized) candidate.
        {
            const PD_T& D = temp.Diagram(0);
            if( !D.ValidQ() || D.CrossingCount() == Int(0) ) { temp.Clear(); continue; }  // unknot/invalid -> drop
            auto [c, id] = Lookup(table, D, q.max_cx);
            if( id == Klut::error ) { table_failed(c); return; }
            if( Found(id) ) { R.summands.push_back(Summand{Summand::Kind::Identified, id, c, {}}); temp.Clear(); continue; }
        }

        // (2) escalate Reapr in place on temp (also splits an under-decomposed composite).
        Size_T n = q.n0;
        for( Size_T att = 0; att < q.cap && !done; ++att )
        {
            // Banded deep rounds: past q.base, keep escalating only while the
            // stalled diagram is near table range (see IdentifyParams::deep_cx).
            if( att >= q.base
                && temp.Diagram(0).CrossingCount() > q.deep_cx ) { break; }

            PDC_T::Simplify_Args_T a{};
            a.embedding_trials = n;                // escalation: canonicalize default (immaterial; Reapr swamps)
            a.rotation_trials  = q.rot;            // reprojections per embedding (tunable)
            ++R.reapr_calls;
            temp.Simplify(reapr, a);

            if( temp.ColorCount() != Int(1) )      // Simplify changed component count -> bug
            { R.component_error = true; done = true; break; }

            if( temp.DiagramCount() > Int(1) )     // composite revealed -> requeue the pieces (MOVE)
            { while( temp.DiagramCount() > Int(0) ) { work.Push( temp.Pop() ); } done = true; break; }

            const PD_T& D = temp.Diagram(0);
            if( D.CrossingCount() == Int(0) ) { done = true; break; }   // reduced away -> drop
            auto [c, id] = Lookup(table, D, q.max_cx);
            if( id == Klut::error ) { table_failed(c); return; }
            if( Found(id) ) { R.summands.push_back(Summand{Summand::Kind::Identified, id, c, {}}); done = true; break; }
            if( n < Size_T(64) ) { n *= Size_T(2); }  // escalate (schedule to be tuned via klut_bench)
        }
        if( done ) { temp.Clear(); continue; }

        // (3) cap exhausted.
        record_terminal( temp.Diagram(0) );
        temp.Clear();
    }
}

// Signature 1: caller supplies (and tunes) the Reapr. Owning convenience wrapper
// over IdentifyInto -- allocates fresh scratch per call. Use IdentifyInto in a
// firehose loop to reuse scratch across calls.
inline IdentifyResult
Identify(Klut& table, PDC_T P, Reapr_T& reapr, IdentifyParams q = {})
{
    IdentifyResult R;
    PDC_T work = std::move(P);
    PDC_T temp;
    IdentifyInto(table, work, temp, reapr, R, q);
    return R;
}

// Signature 2: build a Reapr with our tuned defaults (settled via klut_bench).
inline IdentifyResult
Identify(Klut& table, PDC_T P, IdentifyParams q = {})
{
    Reapr_T reapr{};   // TODO: plug in tuned Reapr settings once the klut_bench sweep is done
    return Identify(table, std::move(P), reapr, q);
}

} // namespace klut_identify
