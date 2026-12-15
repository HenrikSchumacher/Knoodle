public:

template<IntQ T = UInt>
Tensor1<T,Int> LongMacLeodCode() const
{
    constexpr auto tag = ct_string("LongMacLeodCode<") + TypeName<T> + ">";
    
    TOOLS_PTIMER(timer,MethodName(tag));
    
    if( LinkComponentCount() > Int(1) )
    {
        Msgr::eprint(tag, "his diagram has several link components. And, you know, there can be only one.>");
        return Tensor1<T,Int>();
    }
    
    if( !ValidQ() )
    {
        Msgr::wprint(tag, "Trying to compute long MacLeod code of invalid diagram. Returning empty vector.");
        return Tensor1<T,Int>();
    }
    
    this-> template CheckMacLeodReturnType<T>();
    
    Tensor1<T,Int> code ( arc_count );
    
    this->WriteLongMacLeodCode(code.data());
    
    return code;
}

/*@brief Write the __uncycled__ long MacLeodCode to buffer `code`; use `workspace` as scratch space.
 *
 * The two buffers must not overlap!
 *
 * @param code The output buffer. Must have enough storage for `ArcCount()` elements.
 *
 * @param workspace The scratch buffer. Must have enough storage for `CrossingCount()` elements.
 */
template<IntQ T>
void LongMacLeodCode_WriteUncycled( mptr<T> code, mptr<Int> workspace ) const
{
    constexpr auto tag = ct_string("LongMacLeodCode_WriteUncycled");

    TOOLS_PTIMER(timer,MethodName(tag));

    if( LinkComponentCount() > Int(1) )
    {
        Msgr::eprint(tag, "Not defined for links with multiple components. Aborting.");

        return;
    }
    
    if( !ValidQ() )
    {
        Msgr::wprint(tag, "Trying to compute long MacLeod code of invalid diagram. Returning empty vector.");
        return;
    }
    
    this->template CheckMacLeodReturnType<T>();

    const T m = static_cast<T>(ArcCount());
    
    this->template Traverse<true,false>(
        [workspace,code,m,this](
            const Int arc, const Int arc_pos, const Int  lc,
            const Int c_0, const Int c_0_pos, const bool c_0_visitedQ,
            const Int c_1, const Int c_1_pos, const bool c_1_visitedQ
        )
        {
            (void)arc;
            (void)lc;
            (void)c_0;
            (void)c_1;
            (void)c_1_pos;
            (void)c_1_visitedQ;
            
            if( !c_0_visitedQ )
            {
                // Remember that arc_pos visited c_0_pos.
                workspace[c_0_pos] = arc_pos;
                
                code[arc_pos] = static_cast<T>(
                    (static_cast<T>(ArcOverQ(arc,Tail)) << T{1})
                    | static_cast<T>(ArcRightHandedQ(arc,Tail))
                );
            }
            else
            {
                const T    a      = static_cast<T>(workspace[c_0_pos]);
                const T    b      = static_cast<T>(arc_pos);
                   
                const T    a_leap = static_cast<T>(b - a);
                const T    b_leap = static_cast<T>(m - a_leap);
                
                code[a] |= static_cast<T>(a_leap << T{2});
                
                const bool b_overQ  = ArcOverQ(arc,Tail);
                const bool b_rightQ = ArcRightHandedQ(arc,Tail);
                
                code[b] = static_cast<T>(
                    static_cast<T>(b_leap << T{2})
                    | static_cast<T>(T(b_overQ) << T{1})
                    | static_cast<T>(b_rightQ)
                );
            }
        }
    );
    
    // Now `code` contains the uncycled code.
}

