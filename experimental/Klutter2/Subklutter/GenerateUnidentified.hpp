public:

Flag_T GenerateUnidentified(
    mref<Reapr_T> reapr,
    const Size_T embedding_trials,
    const Size_T rotation_trials
)
{
    Flag_T flag = Flag_T::NoChange;
    
    for( Size_T uid = unidentified_buckets.size(); uid --> Size_T{0}; )
    {
        const Flag_T loc_flag = GenerateUnidentified(reapr, uid, embedding_trials, rotation_trials);
        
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
    const Size_T  uid_0,
    const Size_T  embedding_trials,
    const Size_T  rotation_trials
)
{
    TOOLS_PTIMER(timer, MethodName("GenerateUnidentified"));
 
//    constexpr bool   leverage_chiralityQ = true;
    
    constexpr Size_T max_projection_iter = 10;
    
    if( uid_0 >= unidentified_buckets.size() ) { return Flag_T::NoChange; }
    
    if( unidentified_buckets[uid_0].empty() ) { return Flag_T::NoChange; }
    
    // The current bucket index may change due to merges.
    Size_T uid = uid_0;
    
    Flag_T flag = Flag_T::NoChange;
    
    if constexpr ( debugQ )
    {
        logvalprint("uid",uid);
    }

    stack.clear();
    
    // We put all keys from the starting key set to the stack.
    for( const Key_T & key : unidentified_buckets[uid] )
    {
        stack.push_back(key);
    }
    
//    const Int threshold = Max(crossing_count,max_n);

    PD_T pd ( crossing_count );
    pd.Unlock();
    
    [[maybe_unused]] PD_T pd_1 ( crossing_count );
    pd_1.Unlock();
    
    while( !stack.empty() )
    {
        Klut_T::ReadKey(pd,stack.back());
        stack.pop_back();
        
        for( Size_T iter = 0; iter < embedding_trials; ++iter )
        {
            if constexpr ( debugQ ) { logvalprint("iter",iter); }
            
            LinkEmbedding_T emb = reapr.Embedding(pd,reapr.RandomRotation());
            
            for( Size_T rot = 0; rot < rotation_trials; ++rot )
            {
                if constexpr ( debugQ ) { logvalprint("rot",rot); }
                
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
                
                Key_T key = Klut_T::ToKey(pdc[0]);
                
                // TODO: Can we employ chiral siblings here?
                
                // TODO: We can merge buckets, but must transform all keys from one bucket accordingly.
                
//                if constexpr ( leverage_chiralityQ )
//                {
//                    Klut_T::ReadKey(pd_1,key);
//                    
//                    // DEBUGGING
//                    
//                    if( unidentified_lut[key] != uid )
//                    {
//                        eprint("!!!!");
//                        TOOLS_DUMP(uid);
//                        TOOLS_DUMP(unidentified_lut[key]);
//                    }
//                    
//                    pd_1.ChiralityTransform(1,0);
//                    key_10 = Klut_T::ToKey(pd_1);
//                    pd_1.ChiralityTransform(0,1);
//                    key_11 = Klut_T::ToKey(pd_1);
//                    pd_1.ChiralityTransform(1,0);
//                    key_01 = Klut_T::ToKey(pd_1);
//                }
//                
                // We only collect diagrams that can be prime knots with crossing_count crossings.
                if ( (pdc.DiagramCount() > Int(1)) || (pdc[0].CrossingCount() < crossing_count) )
                {
                    // All the key in this bucket belong to diagrams that we don't want.
                    // So, we instruct DeleteBucket to remove their entries from lut.
                
                    DeleteUnidentifiedBucket<true>(uid);
                    
                    // TODO: Delete also the buckets of the chiral siblings, if existent.
                    // TODO: Maybe put deleted keys into a "deleted" bucket so that they can be found later when one of their chiral siblings shows up later.
                    // TODO: Or maybe don't. This might claim too much space.
                    
//                    if constexpr ( leverage_chiralityQ )
//                    {
//                        DeleteUnidentifiedBucket<true>(unidentified_lut[key_10]);
//                        DeleteUnidentifiedBucket<true>(unidentified_lut[key_11]);
//                        DeleteUnidentifiedBucket<true>(unidentified_lut[key_01]);
//                    }
                    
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
                
                // TODO: We have to hash and to lookup twice here. Maybe it is better to use one std::vector for both bucket lists. (That would require many empty buckets, though.
                
                if( identified_lut.contains(key) )
                {
                    if constexpr ( debugQ )
                    {
                        logprint("Key is present in identified_lut.");
                        logvalprint("uid before merge", uid);
                        logvalprint("identified_lut[key] before merge", identified_lut[key]);
                    }

                    const Id_T id_00 = identified_lut[key];
                    // With `key` identified, we also have identified `key_01`, `key_11`, and `key_10`.,
                    // Let's find the correct knot classes and buckets.
                    
                    
                    // The ids of key_10, key_11, key_01 certainly unknown at this pointer; otherwise, all these would have been merged into indentified buckets already.
                    
//                    KnotSymbol_T K_00 = symbols[id_00];
                    MergeIntoIdentifiedBucket(uid,id_00);
                    
                
//                    KnotSymbol_T K_10 = ChiralityTransform(K_00,1,0);
//                    KnotSymbol_T K_11 = ChiralityTransform(K_00,1,1);
//                    KnotSymbol_T K_01 = ChiralityTransform(K_00,0,1);
                    
                    // TODO: Search the window `{id_00 - 3,...,id_00 + 3}` in `symbols` for `K_10`, `K_11`, `K_01` to find the correspondings `id_10`, `id_11`, `id_01`. Beware that not all indices in the window index into valid positions in

                    // TODO: Implement FindSymbol.
//                    const Id_T id_10 = FindSymbol(key_10, id_00);
//                    const Id_T id_11 = FindSymbol(key_11, id_00);
//                    const Id_T id_01 = FindSymbol(key_01, id_00);

                    
                    // WATCH OUT! The keys `key_10`, `key_11`, `key_01` might not have appeared already.
                    // In any case, we may put them into identified buckets.
                    // If they belong to an unidentified bucket, then we might even merge the bucket.

                    
//                    if( unindentified_lut.contains(key_10) )
//                    {
//                        const Size_T uid_10 = unindentified_lut[key_10];
//                        MergeIntoIdentifiedBucket(uid_10,id_10);
//                    }
//                    else
//                    {
//                        // Insert uid_10 into identified bucket id_10.
//                    }
                    
                                    
                    // No we also have a new invariant that we can exploit: with each identified key, also its chiral siblings are identified.
                    
                    if constexpr ( debugQ )
                    {
                        logvalprint("id_00 after merge", id_00);
                        logvalprint("identified_lut[key] after merge", identified_lut[key]);
                    }
                    return Flag_T::Identified;
                }
                else if( unidentified_lut.contains(key) )
                {
                    const Size_T uid_new = unidentified_lut[key];
                    
                    if( uid_new == uid )
                    {
                        continue;
                    }

                    if constexpr ( debugQ )
                    {
                        logprint("Key is present in unidentified_lut.");
                        logvalprint("uid before merge", uid);
                        logvalprint("unidentified_lut[key] before merge", uid_new);
                    }
                    
                    uid = MergeIntoUnidentifiedBucket(uid,uid_new);
                    flag = Flag_T::Changed;
                    
                    if constexpr ( debugQ )
                    {
                        logvalprint("uid after merge", uid);
                        logvalprint("unidentified_lut[key] after merge", identified_lut[key]);
                    }
                }
                else
                {
                    if constexpr ( debugQ )
                    {
                        logprint("Inserting new key.");
                    }
                    unidentified_buckets[uid].insert(key);
                    unidentified_lut[key] = uid;
                    stack.push_back(key);
                    flag = Flag_T::Changed;
                }
                
            } // for( Size_T rot = 0; rot < rotation_trials; ++rot )
            
        } // for( Size_T iter = 0; iter < embedding_trials; ++iter )
        
    } // while( !stack.empty() )
    
    return flag;
}
