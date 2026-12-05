private:

template<bool testQ = true, IntQ ExtInt>
std::string_view FindName_impl( cref<Key_T> key, ExtInt n  )
{
    const Size_T c = static_cast<Size_T>(n);
    
    if constexpr( testQ )
    {
        if( std::cmp_less(n,3) || std::cmp_greater(c,CrossingCount()) )
        {
            return "NotFound";
        }
    }
    return subtables[c].FindName(key);
}

public:

template<IntQ ExtInt>
std::string_view FindName( cref<Key_T> key, ExtInt n  )
{
    const Size_T c = static_cast<Size_T>(n);
    
    if( std::cmp_less(n,3) || std::cmp_greater(c,CrossingCount()) )
    {
        return "NotFound";
    }
    return FindName_impl<false>(key,c);
}

std::string_view FindName( cref<Key_T> key )
{
    const Size_T c = static_cast<Size_T>(CrossingCount(key));
    
    if( std::cmp_less(c,3) || std::cmp_greater(c,CrossingCount()) )
    {
        return "NotFound";
    }
    return FindName_impl<false>(key,c);
}


template<typename T, IntQ ExtInt>
std::string_view FindName( cptr<T> s_mac_leod, ExtInt n )
{
    const Size_T c = static_cast<Size_T>(n);
    
    if( std::cmp_less(n,3) || std::cmp_greater(c,CrossingCount()) )
    {
        return "NotFound";
    }
    return FindName_impl<false>( MacLeodCodeToKey(s_mac_leod,c), c );
}

/*!@brief Return the name of the knot class belonging to the MacLeodCode `s_mac_leod`; returns `"NotFound"` if it is not found in the lookup table.*/
template<typename T, IntQ ExtInt>
std::string_view FindName( cref<Tensor1<T,ExtInt>> s_mac_leod )
{
    return FindName( &s_mac_leod[0], static_cast<Size_T>(s_mac_leod.Size()) );
}

/*!@brief Return the name of the knot class belonging to the MacLeodCode `s_mac_leod`; returns `"NotFound"` if it is not found in the lookup table.*/
template<typename T>
std::string_view FindName( cref<std::vector<T>> s_mac_leod )
{
    return FindName( &s_mac_leod[0], s_mac_leod.size() );
}

std::string_view FindName( std::string_view s_mac_leod )
{
    return FindName( &s_mac_leod[0], s_mac_leod.size() );
}

/*!@brief Return the name of the knot class belonging to the `PlanarDiagram` `pd`; returns `"NotFound"` if it is not found in the lookup table.*/
template<IntQ ExtInt>
std::string_view FindName( cref<PlanarDiagram<ExtInt>> pd )
{
    if( pd.InvalidQ() ) { return "Invalid"; }
    
    const Size_T c = static_cast<Size_T>(pd.CrossingCount());
    
    if( std::cmp_less(c,3) || std::cmp_greater(c, CrossingCount()) ) { return "NotFound"; }
    
    if( pd.LinkComponentCount() > Int(1) ) { return "NotFound"; }
    
    pd.template WriteMacLeodCode<CodeInt>(s_mac_leod_buffer.data());
    
    return FindName( &s_mac_leod_buffer[0], c );
}


std::string_view FindName( cref<FindIdResult_T> r )
{
    // TODO: Needs improvement by using result.err.
    if( r.id == invalid )
    {
        return "Invalid";
    }
    else if( r.id == error )
    {
        return "Error";
    }
    else if( r.id == not_found )
    {
        return "NotFound";
    }
    else if( std::cmp_less(r.c,3) || std::cmp_greater(r.c,CrossingCount()) )
    {
        return "NotFound";
    }
    else
    {
        return subtables[r.c].KnotName(r.id);
    }
}
