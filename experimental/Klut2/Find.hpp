private:

    template<bool testQ = true, IntQ ExtInt>
    KnotSymbol_T Find_impl( cref<Key_T> key, ExtInt n )
{
        const Size_T c = static_cast<Size_T>(n);
        
        if constexpr( testQ )
        {
            if( std::cmp_less(n,3) || std::cmp_greater(c,CrossingCount()) )
            {
                return KnotSymbol_T::Unknown();
            }
        }
        
        return subtables[c].Find(key);
    }

public:

    KnotSymbol_T Find( cref<Key_T> key )
    {
        return Find_impl<true>(key,MacLeodCodeLength(key));
    }

    template<typename T, IntQ ExtInt>
        KnotSymbol_T Find( cptr<T> s_mac_leod, ExtInt n )
    {
        const Size_T c = static_cast<Size_T>(n);
        
        if( std::cmp_less(n,3) || std::cmp_greater(c,CrossingCount()) )
        {
            return KnotSymbol_T::Unknown();
        }
        return Find_impl<false>( MacLeodCodeToKey(s_mac_leod,c), c );
    }


    template<IntQ ExtInt>
    KnotSymbol_T Find( cref<PlanarDiagram<ExtInt>> pd )
    {
        
        return Find(ToKey(pd));
}
