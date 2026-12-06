public:

struct CreateTablesArgs_T
{
    Size_T c_min = 3;
    Size_T c_max = 3;
    Size_T thread_count = 1;
    Size_T embedding_trials = 20;
    Size_T rotation_trials  = 20;
    Size_T max_iter         = 100;
};

static int CreateTables(
    cref<std::filesystem::path> klutter_path,
    cref<std::filesystem::path> klut_path,
    cref<CreateTablesArgs_T> args = CreateTablesArgs_T{}
)
{
    print("\n\nRunning ", ClassName(), " for crossing_count from ", args.c_min, " to ", args.c_max, ".");
    logprint("\n\nRunning ", ClassName(), " for crossing_count from ", args.c_min, " to ", args.c_max, ".");
    
#ifdef TOOLS_USE_BOOST_UNORDERED
    logprint("With flag TOOLS_USE_BOOST_UNORDERED.");
#else
    logprint("Without flag TOOLS_USE_BOOST_UNORDERED.");
#endif
    
    TOOLS_LOGDUMP(args.thread_count);
    TOOLS_LOGDUMP(args.max_iter);
    TOOLS_LOGDUMP(args.embedding_trials);
    TOOLS_LOGDUMP(args.rotation_trials);
    
    TimeInterval creation_timer;
    
    creation_timer.Tic();
    
    for( Size_T c = args.c_min; c <= args.c_max; ++c )
    {
        logprint("\n\nRunning ", ClassName(), " for crossing_count = ", c, ".");
        valprint("\ncrossing_count", c);
        
        Class_T klutter ( klutter_path, klut_path, c, args.thread_count );
        
        klutter.LoadKnotInfo();
        klutter.LoadPlantriPDCodes();
        
        TOOLS_LOGDUMP(klutter.SubklutterCount());
        TOOLS_LOGDUMP(klutter.KnotTypeCount());
        TOOLS_LOGDUMP(klutter.IdentifiedKeyCount());
        
        Size_T iter = 0;
        Size_T unidentified_key_count = klutter.UnidentifiedKeyCount();
        TOOLS_LOGDUMP(unidentified_key_count);
        
        Msgr::logprint("CreateTables", "Refinement...");
        print("  Refinement...");
        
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
            klutter.GenerateUnidentified(args.embedding_trials,args.rotation_trials);
            unidentified_key_count = klutter.UnidentifiedKeyCount();
            TOOLS_LOGDUMP(unidentified_key_count);
        }
        
        refinement_timer.Toc();
        print(
              "    iter = ", iter,
            "; time elapsed = ",
            std::format("{:.2f}", refinement_timer.Duration()),
            " s."
        );
        
        Msgr::logprint("CreateTables", "Refinement done. Time elapsed: ", std::format("{:.2f}", refinement_timer.Duration()), " s .");
        
        TOOLS_LOGDUMP(klutter.KeyCount());
        TOOLS_LOGDUMP(klutter.KnotTypeCount());
        TOOLS_LOGDUMP(klutter.SubklutterCount());
        TOOLS_LOGDUMP(klutter.IdentifiedKeyCount());
        TOOLS_LOGDUMP(klutter.UnidentifiedKeyCount());
        TOOLS_LOGDUMP(klutter.SubklutterKeyCounts());
        TOOLS_LOGDUMP(klutter.InvariantsToSubklutters_Keys());
        TOOLS_LOGDUMP(klutter.InvariantsToSubklutters_Values());

        
        // DEBUGGING
        // Export table in human-readable form and no matter whether succeeded or not.
        klutter.ExportVerboseTable();
        
        if( klutter.SucceededQ() )
        {
            logprint("Klutter succeeded after ", iter, " iterations.");
            
            klutter.ExportKnotNames();
            klutter.ExportTable();
        }
        else
        {
            Msgr::eprint("CreateTables", "Klutter failed after ", iter, " iterations.");
        }
        
    } // for( Size_T c = args.c_min; c <= args.c_max; ++c )
    
    creation_timer.Toc();
    
    print("Done with creating tables. Time elapsed = ", creation_timer.Duration(), ".");
    logprint("Done with creating tables. Time elapsed = ", creation_timer.Duration(), ".");
    
    print("\nAttempting to initialize ", Klut_T::ClassName(), ".");
    logprint("\nAttempting to initialize ", Klut_T::ClassName(), ".");
    
    TimeInterval loading_timer;
    loading_timer.Tic();
    
    Klut_T klut ( klut_path, args.c_max );
    
    for( Size_T c = 3; c <= klut.CrossingCount(); ++c)
    {
        TOOLS_LOGDUMP(c);
        TOOLS_LOGDUMP(klut.TableFile(c));
        TOOLS_LOGDUMP(klut.KnotNameFile(c));
        TOOLS_LOGDUMP(klut[c].FailedQ());
        TOOLS_LOGDUMP(klut[c].LoadedQ());
        TOOLS_LOGDUMP(klut[c].CrossingCount());
        TOOLS_LOGDUMP(klut[c].KeyCount());
        TOOLS_LOGDUMP(klut[c].AllocatedByteCount());
    }
    loading_timer.Toc();
    
    print("Done with loading tables. Time elapsed = ", loading_timer.Duration(), ".");
    logprint("Done with loading tables. Time elapsed = ", loading_timer.Duration(), ".");
    
    return 0;
}
