public:

static int CreateTables(
    cref<std::filesystem::path> klutter_path,
    cref<std::filesystem::path> klut_path,
    const Size_T c_min,
    const Size_T c_max,
    const Size_T thread_count,
    const Size_T max_iter         = 100,
    const Size_T embedding_trials =  20,
    const Size_T rotation_trials  =  20
)
{
    print("\n\nRunning ", ClassName(), " for crossing_count from ", c_min, " to ", c_max, ".");
    logprint("\n\nRunning ", ClassName(), " for crossing_count from ", c_min, " to ", c_max, ".");
    
    TOOLS_LOGDUMP(thread_count);
    TOOLS_LOGDUMP(max_iter);
    TOOLS_LOGDUMP(embedding_trials);
    TOOLS_LOGDUMP(rotation_trials);
    
    TimeInterval creation_timer;
    
    creation_timer.Tic();
    
    for( Size_T c = c_min; c <= c_max; ++c )
    {
        logprint("\n\nRunning ", ClassName(), " for crossing_count = ", c, ".");
        valprint("crossing_count", c);
        
        Class_T klutter ( klutter_path, klut_path, c, thread_count );
        
        klutter.LoadKnotInfo();
        klutter.LoadPlantriPDCodes();
        
        TOOLS_LOGDUMP(klutter.SubklutterCount());
        TOOLS_LOGDUMP(klutter.InvariantsToSubklutters().Size());
        TOOLS_LOGDUMP(klutter.KnotTypeCount());
        TOOLS_LOGDUMP(klutter.IdentifiedKeyCount());
        
        Size_T iter = 0;
        Size_T unidentified_key_count = klutter.UnidentifiedKeyCount();
        TOOLS_LOGDUMP(unidentified_key_count);
        
        while( iter < max_iter )
        {
            if( unidentified_key_count == Size_T{0} )
            {
                break;
            }
            
            ++iter;
            TOOLS_LOGDUMP(iter);
            klutter.GenerateUnidentified(embedding_trials,rotation_trials);
            unidentified_key_count = klutter.UnidentifiedKeyCount();
            TOOLS_LOGDUMP(unidentified_key_count);
        }
        
        if( klutter.SucceededQ() )
        {
            logprint("Klutter succeeded after ", iter, " iterations.");
            TOOLS_LOGDUMP(klutter.KeyCount());
            TOOLS_LOGDUMP(klutter.SubklutterCount());
            TOOLS_LOGDUMP(klutter.IdentifiedKeyCount());
            TOOLS_LOGDUMP(klutter.UnidentifiedKeyCount());
            TOOLS_LOGDUMP(klutter.SubklutterKeyCounts());
            TOOLS_LOGDUMP(klutter.InvariantsToSubklutters());
            
            if( klutter.ExportTable() )
            {
                logprint("Succeeded in exporting table to file \"", klutter.TableFile(), "\".");
            }
            else
            {
                logprint("Failed to export table to file \"", klutter.TableFile(), "\".");
            }
            
            if( klutter.ExportValues() )
            {
                logprint("Succeeded in exporting knot names to file \"", klutter.ValueFile(), "\".");
            }
            else
            {
                Msgr::eprint("CreateTables", "Failed to export knot names to file \"", klutter.ValueFile(), "\".");
            }
            
        }
        else
        {
            Msgr::eprint("CreateTables", "Klutter failed after ", iter, " iterations.");
        }
        
    } // for( Size_T c = c_min; c <= c_max; ++c )
    
    creation_timer.Toc();
    
    print("Done with creating tables. Time elapsed = ", creation_timer.Duration(), ".");
    logprint("Done with creating tables. Time elapsed = ", creation_timer.Duration(), ".");
    
    print("\nAttempting to initialize ", Klut_T::ClassName(), ".");
    logprint("\nAttempting to initialize ", Klut_T::ClassName(), ".");
    
    TimeInterval loading_timer;
    loading_timer.Tic();
    
    Klut_T klut ( klut_path, c_max );
    
    for( Size_T c = 3; c <= klut.CrossingCount(); ++c)
    {
        TOOLS_LOGDUMP(c);
        TOOLS_LOGDUMP(klut.TableFile(c));
        TOOLS_LOGDUMP(klut.ValueFile(c));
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
