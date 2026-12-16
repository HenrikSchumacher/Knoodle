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
    
    symbols = KnotSymbolList_T();
    subklutters.clear();
    I_S.clear();
//    max_name_size = 0;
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
    Aggregator<KnotSymbol_T,Size_T> symbol_agg;

    PD_T pd;
    pd.Unlock();
    
    Id_T input_iter = 0;
    Id_T id = 0;
    
    Msgr::logprint("LoadKnotInfo", "Reading inputs...");
    TimeInterval input_timer;
    
    input_timer.Tic();
    
    while( !name_s.EmptyQ() && !name_s.FailedQ() && !pd_s.EmptyQ() && !pd_s.FailedQ() )
    {
        if( input_iter > Id_T{0} ) { name_s.SkipNewline() ; }
        name_s.Take(K);

        if( name_s.FailedQ() )
        {
            Msgr::eprint("LoadKnotInfo", "Reading name ", input_iter, " from file \"", name_file, "\" failed. Current position = ", name_s.Position(), "; current character code = ", static_cast<int>(name_s.CurrentChar()), msg
            );
            failedQ = true;
            return;
        }
        
        pd_s.TakeArray(pd_code.WriteAccess(), crossing_count, "", "\n", "\n", Int{4}, "", " ", "");
        
        if( pd_s.FailedQ() )
        {
            Msgr::eprint("LoadKnotInfo", "Reading pd code no. ", input_iter, " from file \"", pd_code_file, "\" failed. Current position = ", pd_s.Position(), "; current character code = ", static_cast<int>(pd_s.CurrentChar()), msg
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
            Msgr::eprint("LoadKnotInfo", "Diagram no. ", input_iter, " is invalid", msg);
            failedQ = true;
            return;
        }
        
        // We use the `Classifier` for parallelization.
        // Diagrams with the same value under `Classifier` land in the same `Subklutter`, and distinct `Subklutters` can be run in parallel.
        
        const Inv_T inv = classifier(pd);
    
//        const Key_T key = Klut_T::ToKey(pd);
        
        auto [key,g] = Klut_T::ToMaximalKey(pd);
        
        Klut_T::Check_ToMaximalKey(pd,key,g);
        
        KnotSymbol Kg = K * g;

        auto [iter,insertedQ] = I_S.insert({inv,subklutters.size()});
        
        int info;
        
        if( insertedQ )
        {
            // Create a new subklutter.
            subklutters.emplace_back(crossing_count);
            info = subklutters.back().InsertIdentifiedKey(key,id);
        }
        else
        {
            info = subklutters[iter->second].InsertIdentifiedKey(key,id);
        }
        
        if( insertedQ && (info != 0) )
        {
            Msgr::eprint("LoadKnotInfo", "Something is inconsistent here.");
        }
        
        if( info == 0 )
        {
            // We met `key` for the first time.
            ++id;
        
            symbol_agg.Push(Kg);
            
            if constexpr ( export_KnotInfo_verboseQ )
            {
                auto [shadow, bit_vec] = Klut_T::SplitKey(key);
                
                Klut_T::PutKey(verbose_s, key, key_size);
                verbose_s.PutChar('\t');
                Klut_T::PutKey(verbose_s, shadow, key_size);
                verbose_s.PutChar('\t');
                verbose_s.Put(bit_vec);
                verbose_s.PutChar('\t');
                verbose_s.Put(inv);
                verbose_s.PutChar('\t');
                verbose_s.Put(id);
                verbose_s.PutChar('\t');
                verbose_s.Put(bool(ToUnderlying(K.coset) & ToUnderlying(Chiral::Group::e)));
                verbose_s.PutChar('\n');
            }
            
//            Msgr::logprint("Inserted  key ", ToString(key), " with symbol ", Kg, ". (Original symbol = ", K, ", g = ", g, ").");
        }
//        else
//        {
//            Msgr::logprint("Discarded key ", ToString(key), " with symbol ", Kg, ". (Original symbol = ", K, ", g = ", g, ").");
//        }
        
        ++input_iter;
        
        if( pd_s.EmptyQ() ) { break; }
        
        pd_s.SkipChar('\n');
    }
    
    if( id != IdentifiedKeyCount() )
    {
        Msgr::eprint("LoadKnotInfo", "Something went wrong.");
    }
    
    if constexpr ( export_KnotInfo_verboseQ )
    {
        verbose_stream << verbose_s;
        
        if( !verbose_stream )
        {
            Msgr::eprint("LoadKnotInfo", "Failed to write to file ", verbose_file, ".");
        }
    }

    symbols = symbol_agg.Disband();
    
    // We can set the pointer subklutter.symbols only now because `symbols` was not initialized so far.
    for( auto & subklutter : subklutters )
    {
        subklutter.symbols = symbols.data();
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
    s.Put(symbols.Size());
//    s.PutChar('\n');
    
    // We write all cosets of a knot in the same row.
    
    KnotSymbol_T K ;
    
    Id_T prev_id = 0;
    
    for( Id_T i = 0; i < symbols.Size(); ++i )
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
