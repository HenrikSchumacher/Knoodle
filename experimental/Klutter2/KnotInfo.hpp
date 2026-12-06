public:

Path_T KnotInfoNameFile() const
{
    return working_directory / ("KnotNames_" + StringWithLeadingZeroes(crossing_count,Size_T(2)) + ".txt");
}

Path_T KnotInfoPDCodeFile() const
{
    return working_directory / ("KnotPDCodes_" + StringWithLeadingZeroes(crossing_count,Size_T(2)) + ".txt");
}

void LoadKnotInfo()
{
    constexpr auto msg = ct_string(". Aborting.");
    
    if( knot_info_loadedQ )
    {
        Msgr::wprint("LoadKnotInfo", "KnotInfo data has already been loaded", msg);
        return;
    }
    
    knot_names = NameList_T();
    subklutters.clear();
    I_S.clear();
    max_name_size = 0;
    Classifier_T classifier;
    
    Path_T name_file = KnotInfoNameFile();
    Msgr::logprint("LoadKnotInfo", "Loading KnotInfo's knot names from file \"", name_file, "\"." );
    
    std::ifstream name_stream ( name_file, std::ios::binary );
    if( !name_stream )
    {
        Msgr::eprint("LoadKnotInfo", "Could not open \"", name_file, "\"", msg );
        return;
    }
    
    Path_T pd_code_file = KnotInfoPDCodeFile();
    Msgr::logprint("LoadKnotInfo", "Loading KnotInfo's pd codes from file \"", pd_code_file, "\"." );
    
    Tools::InString s (pd_code_file);
    
    if( s.FailedQ() )
    {
        Msgr::eprint("LoadKnotInfo", "Could not open \"", pd_code_file, "\"", msg);
        failedQ = true;
        return;
    }
    
    if( s.EmptyQ() )
    {
        Msgr::eprint("LoadKnotInfo", "File \"", pd_code_file, "\" is empty", msg);
        failedQ = true;
        return;
    }
    
    Tensor2<Int,Int> pd_code ( crossing_count, Int{4} );
    std::string name;
    Id_T   id = 0;
    
    Msgr::logprint("LoadKnotInfo", "Reading inputs...");
    TimeInterval input_timer;
    
    input_timer.Tic();
    
    while( name_stream && !s.EmptyQ() && !s.FailedQ() )
    {
        name_stream >> name;
        max_name_size = std::max(max_name_size,name.size());
        knot_names.Push(name);
        s.TakeArray(pd_code.WriteAccess(), crossing_count, "", "\n", "\n", Int{4}, "", " ", "");
        
        if( s.FailedQ() )
        {
            Msgr::eprint("LoadKnotInfo", "Reading pd code no. ", id, " from file \"", pd_code_file, "\" failed. Current position = ", s.Position(), "; current character code = ", static_cast<int>(s.CurrentChar()), msg
            );
            failedQ = true;
            return;
        }
        
        PD_T pd = PD_T::template FromPDCode<{.signQ = false,.colorQ = false}>(
            pd_code.data(), crossing_count
        );
        
        if( pd.InvalidQ() )
        {
            Msgr::eprint("LoadKnotInfo", "Diagram no. ", id, " is invalid", msg);
            failedQ = true;
            return;
        }
        
        // We use the `Classifier` for parallelization.
        // Diagrams with the same value under `Classifier` land in the same `Subklutter`, and distinct `Subklutters` can be run in parallel.
        
        const Invariant_T invariant = classifier(pd);
        
        // TODO: Is it worthwhile to insert also the chirality transforms of pd here?
        // TODO: On the one hand, this makes the identified buckets a bit bigger, which migh cause higher hit rates in `LoadPlantriPDCodes` later.
        // TODO: On the other hand, we might create needlessly many duplicated keys that have to be merged.
        
        // TODO: The problem with that: we cannot tell at this point what `id` those classes would have!
        
        if( !I_S.contains(invariant) )
        {
            I_S[invariant] = subklutters.size();
            subklutters.emplace_back(crossing_count);
            subklutters.back().InsertIdentifiedKey(ToKey(pd),id);
        }
        else
        {
            subklutters[I_S[invariant]].InsertIdentifiedKey(ToKey(pd),id);
        }
        
        ++id;
        
        if( s.EmptyQ() ) { break; }
        
        s.SkipChar('\n');
    }
    
    input_timer.Toc();
    
    Msgr::logprint("LoadKnotInfo", "Reading inputs done. Time elapsed = ", input_timer.Duration() ,".");
    
    knot_info_loadedQ = true;
}
