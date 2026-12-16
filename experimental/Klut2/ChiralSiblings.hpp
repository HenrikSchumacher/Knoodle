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
    CodeInt L [2][2][max_arc_count];
    CodeInt S [2][2][max_crossing_count];
    
    pd.LongMacLeodCode_WriteUncycled(&L[0][0][0], workspace);
    PD_T::LongMacLeodCode_WriteChiralSiblings(
        &L[0][0][0], &L[0][1][0], &L[1][0][0], &L[1][1][0], m
    );
    PD_T::LongMacLeodCode_to_MacLeodCode(&L[0][0][0], &S[0][0][0], n);
    PD_T::LongMacLeodCode_to_MacLeodCode(&L[0][1][0], &S[0][1][0], n);
    PD_T::LongMacLeodCode_to_MacLeodCode(&L[1][0][0], &S[1][0][0], n);
    PD_T::LongMacLeodCode_to_MacLeodCode(&L[1][1][0], &S[1][1][0], n);

//    logvalprint("L[0][0]", OutString::FromVector(&L[0][0][0],m));
//    logvalprint("L[0][1]", OutString::FromVector(&L[0][1][0],m));
//    logvalprint("L[1][0]", OutString::FromVector(&L[1][0][0],m));
//    logvalprint("L[1][1]", OutString::FromVector(&L[1][1][0],m));
    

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
        MacLeodCodeToKey(&S[0][0][0], n),
        MacLeodCodeToKey(&S[0][1][0], n),
        MacLeodCodeToKey(&S[1][0][0], n),
        MacLeodCodeToKey(&S[1][1][0], n)
    };
}


template<typename ExtInt>
static std::pair<Key_T,Chiral::Group> ToMaximalKey( cref<PlanarDiagram<ExtInt>> pd )
{
    auto k = ToKeyQuadruple(pd);

    constexpr Chiral::Group g [4] = {
        Chiral::Transform(Chiral::Group::e, 0, 0),
        Chiral::Transform(Chiral::Group::e, 0, 1),
        Chiral::Transform(Chiral::Group::e, 1, 0),
        Chiral::Transform(Chiral::Group::e, 1, 1)
    };
    
//    logvalprint("g[0]", g[0]);
//    logvalprint("g[1]", g[1]);
//    logvalprint("g[2]", g[2]);
//    logvalprint("g[3]", g[3]);
    
    Size_T i_max = 0;
    
    for( Size_T i = 1; i < Size_T{4}; ++i )
    {
        if( k[i] > k[i_max] ) { i_max = i; }
    }

//    logvalprint("output key", k[i_min]);
//    logvalprint("g", ToString(g[i_min]));
    
    return {k[i_max], g[i_max]};
}


//    Chiral::Group g = PD_T::LongMacLeodCode_MaximizeChiral(
//        &L[0][0][0], &L[0][1][0], &L[1][0][0], &L[1][1][0], m
//    );
//
//    PD_T::LongMacLeodCode_to_MacLeodCode(&L[0][0][0], &S[0], n);
//
//    logvalprint("output key", OutString::FromVector(&S[0],n));
//    logvalprint("g", ToString(g));
//
//    return {MacLeodCodeToKey(&S[0], n), g};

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
                        
