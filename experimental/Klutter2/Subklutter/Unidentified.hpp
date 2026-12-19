public:

Size_T UnidentifiedKeyCount() const
{
    return unidentified_lut.size();
}


/*!@brief This should be called only from LoadPlantriPDCodes.*/
bool InsertUnidentifiedKey( cref<Key_T> key )
{
    constexpr auto tag = ct_string("InsertUnidentifiedKey");
    
    if constexpr ( debugQ )
    {
        Msgr::logprint(tag, "(", Klut_T::KeyString(key), ")");
    }

    if( Klut_T::CrossingCount(key) > crossing_count )
    {
        Msgr::eprint(tag, "Diagram with too many crossings detected. Something must be wrong. Aborting.");
        TOOLS_DUMP(crossing_count);
        TOOLS_DUMP(Klut_T::CrossingCount(key));
        return false;
    }
    
    if( identified_lut.contains(key) )
    {
        // Nothing to be done here.
        return false;
    }
    
    auto [iter,insertedQ] = unidentified_lut.insert(
        { key, SubbucketIdx_T{buckets.size(), Chiral::Group::e} }
    );
    
    if( !insertedQ )
    {
        // Nothing to be done here.
        return false;
    }
    
    buckets.emplace_back(key);
    
    return true;
}


Size_T BucketCount() const
{
    Size_T count = 0;
    
    for( const auto & bucket : buckets )
    {
        count += !bucket.EmptyQ();
    }
    return count;
}

private:


// TODO: Needs rewrite.
/*!@brief This should be called only from GenerateUnindentified.*/
SubbucketIdx_T MergeBuckets( cref<SubbucketIdx_T> u_0, cref<SubbucketIdx_T> u_1 )
{
    if constexpr ( debugQ )
    {
        Msgr::logprint("MergeBuckets", "(", ToString(u_0), ",", ToString(u_1), ")");
    }

    // If both subbuckets are members of the same bucket, we don't do anything.
    if( u_0.first == u_1.first ) { return u_0; }
    
    SubbucketIdx_T u_target = u_0;
    SubbucketIdx_T u_source = u_1;
    
    // We always merge into the bucket with the smaller index.
    if( u_target.first > u_source.first )
    {
        std::swap(u_target,u_source);
    }
    
    if constexpr ( debugQ )
    {
        logvalprint("u_target",ToString(u_target));
        logvalprint("u_source",ToString(u_source));
        
        // TODO: We might want to swap the buckets so that buckets[i_0] is the smaller bucket.
        // TODO: Alas, we have to be careful: just swapping the buckets is not enough; we also have to edit the lut entries. Bad idea!
    }
    
    auto [b_target,g_target] = u_target;
    auto [b_source,g_source] = u_source;

    Bucket & bucket = buckets[b_target];
    
    for( Chiral::Group h : Chiral::GroupElements )
    {
        // Everything from subbucket `buckets[b_source][g_source * h]` has to be moved to `buckets[b_target,g_target * h]`.
        
        Chiral::Group g = g_target * h;
        
        for( const Key_T & key : buckets[b_source][g_source * h] )
        {
            bucket[g].insert(key);
            unidentified_lut[key] = SubbucketIdx_T{b_target,g};
        }
    }
    
    // We do not want to erase the lut-entries that belong to this bucket because we have already set them to the correct values.
    DeleteBucket<false>(b_source);
    
    return u_target;
}


private:
/*!@brief This should be called only from GenerateUnindentified.*/
template<bool cleanse_lutQ>
void DeleteBucket( Size_T bucket_idx )
{
    if constexpr ( debugQ )
    {
        Msgr::logprint("DeleteBucket", "<", to_ct_string(cleanse_lutQ), ">(", bucket_idx, ")");
    }
    
    if( bucket_idx >= buckets.size() )
    {
        Msgr::eprint("DeleteBucket", "Bucket with index ", bucket_idx, " does not exist. Doing nothing");
    }
    
    if constexpr ( cleanse_lutQ )
    {
        for( auto g : Chiral::GroupElements )
        {
            for( const Key_T & key : buckets[bucket_idx][g] )
            {
                unidentified_lut.erase(key);
            }
        }
    }
    
    const Size_T p = bucket_idx + Size_T{1};
    
    if( p == buckets.size() )
    {
        buckets.pop_back();
        while( !buckets.empty() && buckets.back().EmptyQ() )
        {
            buckets.pop_back();
        }
    }
    else
    {
        buckets[bucket_idx].Clear();
    }
}
