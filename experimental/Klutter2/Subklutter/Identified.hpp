Size_T IdentifiedKeyCount() const
{
    return identified_lut.size();
}

/*!@brief Insert a key `key` as number `id` into `identified_lut`. This should be called only by LoadKnotInfo.*/
int InsertIdentifiedKey( cref<Key_T> key, Id_T knot_id )
{
    // This is called only by LoadKnotInfo.
    if constexpr ( debugQ )
    {
        Msgr::logprint("InsertIdentifiedKey", Klut_T::KeyString(key), ",", knot_id, ")");
    }

    if( Klut_T::CrossingCount(key) != crossing_count )
    {
        if constexpr ( debugQ )
        {
            Msgr::logprint("InsertIdentifiedKey", "CrossingCount(key) does not coincide with crossing_count. Key ignored.");
        }
        return 2;
    }
    
    auto [iter,insertedQ] = identified_lut.insert({key,knot_id});
    
    // If we did not insert, then communicate this upstream.
    return insertedQ ? 0 : 1;
}



// TODO: Needs rewrite.
/*!@brief Declare that the knot class of subbucket `buckets[bucket_idx][g]` is `symbol[knot_id]`. */
void IdentifyBucket( cref<SubbucketIdx_T> u, Id_T knot_id )
{
    if constexpr ( debugQ )
    {
        Msgr::logprint("IdentifyBucket","(", ToString(u), ", ", knot_id, ")");
    }
    
    auto [bucket_idx, g] = u;

    
    // The knot class of subbucket buckets[bucket_idx][e] is K.
    KnotSymbol_T K  = symbols[knot_id] / g;
    
    Bucket & bucket = buckets[bucket_idx];
    
    for( Chiral::Group h : Chiral::GroupElements )
    {
        KnotSymbol_T Kh = K * h;
        
        // The knot class of subbucket buckets[bucket_idx][h] is K * h.
        auto ptr = symbol_lut->find(Kh);
        
        if( ptr == symbol_lut->end() )
        {
            Msgr::eprint("IdentifyBucket", "Requested knot symbol ", ToString(Kh), " not found in `symbol_lut`.");
            continue;
        }
        
        auto id = ptr->second;
        
        for( const Key_T & key : bucket[h] )
        {
            (void)identified_lut.insert({key,id});
        }
    }
    
    if constexpr ( debugQ )
    {
        Msgr::logprint("DeleteBucket","<true>(", bucket_idx, ");");
    }
    
    this->template DeleteBucket<true>(bucket_idx);
}
