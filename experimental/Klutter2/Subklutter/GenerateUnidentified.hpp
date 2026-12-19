public:

Flag_T GenerateUnidentified(
    mref<Reapr_T> reapr,
    const Size_T embedding_trials,
    const Size_T rotation_trials
)
{
    Flag_T flag = Flag_T::NoChange;
    
    for( Size_T bucket_idx = buckets.size(); bucket_idx --> Size_T{0}; )
    {
        const Flag_T loc_flag = GenerateUnidentified(reapr, bucket_idx, embedding_trials, rotation_trials);
        
        if( loc_flag == Flag_T::Changed )
        {
            flag = Flag_T::Changed;
            continue;
        }
        else if( loc_flag == Flag_T::NoChange )
        {
            continue;
        }
        if( loc_flag == Flag_T::Identified )
        {
            flag = Flag_T::Changed;
            continue;
        }
        else if( loc_flag == Flag_T::SimplerDiagramDetected )
        {
            flag = Flag_T::Changed;
            continue;
        }
        else if( loc_flag == Flag_T::Failure )
        {
            return Flag_T::Failure;
        }
    }
    
    return flag;
}


// Start with bucket and generate new diagrams from all members and add them to this bucket. Whenever a newly generated key is found in another bucket, the buckets are merged. The return value is the id of the surviving bucket.

template<bool debugQ = false>
Flag_T GenerateUnidentified(
    mref<Reapr_T> reapr,
    const Size_T  bucket_idx_0,
    const Size_T  embedding_trials,
    const Size_T  rotation_trials
)
{
    TOOLS_PTIMER(timer, MethodName("GenerateUnidentified"));
 
//    constexpr bool   leverage_chiralityQ = true;
    
    constexpr Size_T max_projection_iter = 10;
    
    if( bucket_idx_0 >= buckets.size() ) { return Flag_T::NoChange; }
    
    if( buckets[bucket_idx_0].EmptyQ() ) { return Flag_T::NoChange; }
    
    // The current bucket index may change due to merges.
    Size_T bucket_idx = bucket_idx_0;
    
    Flag_T flag = Flag_T::NoChange;
    
    if constexpr ( debugQ )
    {
        logvalprint("bucket_idx",bucket_idx);
    }
    
    PD_T pd ( crossing_count );
    pd.Unlock();
    
    [[maybe_unused]] PD_T pd_1 ( crossing_count );
    pd_1.Unlock();
    
    
    for( Chiral::Group g_0 : Chiral::GroupElements )
    {

        // The current subbucket index may change due to merges, too.
        Chiral::Group g = g_0;

        stack.clear();
        
        // We put all keys from the starting key set to the stack.
        for( const Key_T & key : buckets[bucket_idx][g] )
        {
            stack.push_back(key);
        }
        
        while( !stack.empty() )
        {
            Klut_T::ReadKey(pd,stack.back());
            stack.pop_back();
            
            for( Size_T iter = 0; iter < embedding_trials; ++iter )
            {
                if constexpr ( debugQ ) { logvalprint("iter", iter); }
                
                LinkEmbedding_T emb = reapr.Embedding(pd,reapr.RandomRotation());
                
                for( Size_T rot = 0; rot < rotation_trials; ++rot )
                {
                    if constexpr ( debugQ ) { logvalprint("rot", rot); }
                    
                    Size_T projection_iter = 0;
                    int projection_flag = 0;
                    // TODO: Fix the precision issue caused by successive rotations.
                    emb.Transform( reapr.RandomRotation() );
                    projection_flag = emb.RequireIntersections();
                    
                    while( (projection_flag!=0) && (projection_iter < max_projection_iter) )
                    {
                        ++projection_iter;
                        // Rotate is a bit expensive do to an extra allocation and extra copying.
                        // But we land here really very, very, very seldomly.
                        // TODO: Fix the precision issue caused by successive rotations.
                        emb.Transform( reapr.RandomRotation() );
                        projection_flag = emb.RequireIntersections();
                    }
                    
                    if( projection_flag != 0 )
                    {
                        Msgr::eprint("GenerateUnidentified", emb.MethodName("FindIntersections"), " returned invalid status flag for ", max_projection_iter, " random rotation matrices. Something must be wrong. Returning an invalid diagram. Check your results carefully.");
                        return Flag_T::Failure;
                    }
                    
                    PDC_T pdc( emb );
                    
                    // We only accept pass-reduced diagrams. But we don't run Reapr.
                    //An instance of Reapr is sent only to prevent Simplify from creating its own instance (which will happen even if it the instance is not employed).
                    pdc.Simplify(reapr,
                        {
                            .compress_initialQ = false,
                            .local_opt_level   = 0,
                            .compressQ         = false,
                            .embedding_trials  = 0
                        }
                    );
                    
                    // We only collect diagrams that can be prime knots with crossing_count crossings.
                    if ( (pdc.DiagramCount() > Int(1)) || (pdc[0].CrossingCount() < crossing_count) )
                    {
                        // All the key in this bucket belong to diagrams that we don't want.
                        // So, we instruct DeleteBucket to remove their entries from lut.
                    
                        DeleteBucket<true>(bucket_idx);

                        return Flag_T::SimplerDiagramDetected;
                    }
                    
                    if ( pdc[0].CrossingCount() > crossing_count )
                    {
                        if constexpr ( debugQ )
                        {
                            logprint("Key exceeds length. Skipping it.");
                        }
                        continue;
                    }
                    
       
                    // Knot class of `pd` = knot class of `key`, divided by `h`.
                    auto [key,h] = Klut_T::ToMaximalKey(pdc[0]);
                    
                    // This is key's subbucket index.
                    SubbucketIdx_T u = {bucket_idx, g*h};

                    {
                        auto ptr = identified_lut.find(key);
                        
                        if( ptr != identified_lut.end() )
                        {
                            // Knot class of `key` is `symbols[knot_id]`.
                            const Id_T knot_id = ptr->second;
                            
                            // Knot class of buckets[bucket_idx][g  ] = symbols[knot_id] / h.
                            // Knot class of buckets[bucket_idx][g*h] = symbols[knot_id].
                            
                            IdentifyBucket(u, knot_id);
                            
                            return Flag_T::Identified;
                        }
                    }
                    
                    {
                        auto ptr = unidentified_lut.find(key);
                        
                        if( ptr != unidentified_lut.end() )
                        {
                            const SubbucketIdx_T other_u = ptr->second;
                            
                            if( u.first == other_u.first ) { continue; }
                            
                            u = MergeBuckets(u,other_u);
                            
                            // `u` is the new `SubbucketIdx_T` of `key`.
                            // We need to reconstruct the `SubbucketIdx_T` of the bucket that is still on `stack`.
                            bucket_idx = u.first;
                            g          = u.second / h;
                            
                            flag = Flag_T::Changed;
                            
                            continue;
                        }
                    }
                    
                    if constexpr ( debugQ )
                    {
                        logprint("Inserting new key ", key, " into subbucket ", ToString(u), ".");
                    }
                    buckets[u.first][u.second].insert(key);
                    unidentified_lut.insert({key, u});
                    
                    // We must not push this to `stack`, as this is in another subbucket.
                    // stack.push_back(key);
                    
                    flag = Flag_T::Changed;
                    
                } // for( Size_T rot = 0; rot < rotation_trials; ++rot )
                
            } // for( Size_T iter = 0; iter < embedding_trials; ++iter )
            
        } // while( !stack.empty() )
        
    }
    
    
    return flag;
}
