public:

int Refine( cref<KlutterSettings_T> args )
{
    Msgr::logprint("Refine", "Refinement...");
    print("  Refinement...");
    
    Size_T iter = 0;
    Size_T unidentified_key_count = UnidentifiedKeyCount();
    logvalprint("UnidentifiedKeyCount()",unidentified_key_count);
    logvalprint("IdentifiedKeyCount()",IdentifiedKeyCount());
    
    logvalprint("UnidentifiedBucketCount()",UnidentifiedBucketCount());
    logvalprint("IdentifiedBucketCount()",IdentifiedBucketCount());

    
    TimeInterval refinement_timer;
    
    refinement_timer.Tic();
    
    Size_T emb = args.embedding_trials;
    Size_T rot = args.rotation_trials;
    
    while( iter < args.max_iter )
    {
        if( unidentified_key_count == Size_T{0} )
        {
            break;
        }
        
        refinement_timer.Toc();
        print(
            "    iter = ", iter, ";  emb = ", emb, "; rot = ", rot,
            "; time elapsed = ",
            std::format("{:.2f}", refinement_timer.Duration()),
            " s."
        );
        
        ++iter;
        TOOLS_LOGDUMP(iter);
        GenerateUnidentified(emb,rot);
        unidentified_key_count = UnidentifiedKeyCount();
        logvalprint("UnidentifiedKeyCount()",unidentified_key_count);
        logvalprint("IdentifiedKeyCount()",IdentifiedKeyCount());
        logvalprint("UnidentifiedBucketCount()",UnidentifiedBucketCount());
        logvalprint("IdentifiedBucketCount()",IdentifiedBucketCount());
        emb *= 2;
        rot *= 2;
    }
    
    refinement_timer.Toc();
    print(
        "    iter = ", iter,
        "; time elapsed = ",
        std::format("{:.2f}", refinement_timer.Duration()),
        " s."
    );
    
    Msgr::logprint("Refine", "Refinement done. Time elapsed: ", std::format("{:.2f}", refinement_timer.Duration()), " s.");
    
    TOOLS_LOGDUMP(KeyCount());
    TOOLS_LOGDUMP(KnotTypeCount());
    TOOLS_LOGDUMP(SubklutterCount());
    TOOLS_LOGDUMP(IdentifiedKeyCount());
    TOOLS_LOGDUMP(UnidentifiedKeyCount());
    TOOLS_LOGDUMP(SubklutterKeyCounts());
    TOOLS_LOGDUMP(InvariantsToSubklutters_Keys());
    TOOLS_LOGDUMP(InvariantsToSubklutters_Values());
    
    
    if constexpr ( export_VerboseTableQ )
    {
       // Export table in human-readable form and no matter whether succeeded or not.
       ExportVerboseTable();
    }
    
    if( SucceededQ() )
    {
        Msgr::logprint("Refine","Succeeded after ", iter, " iterations.");
        ExportTable();
    }
    else
    {
        Msgr::eprint("Refine", "Failed after ", iter, " iterations.");
    }
    
    return 0;
}
