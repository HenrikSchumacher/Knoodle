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
    
    symbols.clear();
    symbol_lut.clear();
    subklutters.clear();
    I_S.clear();
    Classifier_T classifier;
    
    Path_T name_file = KnotInfoNameFile();
    Msgr::logprint("LoadKnotInfo", "Loading KnotInfo's knot names from file \"", name_file, "\"." );
    
    Path_T pd_code_file = KnotInfoPDCodeFile();
    Msgr::logprint("LoadKnotInfo", "Loading KnotInfo's pd codes from file \"", pd_code_file, "\"." );
    
    Path_T verbose_file = KnotInfo_VerboseTable_File();
    
    if constexpr ( export_KnotInfo_verboseQ )
    {
        Msgr::logprint("LoadKnotInfo", "Writing KnotInfo's verbose table to file \"", verbose_file, "\"." );
    }
    
    Tools::InString pd_s (pd_code_file);
    
    if( pd_s.FailedQ() )
    {
        Msgr::eprint("LoadKnotInfo", "Could not open \"", pd_code_file, "\"", msg);
        failedQ = true;
        return;
    }
    
    if( pd_s.EmptyQ() )
    {
        Msgr::eprint("LoadKnotInfo", "File \"", pd_code_file, "\" is empty", msg);
        failedQ = true;
        return;
    }
    
    Tools::InString name_s (name_file);
    
    if( name_s.FailedQ() )
    {
        Msgr::eprint("LoadKnotInfo", "Could not open \"", name_file, "\"", msg);
        failedQ = true;
        return;
    }
    
    if( name_s.EmptyQ() )
    {
        Msgr::eprint("LoadKnotInfo", "File \"", name_file, "\" is empty", msg);
        failedQ = true;
        return;
    }
    
    
    std::ofstream verbose_stream;

    if constexpr ( export_KnotInfo_verboseQ )
    {
        verbose_stream.open(verbose_file, std::ofstream::out );
        
        if( !verbose_stream )
        {
            Msgr::eprint("LoadKnotInfo", "Could not open file ", verbose_file, msg);
            return;
        }
    }
    
    Tools::OutString verbose_s;
    
    const Size_T key_size = static_cast<Size_T>(crossing_count);
    
    Tensor2<Int,Int> pd_code ( crossing_count, Int{4} );
    KnotSymbol_T K;

    PD_T pd;
    pd.Unlock();
    
    Msgr::logprint("LoadKnotInfo", "Reading inputs...");
    TimeInterval input_timer;
    
    input_timer.Tic();
    
    // We first have to loop through the name file to make all symbols available.
    while( !name_s.EmptyQ() && !name_s.FailedQ() )
    {
        name_s.Take(K);
        
        if( name_s.FailedQ() )
        {
            Msgr::eprint("LoadKnotInfo", "Reading name ", symbols.size(), " from file \"", name_file, "\" failed. Current position = ", name_s.Position(), "; current character code = ", static_cast<int>(name_s.CurrentChar()), msg
            );
            failedQ = true;
            return;
        }
        
        auto [symbol_iter,symbol_insertedQ] = symbol_lut.insert({K,symbol_lut.size()});
        
        if( !symbol_insertedQ )
        {
            Msgr::eprint("LoadKnotInfo", "Name ", ToString(K), " at line ", symbols.size(), " in file \"", name_file, "\" is a duplicate", msg
            );
            failedQ = true;
            return;
        }
        
        symbols.push_back(K);
        
        name_s.SkipNewline();
    }
    
    Id_T input_counter = 0;
    
    // Now we load the PD codes.
    while( !pd_s.EmptyQ() && !pd_s.FailedQ() )
    {
        pd_s.TakeArray(pd_code.WriteAccess(), crossing_count, "", "\n", "\n", Int{4}, "", " ", "");
        
        if( pd_s.FailedQ() )
        {
            Msgr::eprint("LoadKnotInfo", "Reading pd code no. ", input_counter, " from file \"", pd_code_file, "\" failed. Current position = ", pd_s.Position(), "; current character code = ", static_cast<int>(pd_s.CurrentChar()), msg
            );
            failedQ = true;
            return;
        }
        
        // TODO: Many allocations have to be done here.
        // It would be nicer to _read_ into an existing PD_T.
        pd = PD_T::template FromPDCode<{.signQ = false,.colorQ = false}>(
            pd_code.data(), crossing_count
        );
        
        if( pd.InvalidQ() )
        {
            Msgr::eprint("LoadKnotInfo", "Diagram no. ", input_counter, " is invalid", msg);
            failedQ = true;
            return;
        }
        
        // We use the `Classifier` for parallelization.
        // Diagrams with the same value under `Classifier` land in the same `Subklutter`, and distinct `Subklutters` can be run in parallel.
        
        const Inv_T inv = classifier(pd);

        auto [key,g] = Klut_T::ToMaximalKey(pd);
        
        K = symbols[input_counter] * g;
        
        auto knot_id_iter = symbol_lut.find(K);
        
        if( knot_id_iter == symbol_lut.end() )
        {
            Msgr::error("LoadKnotInfo", "Knot symbol Kg = ", ToString(K), " not found", msg);
            failedQ = true;
            return;
        }
        
        const Id_T knot_id = knot_id_iter->second;

        auto [inv_iter,inv_insertedQ] = I_S.insert({inv,subklutters.size()});
        
        int info;
    
        if( inv_insertedQ )
        {
            // Create a new subklutter.
            subklutters.emplace_back(crossing_count,inv);
            info = subklutters.back().InsertIdentifiedKey(key,knot_id);
        }
        else
        {
            info = subklutters[inv_iter->second].InsertIdentifiedKey(key,knot_id);
        }
        
        if( inv_insertedQ && (info != 0) )
        {
            Msgr::eprint("LoadKnotInfo", "Something is inconsistent here.");
        }
        
        if( info == 0 )
        {
            // We met `key` for the first time.
            
            if constexpr ( export_KnotInfo_verboseQ )
            {
                auto [shadow, bit_vec] = Klut_T::SplitKey(key);
                
                Klut_T::PutKey(verbose_s, key   , key_size);
                verbose_s.PutChar('\t');
                Klut_T::PutKey(verbose_s, shadow, key_size);
                verbose_s.PutChar('\t');
                verbose_s.Put(bit_vec);
                verbose_s.PutChar('\t');
                verbose_s.Put(inv);
                verbose_s.PutChar('\t');
                verbose_s.Put(knot_id);
                verbose_s.PutChar('\n');
            }
            
        }
        
        ++input_counter;
        
        if( pd_s.EmptyQ() ) { break; }
        
        pd_s.SkipNewline();
    }
    
    if constexpr ( export_KnotInfo_verboseQ )
    {
        verbose_stream << verbose_s;
        
        if( !verbose_stream )
        {
            Msgr::eprint("LoadKnotInfo", "Failed to write to file ", verbose_file, ".");
        }
    }

    symbols.shrink_to_fit();
    
    // We can set the pointer `subklutter.symbols` and `subklutter.symbol_lut` only now because `symbols` and `symbol_lut` have been initialized so far.
    for( auto & subklutter : subklutters )
    {
        subklutter.symbols    = &symbols[0];
        subklutter.symbol_lut = &symbol_lut;
    }
    
    ExportKnotSymbols();
    
    input_timer.Toc();
    
    Msgr::logprint("LoadKnotInfo", "Reading inputs done. Time elapsed = ", input_timer.Duration(), ".");
    
    knot_info_loadedQ = true;
}


