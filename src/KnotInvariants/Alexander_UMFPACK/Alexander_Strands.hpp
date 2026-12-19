private:

template<bool sparseQ, typename ExtScal, IntQ ExtInt>
void Alexander_Strands(
    cref<PD_T>    pd,
    cptr<ExtScal> args,
    ExtInt        arg_count,
    mptr<ExtScal> mantissas,
    mptr<ExtInt>  exponents,
    bool          multiply_toQ
) const
{
    TOOLS_PTIMER(timer,ClassName()+"::Alexander_Strands" + "<" + ToString(sparseQ) + ">");
    
    if( pd.CrossingCount() <= 1 )
    {
        if( !multiply_toQ )
        {
            fill_buffer( mantissas, ExtScal(1), arg_count );
            zerofy_buffer( exponents, arg_count );
        }
    }
    else
    {
        for( ExtInt k = 0; k < arg_count; ++k )
        {
            Alexander_Strands<sparseQ>(
                pd, args[k], mantissas[k], exponents[k], multiply_toQ
            );
        }
    }
}

    
template<bool sparseQ, typename ExtScal, IntQ ExtInt>
void Alexander_Strands(
    cref<PD_T>    pd,
    cref<ExtScal> arg,
    mref<ExtScal> mantissa,
    mref<ExtInt > exponent,
    bool          multiply_toQ
) const
{
    const Scal t = scalar_cast<Scal>(arg);

    auto [factor,exp] = Alexander_Strands_Normalization<sparseQ>(pd);
    
    if( !std::isfinite( Re(factor.Mantissa2()) ) )
    {
        // The normalization failed and has already said so. Return NaN rather than a wrong value.
        mantissa = static_cast<ExtScal>( std::numeric_limits<Real>::quiet_NaN() );
        exponent = ExtInt(0);
        return;
    }
    
    // TODO: This way of converting factor back and forth is somewhat annoying. And it may cause numeric overflow. Can this be done in a cleaner way?
    
    Multiplier_T det = Alexander_Strands_Det<sparseQ>(pd,t);
    
    Multiplier_T pow = Multiplier_T::Power(t,exp);
    
    Multiplier_T alex = factor * det * pow;

    if ( multiply_toQ )
    {
        alex *= Multiplier_T( static_cast<Scal>(mantissa) ) * Multiplier_T::Power(Scal(10), static_cast<Int>(exponent) );
    }
    
    auto [m,e] = alex.MantissaExponent10();

    mantissa = static_cast<ExtScal>(m);
    exponent = static_cast<ExtInt >(e);
}
    

private:

template<bool sparseQ>
Multiplier_T Alexander_Strands_Det( cref<PD_T> pd, cref<Scal> arg) const
{
    if constexpr( sparseQ )
    {
        return Alexander_Strands_Det_Sparse(pd,arg);
    }
    else
    {
        return Alexander_Strands_Det_Dense(pd,arg);
    }
}


public:

/*!@brief Compute the normalization of the Alexander polynomial, using only points on the unit circle.
 *
 * Let \f$\mathrm{det}(t)\f$ be the output of `Alexander_Strands_Det`. It is not the Alexander polynomial \f$\Delta\f$ (normalized by \f$\Delta(1/t) = \Delta(t)\f$ and \f$\Delta(1) = 1\f$), but
 * \f\[
 *      \Delta(t) = a \, t^k \, \mathrm{det}(t)
 * \f\]
 * for a sign \f$a = \pm 1\f$ and an integer \f$k\f$. This function computes the pair \f$(a,k)\f$.
 *
 * The sign: \f$\Delta(1) = 1\f$ gives \f$a = 1/\mathrm{det}(1) = \mathrm{det}(1) = \pm 1\f$.
 *
 * The range of \f$k\f$: let \f$n\f$ be the number of crossings. The strand matrix is \f$(n-1) \times (n-1)\f$ and its entries are sums of \f$1-t\f$, \f$-1\f$ and \f$t\f$. So \f$\mathrm{det}\f$ is a polynomial in \f$t\f$ of degree at most \f$n-1\f$ with no negative powers. If \f$\Delta\f$ has the terms \f$t^{-d},\dotsc,t^{d}\f$, then \f$\mathrm{det}(t) = a \, t^{-k} \, \Delta(t)\f$ has the terms \f$t^{-k-d},\dotsc,t^{-k+d}\f$, so \f$0 \leq -k-d\f$ and \f$-k+d \leq n-1\f$. Hence \f$w := -k\f$ is one of the \f$n\f$ integers \f$0,\dotsc,n-1\f$.
 *
 * \f$w\f$ modulo an odd prime \f$p\f$: let \f$\zeta = e^{2 \pi i/p}\f$. As \f$\Delta\f$ is symmetric with real coefficients, \f$\Delta(\zeta)\f$ is real. It is not zero: otherwise the \f$p\f$-th cyclotomic polynomial \f$\Phi_p\f$ would divide \f$\Delta\f$ and \f$\Phi_p(1) = p\f$ would divide \f$\Delta(1) = 1\f$. So
 * \f\[
 *      \left( \mathrm{det}(\zeta) / |\mathrm{det}(\zeta)| \right)^2 = \zeta^{2w},
 * \f\]
 * and the phase of the left-hand side gives \f$2w\f$, and so \f$w\f$, modulo \f$p\f$. This costs one factorization.
 *
 * How many primes: by the Chinese remainder theorem, distinct odd primes \f$p_1,\dotsc,p_r\f$ determine \f$w \in \{0,\dotsc,n-1\}\f$ if and only if \f$p_1 \dotsm p_r \geq n\f$. We use the smallest \f$r\f$ for which this is possible with primes of about `max_normalization_prime` or less, that is, the smallest \f$r\f$ with `max_normalization_prime`\f$^r \geq n\f$, and then the \f$r\f$ smallest odd primes that are at least \f$n^{1/r}\f$. With `max_normalization_prime` \f$= 2^{20}\f$ this is one prime (two factorizations in total, counting the one at \f$t = 1\f$) for diagrams of up to about a million crossings and two primes beyond that.
 *
 * In floating point the phase must be right to within \f$\pi/p\f$. We accept a prime only if the measured multiple of \f$2\pi/p\f$ is within `tol` of an integer; otherwise we skip that prime and take the next one. Finally we check that \f$w \leq n-1\f$. If a check fails, the factor \f$a\f$ is returned as NaN.
 *
 * The work is done by `NormalizationFromDeterminant`, which sees the diagram only through its crossing count and a function that evaluates \f$\mathrm{det}\f$.
 */

