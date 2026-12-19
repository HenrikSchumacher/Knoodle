public:

template<IntQ ExtInt>
static std::array<Key_T,4> ToKeyQuadruple( cref<PlanarDiagram<ExtInt>> pd )
{
    const Size_T m = static_cast<Size_T>(pd.ArcCount());
    
    if( m > max_arc_count )
    {
        return {InvalidKey,InvalidKey,InvalidKey,InvalidKey};
    }

    const Size_T n = static_cast<Size_T>(pd.CrossingCount());
    
    ExtInt  workspace [max_arc_count];
    CodeInt L [4][max_arc_count];
    CodeInt S [4][max_crossing_count];
    
    pd.LongMacLeodCode_WriteUncycled(&L[0][0], workspace);
    
    PD_T::LongMacLeodCode_WriteChiralSiblings(
        &L[0][0], &L[1][0], &L[2][0], &L[3][0], m
    );
    PD_T::LongMacLeodCode_to_MacLeodCode(&L[0][0], &S[0][0], n);
    PD_T::LongMacLeodCode_to_MacLeodCode(&L[1][0], &S[1][0], n);
    PD_T::LongMacLeodCode_to_MacLeodCode(&L[2][0], &S[2][0], n);
    PD_T::LongMacLeodCode_to_MacLeodCode(&L[3][0], &S[3][0], n);
    
    return {
        MacLeodCodeToKey(&S[0][0], n),
        MacLeodCodeToKey(&S[1][0], n),
        MacLeodCodeToKey(&S[2][0], n),
        MacLeodCodeToKey(&S[3][0], n)
    };
}

template<IntQ T, IntQ ExtInt>
static std::array<Key_T,4> ToKeyQuadruple( cptr<T> s_mac_leod, ExtInt c_count )
{
    const Size_T n = static_cast<Size_T>(c_count);
    
    if( n > max_crossing_count )
    {
        return {InvalidKey,InvalidKey,InvalidKey,InvalidKey};
    }

    const Size_T m = 2 * n;
    
    CodeInt L [4][max_arc_count];
    CodeInt S [4][max_crossing_count];
    
    PD_T::MacLeodCode_to_LongMacLeodCode(s_mac_leod, &L[0][0], n);
    
    PD_T::LongMacLeodCode_WriteChiralSiblings(
        &L[0][0], &L[1][0], &L[2][0], &L[3][0], m
    );
    PD_T::LongMacLeodCode_to_MacLeodCode(&L[0][0], &S[0][0], n);
    PD_T::LongMacLeodCode_to_MacLeodCode(&L[1][0], &S[1][0], n);
    PD_T::LongMacLeodCode_to_MacLeodCode(&L[2][0], &S[2][0], n);
    PD_T::LongMacLeodCode_to_MacLeodCode(&L[3][0], &S[3][0], n);
    
    return {
        MacLeodCodeToKey(&S[0][0], n),
        MacLeodCodeToKey(&S[1][0], n),
        MacLeodCodeToKey(&S[2][0], n),
        MacLeodCodeToKey(&S[3][0], n)
    };
}


static std::array<Key_T,4> ToKeyQuadruple( cref<Key_T> key )
{
    const Size_T n = MacLeodCodeLength(key);
    
    if( n > max_crossing_count )
    {
        return {InvalidKey,InvalidKey,InvalidKey,InvalidKey};
    }

    const Size_T m = 2 * n;
    
    CodeInt L [4][max_arc_count];
    CodeInt S [4][max_crossing_count];
    
    KeyToMacLeodCode(key, &S[0][0], n);
    PD_T::MacLeodCode_to_LongMacLeodCode(&S[0][0], &L[0][0], n);
    
    PD_T::LongMacLeodCode_WriteChiralSiblings(
        &L[0][0], &L[1][0], &L[2][0], &L[3][0], m
    );
    PD_T::LongMacLeodCode_to_MacLeodCode(&L[0][0], &S[0][0], n);
    PD_T::LongMacLeodCode_to_MacLeodCode(&L[1][0], &S[1][0], n);
    PD_T::LongMacLeodCode_to_MacLeodCode(&L[2][0], &S[2][0], n);
    PD_T::LongMacLeodCode_to_MacLeodCode(&L[3][0], &S[3][0], n);
    
    return {
        MacLeodCodeToKey(&S[0][0], n),
        MacLeodCodeToKey(&S[1][0], n),
        MacLeodCodeToKey(&S[2][0], n),
        MacLeodCodeToKey(&S[3][0], n)
    };
}

private:

static std::pair<Key_T,Chiral::Group> MaximizeQuadruple( cref<std::array<Key_T,4>> k )
{
    UInt8 g_max = 0;
    
    for( UInt8 g = 1; g < UInt8{4}; ++g )
    {
        if( k[g] > k[g_max] ) { g_max = g; }
    }
    
    return {k[g_max], Chiral::Group{g_max}};
}

public:

template<IntQ ExtInt>
static std::pair<Key_T,Chiral::Group> ToMaximalKey( cref<PlanarDiagram<ExtInt>> pd )
{
    return MaximizeQuadruple(ToKeyQuadruple(pd));
}

template<IntQ T, IntQ ExtInt>
static std::pair<Key_T,Chiral::Group> ToMaximalKey( cptr<T> s_mac_leod, ExtInt n )
{
    return MaximizeQuadruple(ToKeyQuadruple(s_mac_leod,n));
}

static std::pair<Key_T,Chiral::Group> ToMaximalKey( cref<Key_T> key )
{
    return MaximizeQuadruple(ToKeyQuadruple(key));
}

template<IntQ ExtInt>
static bool Check_ToMaximalKey( cref<PlanarDiagram<ExtInt>> pd, cref<Key_T> key, Chiral::Group g )
{
    PD_T pd_new (pd);
    pd_new.Unlock();
    pd_new.ChiralityTransform(g);
    
    if( ToKey(pd_new) == key ) { return true; };
    
    Msgr::eprint("Check_ToMaximalKey", "Bug in ToMaximalKey.");
    TOOLS_LOGDUMP(key);
    TOOLS_LOGDUMP(g);
    TOOLS_LOGDUMP(ToKey(pd_new));
    
    return false;
}
                        
