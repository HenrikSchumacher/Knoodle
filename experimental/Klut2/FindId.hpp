public:

struct FindIdResult_T
{
    Size_T c   = 0;
    Id_T   id  = 0;
    Flag_T err = Flag_T::Failed;
};

private:

template<bool testQ = true, IntQ ExtInt>
FindIdResult_T FindId_impl( cref<Key_T> key, ExtInt n )
{
    const Size_T c = static_cast<Size_T>(n);
    
    if constexpr( testQ )
    {
        if( std::cmp_less(n,3) || std::cmp_greater(c,CrossingCount()) )
        {
            return FindIdResult_T{c,not_found,Flag_T::NotFound};
        }
    }
    const Lut_T::FindResult_T r = subtables[c].FindId(key);
    
    return FindIdResult_T{c,r.val,r.err};
}

public:


FindIdResult_T FindId( cref<Key_T> key )
{
    return FindId_impl<true>(key,MacLeodCodeLength(key));
}


template<typename T, IntQ ExtInt>
FindIdResult_T FindId( cptr<T> s_mac_leod, ExtInt n )
{
    const Size_T c = static_cast<Size_T>(n);
    
    if( std::cmp_less(n,3) || std::cmp_greater(c,CrossingCount()) )
    {
        return FindIdResult_T{c,not_found,Flag_T::NotFound};
    }
    return FindId_impl<false>( MacLeodCodeToKey(s_mac_leod,c), c );
}



/*!@brief Return the number of crossings and the ID of the knot class belonging to the `PlanarDiagram` `pd`; ID will be `not_found` if it is not found in the lookup table.*/
template<IntQ ExtInt>
FindIdResult_T FindId( cref<PlanarDiagram<ExtInt>> pd )
{
    if( pd.InvalidQ() )
    {
        return {Size_T{0},invalid,Flag_T::InvalidQuery};
    }
    
    Size_T c = static_cast<Size_T>(pd.CrossingCount());
    
    if( std::cmp_less(c,3) ||std::cmp_greater(c, CrossingCount()) )
    {
        return {c,not_found,Flag_T::NotFound};
    }
    
    if( pd.LinkComponentCount() > Int{1} )
    {
        return {c,invalid,Flag_T::InvalidQuery};
    }
    
    pd.template WriteMacLeodCode<CodeInt>(s_mac_leod_buffer.data());
    
    return FindId( &s_mac_leod_buffer[0], c );
}

// Syntax sugar.

/*!@brief Return the number of crossings and the ID of the knot class belonging to the MacLeodCode `s_mac_leod`; ID will be `not_found` if it is not found in the lookup table.*/
template<typename T, IntQ ExtInt>
FindIdResult_T FindId( cref<Tensor1<T,ExtInt>> s_mac_leod )
{
    return FindId( &s_mac_leod[0], static_cast<Size_T>(s_mac_leod.Size()) );
}

/*!@brief Return the number of crossings and the ID of the knot class belonging to the MacLeodCode `s_mac_leod`; ID will be `not_found` if it is not found in the lookup table.*/
template<typename T>
FindIdResult_T FindId( cref<std::vector<T>> s_mac_leod )
{
    return FindId( &s_mac_leod[0], s_mac_leod.size() );
}

//FindIdResult_T FindId( std::string_view s_mac_leod )
//{
//    return FindId( &s_mac_leod[0], s_mac_leod.size() );
//}