template<bool mod_out_180Q = false, bool countQ = false, IntQ T, IntQ ExtInt>
static Size_T LongMacLeodCode_Maximize( mptr<T> code, ExtInt a_count )
{
    // At the beginning, `code` contains the unrotated code.
    
    // We are looking for the rotation that makes the code lexicographically maximal.
        
    [[maybe_unused]] Size_T counter = 0;
    
    const T m = static_cast<T>(a_count);
    
//    // DEBUGGING
//    logprint("LongMacLeodCode_Maximize");
//    logvalprint("code",OutString::FromVector(&code[0],m));
//    TOOLS_LOGDUMP(a_count);
    
    auto greaterQ = [&counter,code,m]( T s, T t )
    {
        // s and t are two key shifts encoding cyclic permutations.
        // We compare with respect to lexicographical ordering.
        
        // When `mod_out_180Q == true`, the want also to mod out the 180-degree rotation of the whole diagram about the y-axis (when all crossing are rotated so that all the arcs point into the direction of y-axis.
        // Then, for each key, we want to compare also the version with all the entries' over/under bits toggled.
        // We look for the greatest code, so we toggle all over/under bits of a rotated key sequence so that the first entry's over/under bus equals 1.
        
        // Not that xor-ing with with 0-bit does not change anything.
        const T s_toggler = COND(
            mod_out_180Q,
            // If over/under bit is set to `1`, then toggler is `2`; otherwise `0`.
            static_cast<T>(static_cast<T>(code[s] & T{2}) ^ T{2}),
            T{0}
        );
        const T t_toggler = COND(
            mod_out_180Q,
            // If bit a position 1 is set to `1`, then toggler is `2`; otherwise `0`.
            static_cast<T>(static_cast<T>(code[t] & T{2}) ^ T{2}),
            T{0}
        );
        
        for( T i = 0; i < m; ++ i)
        {
            if constexpr ( countQ ) { ++counter; } else { (void)counter; }
            
            const T s_i = (s + i < m) ? (s + i) : (s + i - m);
            const T t_i = (t + i < m) ? (t + i) : (t + i - m);
            
            // Flip bit at position p = 1, if necessary
            const T g_s_i = code[s_i] ^ s_toggler;
            const T g_t_i = code[t_i] ^ t_toggler;
            
            if( g_s_i != g_t_i ) { return (g_s_i > g_t_i); }
        }
        
        return false;
    };
    
    T s = 0;

    // This is the main loop. We try all cyclic permutations. `s` and `t` are shifts.
    for( T t = 0; t < m; ++t )
    {
        if( greaterQ(t,s) ) { s = t; }
    }
    
    // Rotate to minimal configuration.
    rotate_buffer<Side::Left>(code,s,m);
    
    // Toggle over/under bit so that the leading entries over/under bit is set to 1.
    if constexpr ( mod_out_180Q )
    {
        // If bit a position 1 is set to `1`, then toggler is `2`; otherwise `0`.
        const T toggler = static_cast<T>(static_cast<T>(code[0] & T{2}) ^ T{2});
        
        for( T t = 0; t < m; ++t ) { code[t] ^= toggler; }
    }
    
    return counter;
}

/*@brief Write the long MacLeodCode to buffer `code`; use `workspace` as scratch space.
 *
 * The two buffers must not overlap!
 *
 * @param code The output buffer. Must have enough storage for `ArcCount()` elements.
 *
 * @param workspace The scratch buffer. Must have enough storage for `CrossingCount()` elements.
 */
template<bool countQ = false, IntQ T>
void WriteLongMacLeodCode( mptr<T> code, mptr<Int> workspace ) const
{
    [[maybe_unused]] constexpr auto tag = ct_string("WriteLongMacLeodCode") + "<" + to_ct_string(countQ) + "," + TypeName<T> + ">";

    TOOLS_PTIMER(timer,MethodName(tag));

    LongMacLeodCode_WriteUncycled(code,workspace);
    
    // Now `code` contains the unrotated code.
    
    // Next, we are looking for the rotation that makes the code lexicographically maximal.
        
    [[maybe_unused]]
    Size_T counter = this->template LongMacLeodCode_Maximize<false,countQ>(code,ArcCount());
    
    if constexpr ( countQ )
    {
        this->template SetCache<false>("MacLeodComparisonCount", counter);
    }
}


/*@brief Write the long MacLeodCode to buffer `code`; a scratch buffer is allocated internally. If you have to write many codes, then consider using a `WriteLongMacLeodCode( mptr<T> code, mptr<Int> workspace )` with a preallocated scratch space.
 *
 * @param code The output buffer. Must have enough storage for `ArcCount()` elements.
 */