Path_T KnotInfo_VerboseTable_File() const
{
    return target_directory / ("KnotInfo_VerboseTable_" + StringWithLeadingZeroes(crossing_count,Size_T{2}) + ".txt");
}

Path_T KnotSymbolFile() const
{
    return Klut_T::KnotSymbolFile(target_directory,static_cast<Size_T>(crossing_count));
}

bool ExportKnotSymbols() const
{
    Path_T file = KnotSymbolFile();
    
    Msgr::logprint("ExportKnotSymbols", "Exporting knot symbols to file ", file, "." );

    constexpr auto msg = ct_string(". Aborting.");
    
    std::ofstream stream;

    stream.open(file, std::ofstream::out );

    if( !stream )
    {
        Msgr::eprint("ExportKnotSymbols", "Could not open file ", file, msg);
        return false;
    }

    OutString s;

    s.PutChars("crossing_count ");
    s.Put(crossing_count);
    s.PutChar('\n');
    
    s.PutChars("knot_count ");
    s.Put(symbols.size());
//    s.PutChar('\n');
    
    // We write all cosets of a knot in the same row.
    
    KnotSymbol_T K ;
    
    Id_T prev_id = 0;
    
    for( Id_T i = 0; i < symbols.size(); ++i )
    {
        K = symbols[i];
        
        if( K.id == prev_id )
        {
            s.PutChar(' ');
            s.Put(ToUnderlying(K.coset));
        }
        else
        {
            s.PutChar('\n');
            s.Put(K.id);
            s.PutChar(' ');
            s.Put(K.altQ);
            s.PutChar(' ');
            s.Put(ToUnderlying(K.coset));
        }
        
        prev_id = K.id;
    }
    
    s.PutChar('\n');

    stream << s;
    
    if( !stream )
    {
        Msgr::eprint("ExportKnotSymbols", "Failed to write to file ", file, msg);
        return false;
    }

    return true;
}
