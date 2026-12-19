/**
 * @file alexander_normalization_check.cpp
 * @brief Regression test: Alexander_UMFPACK must normalize correctly when the
 *        Alexander polynomial vanishes at sqrt(2).
 *
 * The bug this pins: Alexander_Strands_Normalization finds the power of t that
 * makes the strand determinant symmetric by evaluating it at x = sqrt(2) and
 * 1/x, and reading k off det(1/x) / det(x) = x^(-2k). If Delta(sqrt(2)) = 0,
 * both determinants are rounding noise, the logarithm of their quotient was NaN
 * or a non-integer, and static_cast<Int64>(round(NaN)) is undefined behaviour:
 *   - arm64 gave 0, so every value at |t| != 1 came back off by a power of t
 *     (Alexander(2) = -896 = 2^8 * Delta(2) on the diagram below);
 *   - x86-64 gave INT64_MIN, the result became infinite, and
 *     ProductAccumulator::MantissaExponent10 looped forever (94 of 1000 cluster
 *     tasks in the fourier-knots run hung until the 24 h limit).
 * Delta(sqrt(2)) = 0 exactly when 2t^2 - 5 + 2t^-2 = Delta_{6_1}(t^2) divides
 * Delta; the 15-crossing diagram below has exactly that Alexander polynomial.
 * It is a summand that Simplify produced from a random Fourier knot
 * (fourier-knots hunt, curve 20122042).
 *
 * Every value is checked against the exact symmetric polynomial (Delta(1) = 1),
 * at real and complex arguments, on both the dense and the sparse code paths.
 * The trefoil and the figure-eight are controls for the ordinary path. The
 * exact polynomial of the 15-crossing diagram was computed independently, by
 * Fox calculus over the rationals.
 *
 * Since then the normalization has been replaced: it now finds the power of t
 * from points on the unit circle only (see Alexander_Strands_Normalization). The
 * checks above still hold and stay. Three more groups pin the new routine:
 *
 *   - Known answers. NormalizationFromDeterminant is fed det(t) = +/- t^w Delta(t)
 *     for crossing counts from 2 to 10^12 + 7 and must return the sign and -w.
 *     The points it asks for must be p-th roots of unity for the right number of
 *     distinct odd primes, each at least n^(1/r), with product at least n.
 *   - Wrong determinants. det(1) that is not +/- 1, a phase that is not a
 *     multiple of 2 pi / p, and a power of t that is out of range must each give
 *     NaN, never a wrong value. One bad point must be skipped, not fatal.
 *   - Torus knots T(2,q) up to q = 1001, on real diagrams, dense and sparse.
 *     Here the power is forced: k = -(q-1)/2.
 *
 * Build: see test/Makefile (target: alexander_normalization_check).
 */

#include "../Knoodle.hpp"   // KNOODLE_USE_UMFPACK supplied by the Makefile (-D)

#include <cmath>
#include <complex>
#include <cstdint>
#include <algorithm>
#include <functional>
#include <iostream>
#include <limits>
#include <sstream>
#include <string>
#include <vector>

using Int    = std::int64_t;
using Cplx   = std::complex<double>;
using PD_T   = Knoodle::PlanarDiagram<Int>;
using Alex_T = Knoodle::Alexander_UMFPACK<Cplx, Int>;