template<bool countQ = false, IntQ T>
void WriteLongMacLeodCode( mptr<T> code ) const
{
    Tensor1<Int,Int> workspace_buffer( CrossingCount() );
    
    this->template WriteLongMacLeodCode<countQ>(code,workspace_buffer.data());
}


/*!@brief For the input (maybe uncycled) long MacLeod code stored in `C_00`, write the cycled and 180-degree-modded long MacLeod codes to `C_00`, `C_10`, `C_10`, and `C_11`.
 *
 * We intentionally request 4 different, non-overlapping scratch space pointers so that the compiler can utilize instruction parallelism and vectorization. It is in the user's responsibility to ensure that these conditions are not violated.
 *
 * @param C_00 Input and output buffer. Must have room for `code_size` elements.
 *
 * @param C_10 Input and output buffer. Must have room for `code_size` elements.
 *
 * @param C_01 Input and output buffer. Must have room for `code_size` elements.
 *
 * @param C_11 Input and output buffer. Must have room for `code_size` elements.
 *
 * @param a_count Input length. (Number of arcs.)
 */
template<IntQ T, IntQ ExtInt>
static void LongMacLeodCode_WriteChiralSiblings(
    mptr<T> C_00, mptr<T> C_10, mptr<T> C_01, mptr<T> C_11, ExtInt a_count
)
{
    const T m = static_cast<T>(a_count);
    
    for( T a = 0; a < m; ++a )
    {
        T a_code   = C_00[a];
        T a_leap   = static_cast<T>(a_code >> T{2});
        T a_bits   = static_cast<T>(a_code &  T{3});
        
//        TOOLS_LOGDUMP(a);
//        TOOLS_LOGDUMP(a_code);
//        TOOLS_LOGDUMP(a_leap);
//        TOOLS_LOGDUMP(a_bits);
        
        C_10[a]    = static_cast<T>(a_code ^ T{1});
        
        T b_leap   = static_cast<T>(m - a_leap);   // reverse leap
        T b        = static_cast<T>((m - T{1}) - a); // reverse traversal
        T b_code   = static_cast<T>(static_cast<T>(b_leap << T{2}) | a_bits);
        
//        TOOLS_LOGDUMP(b);
//        TOOLS_LOGDUMP(b_code);
//        TOOLS_LOGDUMP(b_leap);
        
        // Beware: if a was an overarc, then b is an underarc. Therefore, we toggle also bit number 1.
        // It does not matter if we mod out the 180-degree rotation; but this should work as expected also without modding it out.
        C_01[b] = b_code;
        C_11[b] = static_cast<T>(b_code ^ T{3});
    }
    
//    logprint("pre");
//    logvalprint("C_00", OutString::FromVector(C_00,m));
//    logvalprint("C_10", OutString::FromVector(C_10,m));
//    logvalprint("C_01", OutString::FromVector(C_01,m));
//    logvalprint("C_11", OutString::FromVector(C_11,m));
    
    (void)LongMacLeodCode_Maximize<true>(C_00,m);
    (void)LongMacLeodCode_Maximize<true>(C_10,m);
    (void)LongMacLeodCode_Maximize<true>(C_01,m);
    (void)LongMacLeodCode_Maximize<true>(C_11,m);
    
//    logprint("post");
//    logvalprint("C_00", OutString::FromVector(C_00,m));
//    logvalprint("C_10", OutString::FromVector(C_10,m));
//    logvalprint("C_01", OutString::FromVector(C_01,m));
//    logvalprint("C_11", OutString::FromVector(C_11,m));
}

/*!@brief For the input (maybe uncycled) long MacLeod code stored in `C_00`, find the lexicographically minimal one among all its chiral siblings, their cyclic permutations, and 180-degree rotations. Write the minimal code to buffer `C_00`. Use `C_10`, `C_10`, and `C_11` as scratch space.
 *
 * We intentionally request 4 different, non-overlapping scratch space pointers so that the compiler can utilize instruction parallelism and vectorization.
 *
 * @param C_00 Input and output buffer. Must have room for `code_size` elements.
 *
 * @param C_10 A scratch buffer. Must have room for `code_size` elements.
 *
 * @param C_01 A scratch buffer. Must have room for `code_size` elements.
 *
 * @param C_11 A scratch buffer. Must have room for `code_size` elements.
 *
 * @param a_count Input length. (Number of arcs.)
 */