template<bool sparseQ>
std::pair<Multiplier_T,Exponent_T> &
Alexander_Strands_Normalization( cref<PD_T> pd ) const
{
    const std::string tag (MethodName("Alexander_Strands_Normalization<") + ToString(sparseQ) + ">" );
    
    using T = std::pair<Multiplier_T,Exponent_T>;
    
    if( !pd.InCacheQ(tag) )
    {
        if( pd.LinkComponentCount() > Int(1) )
        {
            pd.SetCache( tag, std::pair(Multiplier_T(),Exponent_T(0)) );
        }
        else
        {
            pd.SetCache(
                tag,
                NormalizationFromDeterminant(
                    static_cast<Exponent_T>(pd.CrossingCount()),
                    [this,&pd]( cref<Scal> t ){ return Alexander_Strands_Det<sparseQ>(pd,t); }
                )
            );
        }
    }
        
    return pd.template GetCache<T>(tag);
}

/*!@brief The largest prime that `NormalizationFromDeterminant` aims to use. Diagrams with more crossings than this use two or more primes.*/
static constexpr Exponent_T max_normalization_prime = Exponent_T(1) << 20;

/*!@brief Compute the pair \f$(a,k)\f$ with \f$\Delta(t) = a \, t^k \, \mathrm{det}(t)\f$ from evaluations of \f$\mathrm{det}\f$ on the unit circle. See `Alexander_Strands_Normalization` for the method.
 *
 * This is the part of the normalization that does not depend on how \f$\mathrm{det}\f$ is computed. It is public and static so that tests can feed it determinants with known answers and determinants that are deliberately wrong.
 *
 * @param n The number of crossings. \f$\mathrm{det}\f$ must be \f$\pm t^w \Delta(t)\f$ for some \f$w \in \{0,\dotsc,n-1\}\f$.
 *
 * @param det A function that takes a point `t` of type `Scal` and returns \f$\mathrm{det}(t)\f$ as a `Multiplier_T`. It is called once at \f$t = 1\f$ and then once per prime, at \f$t = e^{2 \pi i /p}\f$.
 *
 * @return The pair \f$(a,k)\f$. If a consistency check fails, \f$a\f$ is NaN and \f$k = 0\f$.
 */