namespace {

int failures = 0;

void Check(bool ok, const std::string& what)
{
    std::cout << (ok ? "  PASS  " : "  FAIL  ") << what << "\n";
    if (!ok) { ++failures; }
}

struct Knot
{
    std::string                 name;
    std::vector<Int>            pd;      // signed PD code, 5 entries per crossing
    std::function<Cplx(Cplx)>   delta;   // exact symmetric Alexander polynomial
};

const std::vector<Knot> kKnots = {
    { "trefoil",
      { 0,4,1,3,1, 2,0,3,5,1, 4,2,5,1,1 },
      [](Cplx t) { return t - 1.0 + 1.0 / t; } },
    { "figure-eight",
      { 3,1,4,0,1, 7,5,0,4,1, 5,2,6,3,-1, 1,6,2,7,-1 },
      [](Cplx t) { return -t + 3.0 - 1.0 / t; } },
    { "15-crossing, Delta(sqrt 2) = 0",
      { 24,0,25,29,1,   0,24,1,23,1,    22,2,23,1,1,    2,22,3,21,1,    20,4,21,3,1,
         4,18,5,17,1,   5,10,6,11,-1,   11,6,12,7,-1,   7,12,8,13,-1,   19,9,20,8,1,
         9,19,10,18,1,  28,13,29,14,-1, 14,27,15,28,-1, 26,15,27,16,-1, 16,25,17,26,-1 },
      [](Cplx t) { return -2.0 * t * t + 5.0 - 2.0 / (t * t); } },
};

const std::vector<Cplx> kArgs = {
    Cplx(-1.0), Cplx(2.0), Cplx(3.0), Cplx(0.5), Cplx(-2.0), Cplx(std::sqrt(2.0)),
    Cplx(0.0, 1.0), Cplx(1.3, 0.4)
};

void CheckKnot(const Knot& k, const Alex_T& alex, const std::string& path)
{
    const Int n = static_cast<Int>(k.pd.size() / 5);
    PD_T pd = PD_T::FromSignedPDCode(k.pd.data(), n, false, true);
    if (!pd.ValidQ() || pd.LinkComponentCount() != 1)
    {
        Check(false, k.name + ": could not build the diagram");
        return;
    }

    std::vector<Cplx>    mant(kArgs.size());
    std::vector<Int>     expo(kArgs.size());
    const int rc = alex.Alexander(pd, kArgs.data(), static_cast<Int>(kArgs.size()),
                                  mant.data(), expo.data(), false);
    Check(rc == 0, k.name + " (" + path + "): Alexander returns 0");

    for (std::size_t i = 0; i < kArgs.size(); ++i)
    {
        const Cplx got   = mant[i] * std::pow(10.0, static_cast<double>(expo[i]));
        const Cplx exact = k.delta(kArgs[i]);
        const bool ok    = std::isfinite(got.real()) && std::isfinite(got.imag())
                        && std::abs(got - exact) <= 1e-9 * (1.0 + std::abs(exact));
        std::ostringstream s;
        s << k.name << " (" << path << "): Delta" << kArgs[i] << " = " << got
          << ", exact " << exact;
        Check(ok, s.str());
    }
}


// ---------------------------------------------------------------------------
// NormalizationFromDeterminant on determinants with known answers
// ---------------------------------------------------------------------------

using Mult_T = Alex_T::Multiplier_T;
using Exp_T  = Alex_T::Exponent_T;

bool PrimeQ(Exp_T p)
{
    if (p < 2) { return false; }
    for (Exp_T q = 2; q * q <= p; ++q) { if (p % q == 0) { return false; } }
    return true;
}

// The value of a Multiplier_T as an ordinary complex number.
Cplx Value(const Mult_T& z)
{
    const auto [m, e] = z.MantissaExponent10();
    return m * std::pow(10.0, static_cast<double>(e));
}

bool NaNQ(const std::pair<Mult_T, Exp_T>& r)
{
    return std::isnan(r.first.Mantissa2().real()) && (r.second == 0);
}

// The order p of a point exp(2 pi i / p) on the unit circle.
Exp_T Order(Cplx t)
{
    return static_cast<Exp_T>(std::llround(2.0 * M_PI / std::arg(t)));
}

// det(t) = sign * t^w * Delta(t), for t on the unit circle.
// trefoilQ picks Delta(t) = t - 1 + 1/t, which is negative near t = 1; otherwise Delta = 1.
Mult_T ExactDet(Cplx t, double sign, Exp_T w, bool trefoilQ)
{
    const double delta = trefoilQ ? (2.0 * t.real() - 1.0) : 1.0;
    if (t == Cplx(1.0)) { return Mult_T(Cplx(sign * delta)); }
    // t = exp(2 pi i / p). Reduce w modulo p first: for w near 10^12 the product
    // w * arg(t) would lose the digits that the test is about.
    const Exp_T p = Order(t);
    return Mult_T(sign * delta * std::polar(1.0, 2.0 * M_PI * static_cast<double>(w % p) / static_cast<double>(p)));
}

// How many primes the rule should use: the smallest r with (2^20)^r >= n.
int ExpectedPrimeCount(Exp_T n)
{
    int r = 1;
    for (Exp_T q = Alex_T::max_normalization_prime; q < n; q *= Alex_T::max_normalization_prime) { ++r; }
    return r;
}

void CheckKnownAnswers()
{
    const std::vector<Exp_T> ns = {
        2, 3, 4, 5, 10, 100, 257, 1000, 65537,
        Exp_T(1) << 20, (Exp_T(1) << 20) + 1, 3000000, 1000000000, 1000000000007
    };

    Exp_T cases = 0;

    for (const Exp_T n : ns)
    {
        bool ok = true;
        std::ostringstream why;

        for (const Exp_T w : { Exp_T(0), Exp_T(1), n / 2, n - 2, n - 1 })
        {
            for (const double sign : { 1.0, -1.0 })
            {
                for (const bool trefoilQ : { false, true })
                {
                    std::vector<Cplx> points;
                    const auto [a, k] = Alex_T::NormalizationFromDeterminant(
                        n,
                        [&](const Cplx& t) { points.push_back(t); return ExactDet(t, sign, w, trefoilQ); }
                    );
                    ++cases;

                    // Delta(1) = 1 in both cases, so det(1) = sign.
                    if (Value(a) != Cplx(sign) || k != -w)
                    {
                        ok = false;
                        why << " [w=" << w << " sign=" << sign << ": got a=" << Value(a) << " k=" << k << "]";
                        continue;
                    }

                    // The points: t = 1 first, then p-th roots of unity for r distinct
                    // odd primes, each at least n^(1/r), with product at least n.
                    const int r = ExpectedPrimeCount(n);
                    bool points_ok = (points.size() == static_cast<std::size_t>(1 + r))
                                  && (points[0] == Cplx(1.0));
                    long double product = 1;
                    Exp_T last = 0;
                    for (std::size_t i = 1; points_ok && i < points.size(); ++i)
                    {
                        const Exp_T p = Order(points[i]);
                        const long double p_to_r = std::pow(static_cast<long double>(p), static_cast<long double>(r));
                        points_ok = PrimeQ(p) && (p % 2 == 1) && (p > last)
                                 && (std::abs(std::abs(points[i]) - 1.0) < 1e-15)
                                 && (p_to_r >= static_cast<long double>(n));
                        product *= static_cast<long double>(p);
                        last = p;
                    }
                    points_ok = points_ok && (product >= static_cast<long double>(n));
                    if (!points_ok)
                    {
                        ok = false;
                        why << " [w=" << w << ": wrong evaluation points]";
                    }
                }
            }
        }

        std::ostringstream s;
        s << "known answers, n = " << n << ": sign and power right, with "
          << ExpectedPrimeCount(n) << " prime(s)" << why.str();
        Check(ok, s.str());
    }

    // One prime is the smallest odd prime that is at least n.
    {
        std::vector<Cplx> points;
        Alex_T::NormalizationFromDeterminant(
            Exp_T(417), [&](const Cplx& t) { points.push_back(t); return ExactDet(t, 1.0, 207, false); });
        Check(points.size() == 2 && Order(points[1]) == 419, "n = 417 uses the prime 419");
    }
    // Two primes are the two smallest that are at least sqrt(n).
    {
        std::vector<Cplx> points;
        Alex_T::NormalizationFromDeterminant(
            Exp_T(1304081), [&](const Cplx& t) { points.push_back(t); return ExactDet(t, 1.0, 652065, false); });
        Check(points.size() == 3 && Order(points[1]) == 1151 && Order(points[2]) == 1153,
              "n = 1304081 uses the primes 1151 and 1153");
    }
    // No crossings to speak of: nothing to evaluate.
    for (const Exp_T n : { Exp_T(0), Exp_T(1) })
    {
        int calls = 0;
        const auto [a, k] = Alex_T::NormalizationFromDeterminant(
            n, [&](const Cplx&) { ++calls; return Mult_T(); });
        Check(Value(a) == Cplx(1.0) && k == 0 && calls == 0,
              "n = " + std::to_string(n) + " gives (1, 0) without evaluating");
    }

    std::cout << "  (" << cases << " known-answer cases)\n";
}

// ---------------------------------------------------------------------------
// NormalizationFromDeterminant on determinants that are wrong
// ---------------------------------------------------------------------------

void CheckWrongDeterminants()
{
    std::cout << "  (the error messages that follow are expected)\n";

    // det(1) is not +/- 1.
    for (const Cplx bad : { Cplx(2.0), Cplx(0.0), Cplx(0.5), Cplx(std::nan("")) })
    {
        int calls = 0;
        const auto r = Alex_T::NormalizationFromDeterminant(
            Exp_T(100),
            [&](const Cplx& t) { ++calls; return (t == Cplx(1.0)) ? Mult_T(bad) : ExactDet(t, 1.0, 40, false); });
        std::ostringstream s;
        s << "det(1) = " << bad << " gives NaN after one evaluation";
        Check(NaNQ(r) && calls == 1, s.str());
    }

    // The phase is never a multiple of 2 pi / p: eight primes are tried, then NaN.
    {
        std::vector<Cplx> points;
        const auto r = Alex_T::NormalizationFromDeterminant(
            Exp_T(100),
            [&](const Cplx& t)
            {
                points.push_back(t);
                return (t == Cplx(1.0)) ? Mult_T(Cplx(1.0)) : Mult_T(std::polar(3.0, 0.7));
            });
        bool distinct = true;
        for (std::size_t i = 2; i < points.size(); ++i) { distinct = distinct && (Order(points[i]) > Order(points[i-1])); }
        Check(NaNQ(r) && points.size() == 9 && distinct,
              "a phase that is never a multiple of 2 pi / p gives NaN after 8 distinct primes");
    }

    // The determinant vanishes, or is not finite, at every circle point.
    for (const Cplx bad : { Cplx(0.0), Cplx(std::nan("")), Cplx(std::numeric_limits<double>::infinity()) })
    {
        const auto r = Alex_T::NormalizationFromDeterminant(
            Exp_T(100),
            [&](const Cplx& t) { return (t == Cplx(1.0)) ? Mult_T(Cplx(1.0)) : Mult_T(bad); });
        std::ostringstream s;
        s << "det = " << bad << " on the circle gives NaN";
        Check(NaNQ(r), s.str());
    }

    // One bad point is skipped: the next prime gives the right answer.
    for (const Exp_T n : { Exp_T(100), Exp_T(3000000) })
    {
        const Exp_T w = n / 3;
        std::vector<Cplx> points;
        const auto [a, k] = Alex_T::NormalizationFromDeterminant(
            n,
            [&](const Cplx& t)
            {
                points.push_back(t);
                return (points.size() == 2) ? Mult_T(std::polar(1.0, 0.7)) : ExactDet(t, -1.0, w, false);
            });
        const std::size_t expected = static_cast<std::size_t>(2 + ExpectedPrimeCount(n));
        Check(Value(a) == Cplx(-1.0) && k == -w && points.size() == expected,
              "n = " + std::to_string(n) + ": one bad point is skipped and the answer is still right");
    }

    // The power is out of range: n = 4 allows w = 0..3, the prime is 5, and det = t^4.
    {
        const auto r = Alex_T::NormalizationFromDeterminant(
            Exp_T(4), [&](const Cplx& t) { return ExactDet(t, 1.0, 4, false); });
        Check(NaNQ(r), "a power of t that is out of range gives NaN");
    }
}

// ---------------------------------------------------------------------------
// Torus knots T(2,q) on real diagrams
// ---------------------------------------------------------------------------

// Delta of T(2,q) is the sum of (-1)^(j+h) t^j for j = -h..h, with h = (q-1)/2.
Cplx TorusDelta(Int q, Cplx t)
{
    const Int h = (q - 1) / 2;
    Cplx sum = 0.0;
    for (Int j = -h; j <= h; ++j)
    {
        sum += (((j + h) % 2 == 0) ? 1.0 : -1.0) * std::polar(1.0, static_cast<double>(j) * std::arg(t));
    }
    return sum;
}

void CheckTorusKnot(Int q, const Alex_T& alex, const std::string& path)
{
    // Crossing i of T(2,q) is (2i, 2i+q+1, 2i+1, 2i+q) modulo 2q, right-handed.
    // For q = 3 this is the trefoil code above.
    std::vector<Int> code;
    for (Int i = 0; i < q; ++i)
    {
        for (const Int x : { 2*i, 2*i + q + 1, 2*i + 1, 2*i + q }) { code.push_back(x % (2*q)); }
        code.push_back(1);
    }
    PD_T pd = PD_T::FromSignedPDCode(code.data(), q, false, true);

    const std::string name = "T(2," + std::to_string(q) + ") (" + path + ")";

    if (!pd.ValidQ() || pd.LinkComponentCount() != 1 || pd.CrossingCount() != q)
    {
        Check(false, name + ": could not build the diagram");
        return;
    }

    // n = q and Delta has the terms t^-h..t^h with h = (q-1)/2, so h <= w <= n-1-h = h.
    const bool sparseQ = pd.CrossingCount() > alex.SparsityThreshold() + 1;
    const auto [a, k]  = sparseQ ? alex.Alexander_Strands_Normalization<true >(pd)
                                 : alex.Alexander_Strands_Normalization<false>(pd);
    const Cplx a_value = Value(a);
    Check((a_value == Cplx(1.0) || a_value == Cplx(-1.0)) && k == -(q - 1) / 2,
          name + ": a is exactly +/- 1 and k = " + std::to_string(-(q - 1) / 2));

    const std::vector<Cplx> args = {
        Cplx(-1.0), Cplx(0.0, 1.0), std::polar(1.0, 2.0 * M_PI / 3.0), std::polar(1.0, 0.777), std::polar(1.0, -2.5)
    };
    std::vector<Cplx> mant(args.size());
    std::vector<Int>  expo(args.size());
    const int rc = alex.Alexander(pd, args.data(), static_cast<Int>(args.size()), mant.data(), expo.data(), false);

    bool ok = (rc == 0);
    double worst = 0.0;
    for (std::size_t i = 0; i < args.size(); ++i)
    {
        const Cplx got   = mant[i] * std::pow(10.0, static_cast<double>(expo[i]));
        const Cplx exact = TorusDelta(q, args[i]);
        const double err = std::abs(got - exact) / (1.0 + std::abs(exact));
        ok    = ok && std::isfinite(err) && (err <= 1e-8);
        worst = std::max(worst, err);
    }
    std::ostringstream s;
    s << name << ": Delta right at " << args.size() << " points on the circle (worst error " << worst << ")";
    Check(ok, s.str());
}

} // namespace

int main()
{
    const Alex_T dense;             // default threshold: these diagrams take the dense path
    const Alex_T sparse (Int(2));   // threshold 2: diagrams with more than 3 crossings go sparse

    for (const Knot& k : kKnots)
    {
        CheckKnot(k, dense,  "dense");
        CheckKnot(k, sparse, "sparse");
    }

    CheckKnownAnswers();
    CheckWrongDeterminants();

    for (const Int q : { 3, 5, 7, 9, 255, 257, 259, 301, 1001 })
    {
        CheckTorusKnot(q, dense, (q > 257) ? "default, sparse" : "default, dense");
        if (q <= 301) { CheckTorusKnot(q, sparse, "sparse"); }
    }

    std::cout << (failures == 0
                  ? "PASS: Alexander normalization is correct\n"
                  : "FAIL: " + std::to_string(failures) + " check(s) failed\n");
    return (failures == 0) ? 0 : 1;
}