template<IntQ T, IntQ ExtInt>
static Chiral::Group LongMacLeodCode_MaximizeChiral(
    mptr<T> C_00, mptr<T> C_10, mptr<T> C_01, mptr<T> C_11, ExtInt a_count
)
{
    LongMacLeodCode_WriteChiralSiblings(C_00, C_10, C_01, C_11, a_count);
    
    const T m = static_cast<T>(a_count);
    
    auto lessQ = [m]( mptr<T> a, mptr<T> b ) -> bool
    {
        return std::lexicographical_compare(a, a+m, b, b+m);
    };
    
    const bool m0 = lessQ(C_00,C_10);
    const bool m1 = lessQ(C_01,C_11);
    
    const bool r  = lessQ(m0 ? C_10 : C_00, m1 ? C_11 : C_01);
    
    TOOLS_LOGDUMP(m0);
    TOOLS_LOGDUMP(m1);
    TOOLS_LOGDUMP(r);
    
    Chiral::Group g;
    
    if( r )
    {
        if( m1 )
        {
            copy_buffer(C_11, C_00, m);
        }
        else
        {
            copy_buffer(C_01, C_00, m);
        }
        g = Chiral::Transform(Chiral::Group::e,m1,r);
    }
    else
    {
        if( m0 )
        {
            copy_buffer(C_10, C_00, m);
        }
        else
        {
            // Nothing to be done.
//            copy_buffer(C_00, C_00, m);
        }
        g = Chiral::Transform(Chiral::Group::e,m0,r);
    }

    
    logvalprint("C_00", OutString::FromVector(C_00,m));
    TOOLS_DUMP(g);
    return g;
}

public:

Size_T MacLeodComparisonCount()
{
    if( !this->InCacheQ("MacLeodComparisonCount") )
    {
#ifdef PD_ALLOCATE_SCRATCH
        this->WriteLongMacLeodCode<true>( reinterpret_cast<UInt *>(A_scratch.data()) );
#else
        Tensor1<UInt,Int> dummy ( max_arc_count );
        WriteLongMacLeodCode( dummy.data() );
#endif
    }
    return this->GetCache<Size_T>("MacLeodComparisonCount");
}

private:

/*!@brief Read a long MacLeod code into the current diagram. The diagram will be reallocated only, if the previously allocated memory is too small.
 *
 * @return Integer error code: `0` on success and other values so that downstream routines can generated appropriate error message.
 */
