public:

Path_T KnotNameFile() const
{
    return Klut_T::KnotNameFile(target_directory,static_cast<Size_T>(crossing_count));
}

Path_T TableFile() const
{
    return Klut_T::TableFile(target_directory,static_cast<Size_T>(crossing_count));
}

Path_T VerboseTableFile() const
{
    return target_directory / ("Klut_VerboseTable_" + StringWithLeadingZeroes(crossing_count,Size_T{2}) + ".txt");
}


bool ExportKnotNames() const
{
    Path_T file = KnotNameFile();
    
    Msgr::logprint("ExportKnotNames", "Exporting knot names to file ", file, "." );
    
    if( !SucceededQ() )
    {
        Msgr::eprint("ExportKnotNames", "Klutter did not succeed. Aborting to not overwrite data.");
        return false;
    }
    
    if( !knot_names.WriteToFile(file) )
    {
        Msgr::eprint("ExportKnotNames", "Export failed." );
        return false;
    }
    
    return true;
}

bool ExportThisKnotClassQ( const Id_T id ) const
{
    if constexpr ( Klut_T::chirality_compressQ )
    {
        std::string_view name = knot_names[id];
        
        // We collect only those keys that have the identity chiral transformation in their co-orbit.
        // The string is guaranteed to start with "K[x,y,x,\"", so the first character to check is at position 9
        return (name.find('e',Size_T{9}) != std::string_view::npos);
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
    
    // TODO: Could be parallelized.
    for( auto & subklutter : subklutters )
    {
        for( auto & [id,bucket] : subklutter.identified_buckets )
        {
            if( ExportThisKnotClassQ(id) )
            {
                for( const Key_T & key : bucket )
                {
                    ids [k] = id;
                    keys[k] = key;
                    ++k;
                }
            }
        }
    }
    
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
    
    Msgr::logprint("ExportVerboseTable", "Exporting table to file ", file, "." );
    
    const Size_T key_count = KeyCount();
    
    TOOLS_LOGDUMP(key_count);
    
    Tensor1<Key_T      ,Size_T> keys ( key_count );
    Tensor1<Invariant_T,Size_T> invs ( key_count );
    Tensor1<Id_T       ,Size_T> ids  ( key_count );
    

    Size_T k = 0;
    
    // TODO: Could be parallelized.
    for( auto [inv,sub] : I_S )
    {
        const auto & subklutter = subklutters[sub];
        
        for( auto & [id,bucket] : subklutter.identified_buckets )
        {
            if( ExportThisKnotClassQ(id) )
            {
                for( const Key_T & key : bucket )
                {
                    keys[k] = key;
                    invs[k] = inv;
                    ids [k] = id;
                    ++k;
                }
            }
        }
    }
    
    std::ofstream stream (file);
    
    if( !stream )
    {
        Msgr::eprint("ExportVerboseTable", "Could not open file \"", file, "\".");
        return false;
    }
    
    OutString s;
    
    std::array<UInt8,16> a;
    
    if( k > Size_T{0} )
    {
        const Size_T i = 0;
        keys[i].template WriteBytes<external_endian>(&a[0],crossing_count);
        
        s.template PutVector<Format::Vector::Space>(&a[0],crossing_count);
        s.PutChars(" ");
        s.Put(ToString(invs[i]));
        s.PutChars(" ");
        s.Put(ids[i]);
    }
    for( Size_T i = 1; i < k; ++i )
    {
        keys[i].template WriteBytes<external_endian>(&a[0],crossing_count);
        
        s.PutChars("\n");
        s.template PutVector<Format::Vector::Space>(&a[0],crossing_count);
        s.PutChars(" ");
        s.Put(ToString(invs[i]));
        s.PutChars(" ");
        s.Put(ids[i]);
    }
    
    stream << s;
    
    if( !stream )
    {
        Msgr::eprint("ExportVerboseTable", "Failed to write to file \"", file, "\".");
        return false;
    }
    
    return true;
}
