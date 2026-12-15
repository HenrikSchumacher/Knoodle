public:

static int CreateTables(
    cref<std::filesystem::path> klutter_path,
    cref<std::filesystem::path> klut_path,
    cref<KlutterSettings_T> args = KlutterSettings_T{}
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
        
        if constexpr ( !import_KnotInfoQ )
        {
            Msgr::wprint("CreateTables", "Aborting before running `LoadKnotInfo` because `import_PlantriQ` was set to `0`.");
            continue;
        }
        
        klutter.LoadKnotInfo();
        
        if constexpr ( !import_PlantriQ )
        {
            Msgr::wprint("CreateTables", "Aborting before running `LoadPlantriPDCodes` because `import_PlantriQ` was set to `0`.");
            continue;
        }
        
        klutter.LoadPlantriPDCodes();
        
        if constexpr ( !sieveQ )
        {
            continue;
        }
        
        TOOLS_LOGDUMP(klutter.SubklutterCount());
        TOOLS_LOGDUMP(klutter.KnotTypeCount());
        TOOLS_LOGDUMP(klutter.IdentifiedKeyCount());
        
        if constexpr ( !refineQ )
        {
            Msgr::wprint("CreateTables", "Aborting before refinement because `refineQ` was set to `0`.");
            continue;
        }
        
        klutter.Refine( args );
        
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
        TOOLS_LOGDUMP(klut.KnotSymbolFile(c));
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
