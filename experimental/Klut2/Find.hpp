public:

KnotSymbol_T Find( cref<Key_T> key ) const
{
    const Size_T c = MacLeodCodeLength(key);
    
    if( std::cmp_less(c,3) || std::cmp_greater(c,CrossingCount()) )
    {
        return KnotSymbol_T::Unknown();
    }
    
    return subtables[c].Find(key);
}

template<typename T, IntQ ExtInt>
KnotSymbol_T Find( cptr<T> s_mac_leod, ExtInt n ) const
{
    const Size_T c = static_cast<Size_T>(n);
    
    if( std::cmp_less(n,3) || std::cmp_greater(c,CrossingCount()) )
    {
        return KnotSymbol_T::Unknown();
    }
    
    const Key_T key = MacLeodCodeToKey(s_mac_leod,c);

    return subtables[c].Find(key);
}


template<IntQ ExtInt>
KnotSymbol_T Find( cref<PlanarDiagram<ExtInt>> pd ) const
{
    const Size_T c = static_cast<Size_T>(pd.CrossingCount());
    
    if( std::cmp_less(c,3) || std::cmp_greater(c,CrossingCount()) )
    {
        return KnotSymbol_T::Unknown();
    }
    
    const Key_T key = ToKey(pd);
    
    return subtables[c].Find(key);
}