template<bool silentQ = false, IntQ T, IntQ ExtInt, IntQ ExtInt2>
int ReadLongMacLeodCode_Private(
    cptr<T>       code,
    const ExtInt  arc_count_,
    const ExtInt2 color,
    const bool    proven_minimalQ_ = false
)
{
    // needs to know all member variables
 
    constexpr auto tag = ct_string("ReadLongMacLeodCode_Private")
        + "<" + TypeName<T>
        + "," + TypeName<ExtInt>
        + "," + TypeName<ExtInt2>
        + ">";
    
//    TOOLS_PTIMER(timer,tag);
    
    if( std::cmp_greater( arc_count_, Scalar::Max<Int> / Int{2} ) )
    {
        if constexpr( !silentQ )
        {
            Msgr::eprint(tag, "Number of arcs requested is too large for data type" , TypeName<Int>, ". Invalidating diagram.");
            Reset_Private();
            return 3;
        }
    }
    
    // This cast is safe now.
    const Int m = static_cast<Int>(arc_count_);
    
    if( m < Int{0} )
    {
        if constexpr( !silentQ )
        {
            Msgr::eprint(tag, "Number of arcs is negative. Invalidating diagram.");
            Reset_Private();
            return 2;
        }
    }
    
    Int color_ = static_cast<Int>(color);

    if( !std::cmp_equal(color_,color) )
    {
        if constexpr( !silentQ )
        {
            Msgr::eprint(tag, "Requested color is out of bounds for type", TypeName<Int>, ".");
        }
        Reset_Private();
        return -4;
    }
    
    if( color_ == InvalidColor )
    {
        if constexpr( !silentQ )
        {
            Msgr::eprint(tag, "Requested color is the invalid color.");
        }
        Reset_Private();
        return -3;
    }
    
    if( m == Int(0) )
    {
        Reset_Private();
        // Make this an unknot of this color. Potentially wastes space if buffers were already allocated.
        last_color_deactivated = color_;
        proven_minimalQ        = true;
        return 0;
    }
    
    const Int n = m / Int(2);
    
    if( m != Int{2} * n )
    {
        if constexpr( !silentQ )
        {
            Msgr::eprint(tag, "Number of arcs requested is odd. Invalidating diagram.");
            Reset_Private();
            return 1;
        }
    }

    // Potential reallocation, but only if too small.
    RequireCrossingCount(n);
    // TODO: There are probably better ways to make sure that the trailing crossings and arcs are correctly recorded as inactive.
    Reset_Private();
    
#ifdef PD_ALLOCATE_SCRATCH
    mptr<bool> A_visitedQ = reinterpret_cast<bool *>(A_scratch.data());
    fill_buffer(A_visitedQ,false,m);
#else
    Tensor1<bool,Int> A_visitedQ_buffer( max_arc_count, false );
    mptr<bool> A_visitedQ = A_visitedQ_buffer.data();
#endif
    
    proven_minimalQ = proven_minimalQ_;
    
    Int crossing_counter = 0;
    
    bool invalid_leapQ = false;
    
    for( Int a = 0; a < m; ++a )
    {
        if( !A_visitedQ[a] )
        {
            const T    v               = code[a];
            const T    v_leap          = static_cast<T>(v >> 2);
            const bool a_right_handedQ = static_cast<T>(v & T{1});
            const bool a_overQ         = static_cast<T>(v & T{2});
            
            if( v_leap < T(1) ) { invalid_leapQ = true; break; }
            
            if constexpr( std::cmp_greater(Scalar::Max<T>, Scalar::Max<Int>) )
            {
                if( v_leap > static_cast<T>(m) ) { invalid_leapQ = true; break; }
            }
            
            // This cast is safe now.
            const Int a_leap = static_cast<Int>(v_leap);
            
            if constexpr( !std::cmp_greater(Scalar::Max<T>, Scalar::Max<Int>) )
            {
                if( a_leap >= m ) { invalid_leapQ = true; break; }
            }
                
            Int b = a + a_leap;
            if( b >= m ) { b -= m; } //  Here we employ the guarantee that 0 <= leap < m.
            
            A_visitedQ[a] = true;
            A_visitedQ[b] = true;
            
            const Int c = crossing_counter;
            
            const CrossingState_T c_state = BooleanToCrossingState(a_right_handedQ);
            C_state[c] = c_state;
            
            const Int a_prev = (a > Int(0)) ? (a - Int(1)) : (m - Int(1));
            A_cross(a_prev,Head) = c;
            A_cross(a     ,Tail) = c;

            const Int b_prev = (b > Int(0)) ? (b - Int(1)) : (m - Int(1));
            A_cross(b_prev,Head) = c;
            A_cross(b     ,Tail) = c;
            
            A_color[a] = color_;
            A_color[b] = color_;
            
            A_state[a] = ArcState_T::Active;
            A_state[b] = ArcState_T::Active;

            if( a_overQ == a_right_handedQ )
            {
                /* Situation in case of a_overQ == a_right_handedQ
                 *
                 *         b       a          b       a
                 *          ^     ^            ^     ^
                 *           \   /              \   /
                 *            \ /                \ /
                 *             / <--- c  or       \ <--- c
                 *            ^ ^                ^ ^
                 *           /   \              /   \
                 *          /     \            /     \
                 *       a_prev  b_prev    a_prev   b_prev
                 */
                
                C_arcs(c,Out,Left ) = b;
                C_arcs(c,Out,Right) = a;
                C_arcs(c,In ,Left ) = a_prev;
                C_arcs(c,In ,Right) = b_prev;
            }
            else
            {
                /* Situation in case of a_overQ != a_right_handedQ
                 *
                 *         a       b          a       b
                 *          ^     ^            ^     ^
                 *           \   /              \   /
                 *            \ /                \ /
                 *             / <--- c  or       \ <--- c
                 *            ^ ^                ^ ^
                 *           /   \              /   \
                 *          /     \            /     \
                 *      b_prev   a_prev    b_prev   a_prev
                 */
                
                C_arcs(c,Out,Left ) = a;
                C_arcs(c,Out,Right) = b;
                C_arcs(c,In ,Left ) = b_prev;
                C_arcs(c,In ,Right) = a_prev;
            }
            ++crossing_counter;
        }
    }

    if( invalid_leapQ )
    {
        if constexpr( !silentQ )
        {
            Msgr::eprint(tag, "Input long MacLeod code is invalid because it contains a leap greater than the arc count. Invalidating diagram.");
        }
        // Explicitly invalidation might be superflous if downstream code perfers to return a PD_T::InvalidDiagram. Nonetheless, we invalidate because it is actually not that expensive and it happens only on the unhappy path (when we have more severe problems).
        Reset_Private();
        return -1;
    }
    
    crossing_count = crossing_counter;
    arc_count      = CountActiveArcs();
    
    if( !std::cmp_equal(arc_count, arc_count_) )
    {
        if constexpr( !silentQ )
        {
            Msgr::eprint(tag, "Input long MacLeod code is invalid because arc_count != 2 * crossing_count. Invalidating diagram.");
        }
        // Explicitly invalidation might be superflous if downstream code perfers to return a PD_T::InvalidDiagram. Nonetheless, we invalidate because it is actually not that expensive and it happens only on the unhappy path (when we have more severe problems).
        Reset_Private();
        return -2;
    }
    
    return 0;
    
} // ReadLongMacLeodCode_Private

