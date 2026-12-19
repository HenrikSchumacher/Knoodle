public:

template<typename ExtInt>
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

//    logvalprint("L[0]", OutString::FromVector(&L[0][0],m));
//    logvalprint("L[1]", OutString::FromVector(&L[1][0],m));
//    logvalprint("L[2]", OutString::FromVector(&L[2][0],m));
//    logvalprint("L[3]", OutString::FromVector(&L[3][0],m));
    

//    auto pd_00 = pd.CachelessCopy();
//    pd_00.Unlock();
//    pd_00.ChiralityTransform(0,0);
//    TOOLS_LOGDUMP(pd_00.LongMacLeodCode());
//    
//    auto pd_01 = pd.CachelessCopy();
//    pd_01.Unlock();
//    pd_01.ChiralityTransform(0,1);
//    TOOLS_LOGDUMP(pd_01.LongMacLeodCode());
//    
//    auto pd_10 = pd.CachelessCopy();
//    pd_10.Unlock();
//    pd_10.ChiralityTransform(1,0);
//    TOOLS_LOGDUMP(pd_10.LongMacLeodCode());
//    
//    auto pd_11 = pd.CachelessCopy();
//    pd_11.Unlock();
//    pd_11.ChiralityTransform(1,1);
//    TOOLS_LOGDUMP(pd_11.LongMacLeodCode());
    
    
    return {
        MacLeodCodeToKey(&S[0][0], n),
        MacLeodCodeToKey(&S[1][0], n),
        MacLeodCodeToKey(&S[2][0], n),
        MacLeodCodeToKey(&S[3][0], n)
    };
}


template<typename ExtInt>
static std::pair<Key_T,Chiral::Group> ToMaximalKey( cref<PlanarDiagram<ExtInt>> pd )
{
    // TODO: This can be optimized. We can maximize over cyclic permutations, the 180 degree rotation _and_ the reflect in one loop.
    // TODO: Then we have to do the same also for the reverse key.
    // TODO: So we don't have to generate all 4 keys.
    auto k = ToKeyQuadruple(pd);

    UInt8 g_max = 0;
    
    for( UInt8 g = 1; g < UInt8{4}; ++g )
    {
        if( k[g] > k[g_max] ) { g_max = g; }
    }

    // DEBUGGING
    
    Check_ToMaximalKey(pd,k[g_max],Chiral::Group{g_max});
    
    return {k[g_max], Chiral::Group{g_max}};
}

template<typename ExtInt>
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
                        
