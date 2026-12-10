public:

int Refine( cref<KlutterSettings_T> args )
{
    Msgr::logprint("Refine", "Refinement...");
    print("  Refinement...");
    
    Size_T iter = 0;
    Size_T unidentified_key_count = UnidentifiedKeyCount();
    TOOLS_LOGDUMP(unidentified_key_count);
    
    TimeInterval refinement_timer;
    
    refinement_timer.Tic();
    
    while( iter < args.max_iter )
    {
        if( unidentified_key_count == Size_T{0} )
        {
            break;
        }
        
        refinement_timer.Toc();
        print(
            "    iter = ", iter,
            "; time elapsed = ",
            std::format("{:.2f}", refinement_timer.Duration()),
            " s."
        );
        
        ++iter;
        TOOLS_LOGDUMP(iter);
        GenerateUnidentified(args.embedding_trials,args.rotation_trials);
        unidentified_key_count = UnidentifiedKeyCount();
        TOOLS_LOGDUMP(unidentified_key_count);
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