template<typename Det_T>
static std::pair<Multiplier_T,Exponent_T> NormalizationFromDeterminant( const Exponent_T n, Det_T && det )
{
    static_assert( Scalar::ComplexQ<Scal>, "The normalization of the Alexander polynomial evaluates at complex points on the unit circle; Scal must be complex." );
    
    constexpr Size_T max_failure_count = 8;
    constexpr Real   tol               = 0.0001;
    
    const std::pair<Multiplier_T,Exponent_T> failure {
        Multiplier_T( Scal(std::numeric_limits<Real>::quiet_NaN()) ), Exponent_T(0)
    };
    
    if( n <= Exponent_T(1) )
    {
        // The strand matrix is empty and its determinant is 1.
        return std::pair(Multiplier_T(),Exponent_T(0));
    }
    
    // The sign a = det(1) = +/- 1.
    
    Multiplier_T a;
    {
        const auto [m,e] = det( Scal(1) ).MantissaExponent10();
        
        const Real det_1 = Re(m) * std::pow( Real(10), static_cast<Real>(e) );
        
        if( !(Abs(Abs(det_1) - Real(1)) <= tol) )
        {
            Msgr::eprint("NormalizationFromDeterminant", "The strand determinant at t = 1 is not +1 or -1. Returning NaN.");
            return failure;
        }
        
        a = Multiplier_T( Scal( (det_1 > Real(0)) ? Real(1) : Real(-1) ) );
    }
    
    // The number r of primes: the smallest r with max_normalization_prime^r >= n.
    Size_T r = 1;
    for( Exponent_T q = max_normalization_prime; q < n; q *= max_normalization_prime ) { ++r; }
    
    // s = ceil(n^(1/r)). Any r distinct primes >= s have product >= n.
    Exponent_T s = n;
    if( r > Size_T(1) )
    {
        auto power_at_least_nQ = [n,r]( const Exponent_T b )
        {
            Exponent_T q = 1;
            for( Size_T i = 0; i < r; ++i )
            {
                q *= b;
                if( q >= n ) { return true; }
            }
            return false;
        };
        
        s = static_cast<Exponent_T>( std::floor( std::pow( static_cast<Real>(n), Inv(static_cast<Real>(r)) ) ) );
        while( (s > Exponent_T(1)) && power_at_least_nQ(s - Exponent_T(1)) ) { --s; }
        while( !power_at_least_nQ(s) ) { ++s; }
    }
    
    Exponent_T w             = 0;   // w = -k, known modulo P.
    Exponent_T P             = 1;   // Product of the primes accepted so far.
    Exponent_T p             = s - Exponent_T(1);
    Size_T     failure_count = 0;
    
    // We stop as soon as the primes accepted so far determine w.
    while( P < n )
    {
        if( failure_count >= max_failure_count )
        {
            Msgr::eprint("NormalizationFromDeterminant", "Could not determine the normalizing power of t. There seems to be too much rounding error. Returning NaN.");
            return failure;
        }
        
        p = NextOddPrime( p + Exponent_T(1) );
        
        const Real theta = Scalar::TwoPi<Real> / static_cast<Real>(p);
        
        Scal z = det( Scal( std::cos(theta), std::sin(theta) ) ).Mantissa2();
        
        if( !FiniteQ(z) || (z == Scal(0)) ) { ++failure_count; continue; }
        
        z /= Abs(z);
        
        // z^2 = zeta^(2w), so x is 2w modulo p, up to rounding error.
        const Real x         = std::arg(z * z) / theta;
        const Real x_rounded = std::round(x);
        
        if( !(Abs(x - x_rounded) <= tol) ) { ++failure_count; continue; }
        
        const Exponent_T two_w = ( ( static_cast<Exponent_T>(x_rounded) % p ) + p ) % p;
        
        // (p+1)/2 is the inverse of 2 modulo p.
        const Exponent_T w_mod_p = MulMod( two_w, (p + Exponent_T(1)) / Exponent_T(2), p );
        
        // Chinese remainder step: find j with w + j * P = w_mod_p modulo p.
        // P^(p-2) is the inverse of P modulo p.
        const Exponent_T diff = ( w_mod_p - (w % p) + p ) % p;
        const Exponent_T j    = MulMod( diff, PowMod( P % p, p - Exponent_T(2), p ), p );
        
        w += j * P;
        P *= p;
    }
    
    if( w > n - Exponent_T(1) )
    {
        Msgr::eprint("NormalizationFromDeterminant", "The normalizing power of t is out of range. Returning NaN.");
        return failure;
    }
    
    return std::pair(a,-w);
}

private:

static Exponent_T MulMod( const Exponent_T x, const Exponent_T y, const Exponent_T p )
{
    return static_cast<Exponent_T>( ( static_cast<__int128>(x) * static_cast<__int128>(y) ) % static_cast<__int128>(p) );
}

static Exponent_T PowMod( Exponent_T x, Exponent_T e, const Exponent_T p )
{
    Exponent_T result = Exponent_T(1) % p;
    x %= p;
    while( e > Exponent_T(0) )
    {
        if( e & Exponent_T(1) ) { result = MulMod(result,x,p); }
        x = MulMod(x,x,p);
        e >>= 1;
    }
    return result;
}

/*!@brief The smallest odd prime that is at least `m`, by trial division. `m` is at most a crossing count, so this costs nothing next to one factorization.*/
static Exponent_T NextOddPrime( const Exponent_T m )
{
    Exponent_T p = Max( m, Exponent_T(3) ) | Exponent_T(1);
    
    while( true )
    {
        bool primeQ = true;
        for( Exponent_T q = 3; q * q <= p; q += 2 )
        {
            if( p % q == Exponent_T(0) ) { primeQ = false; break; }
        }
        if( primeQ ) { return p; }
        p += 2;
    }
}
