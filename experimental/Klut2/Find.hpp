public:

/*!@brief Lookup from planar diagram.*/
template<IntQ ExtInt>
KnotSymbol_T Find( cref<PlanarDiagram<ExtInt>> pd ) const
{
    const Size_T c = static_cast<Size_T>(pd.CrossingCount());
    
    if( std::cmp_less(c,3) || std::cmp_greater(c,CrossingCount()) )
    {
        return KnotSymbol_T::Unknown();
    }

    return subtables[c].Find(pd);
}

/*!@brief Lookup from MacLeod code and length. This can be used when it is easier to send the code than he diagram.*/
template<IntQ T, IntQ ExtInt>
KnotSymbol_T Find( cptr<T> s_mac_leod, ExtInt n ) const
{
    const Size_T c = static_cast<Size_T>(n);
    
    if( std::cmp_less(n,3) || std::cmp_greater(c,CrossingCount()) )
    {
        return KnotSymbol_T::Unknown();
    }

    return subtables[c].Find(s_mac_leod);
}

/*!@brief Lookup from key. Users will seldomly use this.*/
KnotSymbol_T Find( cref<Key_T> key ) const
{
    const Size_T c = MacLeodCodeLength(key);
    
    if( std::cmp_less(c,3) || std::cmp_greater(c,CrossingCount()) )
    {
        return KnotSymbol_T::Unknown();
    }
    
    return subtables[c].Find(key);
}
