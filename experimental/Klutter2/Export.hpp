public:

Path_T ValueFile() const
{
    return target_directory / ("Klut_Values_" + StringWithLeadingZeroes(crossing_count,Size_T(2)) + ".bin");
}

Path_T TableFile() const
{
    return target_directory / ("Klut_Table_" + StringWithLeadingZeroes(crossing_count,Size_T(2)) + ".bin");
}



bool ExportValues() const
{
    if( !SucceededQ() )
    {
        Msgr::eprint("ExportValues", "Klutter did not succeed. Aborting to not overwrite data.");
        return false;
    }
    
    return knot_names.WriteToFile(ValueFile());
}

bool ExportTable() const
{
    if( !SucceededQ() )
    {
        Msgr::eprint("ExportTable", "Klutter did not succeed. Aborting to not overwrite data." );
        return false;
    }
    
    const Size_T key_count = KeyCount();
    
    Tensor1<Key_T,Size_T> keys ( key_count );
    Tensor1<Id_T ,Size_T> ids  ( key_count );
    
    Size_T k = 0;
    
    // TODO: Could be parallelized.
    for( auto & subklutter : subklutters )
    {
        for( auto & [id,bucket] : subklutter.identified_buckets )
        {
            for( const Key_T & key : bucket )
            {
                ids [k] = id;
                keys[k] = key;
                ++k;
            }
        }
    }
    
    const Size_T block_size = ToSize_T(Klut_T::block_size);
    
    Klut_T::Lut_T lut;
    int load_info = lut.LoadUnsorted(keys.data(), ids.data(), key_count, block_size);
    TOOLS_LOGDUMP(load_info);
    
    logprint(lut.AllocatedByteCountString());
    
    if( load_info )
    {
        Msgr::eprint("ExportTable", "Failed to load keys and ids into ", Klut_T::Lut_T::ClassName(), ".");
        return false;
    }
    
    return lut.WriteToFile( TableFile() );
}
