public:

template<IntQ T>
static bool LongMacLeodCode_Check( cptr<T> l_mac_leod, IntQ auto a_count )
{
    T m = static_cast<T>(a_count);
    
    for( T a = 0; a < m; ++a )
    {
        const T    a_code   = l_mac_leod[a];
        const T    a_leap   = static_cast<T>(a_code >> T{2});
        const bool a_overQ  = bool(a_code & T{2});
        const bool a_rightQ = bool(a_code & T{1});
        
        const T    b_leap   = static_cast<T>(m - a_leap);
        const bool b_overQ  = !a_overQ;
        const bool b_rightQ = a_rightQ;
        const T    b_code   = static_cast<T>(b_leap << T{2}) | static_cast<T>(T{b_overQ} << T{1})| static_cast<T>(b_rightQ);
    
        
        const T b = (a >= b_leap) ? static_cast<T>(a - b_leap) : static_cast<T>(a + a_leap);
        
        if( l_mac_leod[b] != b_code )
        {
            Msgr::eprint("LongMacLeodCode_Check", "problem at a = ", a, " (code[a] = ", l_mac_leod[a],  "), b = ", b, " (code[b] = ", l_mac_leod[b],  "). Code at b should be ", b_code, ".");
            return false;
        }
    }
    
    return true;
}

template<IntQ S, IntQ T>
static void LongMacLeodCode_to_MacLeodCode(
    cptr<S> l_mac_leod, mptr<T> s_mac_leod, IntQ auto c_count
)
{
    TOOLS_PTIMER(timer,MethodName("LongMacLeodCode_to_MacLeodCode")
        + "<" + TypeName<S>
        + "," + TypeName<T>
        + ">");
    
    const T n = static_cast<T>(c_count);
    const T m = static_cast<T>(T{2} * n);
    
//    // DEBUGGING
//    if( !LongMacLeodCode_Check(l_mac_leod,m) )
//    {
//        Msgr::eprint("LongMacLeodCode_to_MacLeodCode", "Input l_mac_leod is invalid.");
//    }
    
    T j = 0; // where to write in s_mac_leod
    
    for( T a = 0; a < m; ++a )
    {
        T code = int_cast<T>(l_mac_leod[a]);
        T leap = static_cast<T>(code >> 2);
        if( std::cmp_less(a + leap, m) )
        {
            s_mac_leod[j] = code;
            ++j;
        }
    }
}

template<IntQ S, IntQ T>
static void MacLeodCode_to_LongMacLeodCode(
    cptr<S> s_mac_leod, mptr<T> l_mac_leod, IntQ auto c_count
)
{
    TOOLS_PTIMER(timer,MethodName("MacLeodCode_to_LongMacLeodCode")
        + "<" + TypeName<S>
        + "," + TypeName<T>
        + ">");
    
    const T n = static_cast<T>(c_count);
    const T m = static_cast<T>(T{2} * n);
    
    constexpr T undefined = 0;
    
    // 0 cannot occur in a MacLeod code, so we can use it to signal "undefined".
    fill_buffer( l_mac_leod, undefined, m );
    
    T a = 0; // where to write in mac_leod
    
    for( T j = 0; j < n; ++j )
    {
        // Move to next empty position.
        while( l_mac_leod[a] != undefined ) { ++a; }
        
        const T    a_code   = static_cast<T>(s_mac_leod[j]); // TODO: Use int_cast?
        const T    a_leap   = static_cast<T>(a_code >> T{2});
        const bool a_overQ  = bool(a_code & T{2});
        const bool a_rightQ = bool(a_code & T{1});

        const T    b        = static_cast<T>(a + a_leap);
        const T    b_leap   = static_cast<T>(m - a_leap);
        const bool b_overQ  = !a_overQ;
        const bool b_rightQ = a_rightQ;
        const T    b_code   = static_cast<T>(static_cast<T>(b_leap << T{2}) | static_cast<T>(T(b_overQ) << T{1}) | T(b_rightQ));
        
        l_mac_leod[a] = a_code;
        l_mac_leod[b] = b_code;
        ++a;
    }
    
//    // DEBUGGING
//    if( !LongMacLeodCode_Check(l_mac_leod,m) )
//    {
//        Msgr::eprint("MacLeodCode_to_LongMacLeodCode", "Output l_mac_leod is invalid.");
//    }
}