public:

/*!@brief **UNSAFE.** Read a long MacLeod code into the current diagram. The diagram will be reallocated only, if the previously allocated memory is too small.
 *
 * @return Integer error code: `0` on success and other values so that downstream routines can generated appropriate error message.
 */
template<bool silentQ = false, IntQ T, IntQ ExtInt, IntQ ExtInt2>
int ReadLongMacLeodCode(
    cptr<T>       code,
    const ExtInt  arc_count_,
    const ExtInt2 color,
    const bool    proven_minimalQ_ = false
)
{
    constexpr auto tag = ct_string("ReadLongMacLeodCode")
    + "<" + TypeName<T>
    + "," + TypeName<ExtInt>
    + "," + TypeName<ExtInt2>
    + ">";
    
    if( LockedQ() ) { LockMessage(tag); return 5; }
    
    return ReadLongMacLeodCode_Private(code, arc_count_, color, proven_minimalQ_ );
}

template<IntQ T, IntQ ExtInt, IntQ ExtInt2>
static PD_T FromLongMacLeodCode(
    cptr<T>       code,
    const ExtInt  arc_count_,
    const ExtInt2 color,
    const bool    proven_minimalQ_ = false
)
{
    constexpr auto tag = ct_string("FromLongMacLeodCode")
        + "<" + TypeName<T>
        + "," + TypeName<ExtInt>
        + "," + TypeName<ExtInt2>
        + ">";
    
//    TOOLS_PTIMER(timer,MethodName(tag));
    
    PD_T pd;
    
    const int info = pd.ReadLongMacLeodCode_Private(code, arc_count_, color, proven_minimalQ_);
    
    if( info )
    {
        Msgr::eprint(tag, "Failed due to an error. Returning invalid diagram.");
        return PD_T::InvalidDiagram();
    }
    
    return pd;
}

template<IntQ T, IntQ ExtInt, IntQ ExtInt2>
static PD_T FromLongMacLeodCode(
    cref<Tensor1<T,ExtInt>> code, const ExtInt2 color, const bool proven_minimalQ_ = false
)
{
    return FromLongMacLeodCode(code.data(), code.Size(), color, proven_minimalQ_);
}
