public:

//template<typename ExtInt>
//static std::pair<Key_T,Chiral::Group> ToMaximalKey( cref<PlanarDiagram<ExtInt>> pd )
//{
//    const Size_T m = pd.ArcCount();
//    
//    if( m > max_arc_count )
//    {
//        return {InvalidKey,Chiral::Group::e};
//    }
//
//    const Size_T n = pd.CrossingCount();
//    
//    ExtInt  workspace [max_arc_count];
//    CodeInt L [2][2][max_arc_count];
//    CodeInt S [max_crossing_count];
//    
//    pd.WriteLongMacLeodCode_Uncycled(&L[0][0][0], workspace);
//    Chiral::Group g = PD_T::LongMacLeodCode_MaximizeChiral(
//        &L[0][0][0], &L[0][1][0], &L[1][0][0], &L[1][1][0], m
//    );
//    PD_T::LongMacLeodCode_to_MacLeodCode(&L[0][0][0], &S[0], n);
//    return {MacLeodCodeToKey(&S[0], n), g};
//}

template<IntQ T, IntQ ExtInt>
static std::pair<Key_T,Chiral::Group> ToMaximalKey( cptr<T> s_mac_leod, ExtInt c_count )
{
    const Size_T n = ToSize_T(c_count);
    
    logvalprint("input key", OutString::FromVector(s_mac_leod,n));
    
    if( n > max_crossing_count )
    {
        Msgr::eprint("ToMaximalKey", "Size of code is too long.");
        return {InvalidKey,Chiral::Group::e};
    }

    const Size_T m = n * Size_T{2};

    CodeInt L [2][2][max_arc_count];
    CodeInt S [2][2][max_crossing_count];
    
    PD_T::MacLeodCode_to_LongMacLeodCode(s_mac_leod, &L[0][0][0], n);
    
    logvalprint("input long key", OutString::FromVector(&L[0][0][0],m));
    
    print("A");
    PD_T::LongMacLeodCode_WriteChiralSiblings(
        &L[0][0][0], &L[0][1][0], &L[1][0][0], &L[1][1][0], m
    );
    print("B");
    PD_T::LongMacLeodCode_to_MacLeodCode(&L[0][0][0], &S[0][0][0], n);
    print("C");
    PD_T::LongMacLeodCode_to_MacLeodCode(&L[0][1][0], &S[0][1][0], n);
    print("D");
    PD_T::LongMacLeodCode_to_MacLeodCode(&L[1][0][0], &S[1][0][0], n);
    print("E");
    PD_T::LongMacLeodCode_to_MacLeodCode(&L[1][1][0], &S[1][1][0], n);
    print("F");
    const Key_T k [4] = {
        MacLeodCodeToKey(&S[0][0][0], n),
        MacLeodCodeToKey(&S[0][1][0], n),
        MacLeodCodeToKey(&S[1][0][0], n),
        MacLeodCodeToKey(&S[1][1][0], n)
    };
    print("G");
    constexpr Chiral::Group g [4] = {
        Chiral::Transform(Chiral::Group::e, 0, 0),
        Chiral::Transform(Chiral::Group::e, 0, 1),
        Chiral::Transform(Chiral::Group::e, 1, 0),
        Chiral::Transform(Chiral::Group::e, 1, 1)
    };
    
    int i_min = 0;
    
    for( int i = 0; i < 4; ++i )
    {
        if( k[i] < k[i_min] )
        {
            i_min = i;
        }
    }

    logvalprint("output key", k[i_min]);
    logvalprint("g", ToString(g[i_min]));
    
    return {k[i_min], g[i_min]};
    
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
}
