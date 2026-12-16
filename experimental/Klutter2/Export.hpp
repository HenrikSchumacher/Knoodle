public:

Path_T TableFile() const
{
    return Klut_T::TableFile(target_directory,static_cast<Size_T>(crossing_count));
}

Path_T VerboseTableFile() const
{
    return target_directory / ("Klut_VerboseTable_" + StringWithLeadingZeroes(crossing_count,Size_T{2}) + ".txt");
}

bool ExportThisKnotClassQ( const Id_T id ) const
{
    if constexpr ( Klut_T::chirality_compressQ )
    {
        return bool(ToUnderlying(symbols[id].coset) & ToUnderlying(Chiral::Group::e));
    }
    else
    {
        return true;
    }
}

bool ExportTable() const
{
    Path_T file = TableFile();
    
    Msgr::logprint("ExportTable", "Exporting table to file ", file, "." );
    
    if( !SucceededQ() )
    {
        Msgr::eprint("ExportTable", "Klutter did not succeed. Aborting to not overwrite data." );
        return false;
    }
    
    const Size_T key_count = KeyCount();
    
    
    TOOLS_LOGDUMP(key_count);
    TOOLS_LOGDUMP(Klut_T::chirality_compressQ);
    
    Tensor1<Key_T,Size_T> keys ( key_count );
    Tensor1<Id_T ,Size_T> ids  ( key_count );
    
    Size_T k = 0;
    
    
    // TODO: Could be exported also from identified_lut, no?
    for( auto & subklutter : subklutters )
    {
        for( auto & [key,id] : subklutter.identified_lut )
        {
            if( ExportThisKnotClassQ(id) )
            {
                ids [k] = id;
                keys[k] = key;
                ++k;
            }
        }
    }
    
//    for( auto & subklutter : subklutters )
//    {
//        for( auto & [id,bucket] : subklutter.identified_buckets )
//        {
//            if( ExportThisKnotClassQ(id) )
//            {
//                for( const Key_T & key : bucket )
//                {
//                    ids [k] = id;
//                    keys[k] = key;
//                    ++k;
//                }
//            }
//        }
//    }
    
    logprint("Number of keys actually exported: ", k, "; total number of keys: ", key_count, "." );
    
    typename Klut_T::Lut_T lut;
    int load_info = lut.LoadUnsorted(keys.data(), ids.data(), k, Klut_T::block_size);
    TOOLS_LOGDUMP(load_info);
    
    if( load_info )
    {
        Msgr::eprint("ExportTable", "Failed to load keys and ids into ", Klut_T::Lut_T::ClassName(), ".");
        return false;
    }
    
    logprint(lut.AllocatedByteCountString());
    
    if( !lut.WriteToFile(file) )
    {
        Msgr::eprint("ExportTable", "Export failed." );
        return false;
    }
    
    return true;
}


bool ExportVerboseTable() const
{
    Path_T file = VerboseTableFile();
    
    Msgr::logprint("ExportVerboseTable", "Exporting table to file \"", file, "\"." );

//    const Size_T key_count = KeyCount();
    const Size_T key_size = static_cast<Size_T>(crossing_count);
    
    std::ofstream stream (file);
    
    if( !stream )
    {
        Msgr::eprint("ExportVerboseTable", "Could not open file \"", file, "\". Aborting.");
        return false;
    }
    
    OutString s;
    
    // TODO: Could be parallelized.
    for( auto [inv,sub] : I_S )
    {
        const auto & subklutter = subklutters[sub];
        
        for( auto & [key,id] : subklutter.identified_lut )
        {
            auto [shadow,bit_vec] = Klut_T::SplitKey(key);
            
            Klut_T::PutKey(s, key, key_size);
            s.PutChar('\t');
            Klut_T::PutKey(s, shadow, key_size);
            s.PutChar('\t');
            s.Put(bit_vec);
            s.PutChar('\t');
            s.Put(inv);
            s.PutChar('\t');
            s.Put(id);
            s.PutChar('\t');
            s.Put(ExportThisKnotClassQ(id));
            s.PutChar('\n');
        }
    }
    
//    for( auto [inv,sub] : I_S )
//    {
//        const auto & subklutter = subklutters[sub];
//        
//        for( auto & [id,bucket] : subklutter.identified_buckets )
//        {
//            for( const Key_T & key : bucket )
//            {
//                auto [shadow,bit_vec] = Klut_T::SplitKey(key);
//                
//                Klut_T::PutKey(s, key, key_size);
//                s.PutChar('\t');
//                Klut_T::PutKey(s, shadow, key_size);
//                s.PutChar('\t');
//                s.Put(bit_vec);
//                s.PutChar('\t');
//                s.Put(inv);
//                s.PutChar('\t');
//                s.Put(id);
//                s.PutChar('\t');
//                s.Put(ExportThisKnotClassQ(id));
//                s.PutChar('\n');
//            }
//        }
//    }
    
    stream << s;
    
    if( !stream )
    {
        Msgr::eprint("ExportVerboseTable", "Failed to write to file \"", file, "\".");
        return false;
    }
    
    return true;
}
