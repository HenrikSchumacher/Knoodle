public:

std::tuple<Size_T,Key_T,int> FindBlock( const Key_T & key ) const
{
    {
        auto cmp = (key <=> first_key);
        if( cmp  < 0 ) { return {Size_T{0},invalid_key,3}; } // Mark as lower fail.
        if( cmp == 0 ) { return {Size_T{0},first_key  ,1}; } // Mark as exact hit.
    }
    
    {
        auto cmp = (key <=> last_key);
        if( cmp  > 0 ) { return {BlockCount(),invalid_key ,4}; } // Mark as upper fail.
        if( cmp == 0 ) { return {BlockCount(),last_key    ,2}; } // Mark as exact hit on last entry.
    }
    
    Node_T node = T.Root();
    
    Size_T L_blk = 0;
    Key_T  L_key = first_key;
//    Size_T R_blk = BlockCount(); // Actually not needed.
//    Key_T  R_key = last_key;     // Actually not needed.
    
    // Invariants from here on: L_key <= key < R_key
    while( true )
    {
        Size_T C_blk = Block(node);
        Key_T  C_key = node_keys[node.Index()];
        
        auto cmp = (key <=> C_key);
        if( cmp < 0 )
        {
//            R_blk = C_blk; // Actually not needed.
//            R_key = C_key; //Actually not needed.
            
            if( node.LeafQ() ) { break; }
            
            node = node.Left();
        }
        else if( cmp == 0 )
        {
            return {C_blk,C_key,1};  // Mark as exact hit.
        }
        else // if( cmp >= 0 )
        {
            L_blk = C_blk;
            L_key = C_key;
            
            if( node.LeafQ() ) { break; }
            
            node = node.Right();
        }
    }
    
    return {L_blk, L_key, 0};  // Mark as inexact hit.
}

template<IntQ B_T, IntQ ExtInt>
std::tuple<Size_T,Key_T,int> FindBlock( cptr<B_T> key_byte_seq, ExtInt key_size_ ) const
{
    // We reject byte sequences that are longer than the keys.
    if( std::cmp_greater(key_size_,KeyByteCount()) ) { return {BlockCount(), invalid_key ,5}; }
    
    Key_T key;
    key.template ReadBytes<external_endian>(key_byte_seq, key_size_);
    return FindBlock(key);
}


public:

FindResult_T Find( const Key_T & key ) const
{
    if( failedQ ) { return {DefaultValue,ErrorFlag_T::Failed}; }
    if( key_count <= Size_T{0} ) { return {DefaultValue,ErrorFlag_T::NotFound}; }
    
    Size_T b;
    Key_T curr_key;
    int info;
    
    std::tie(b,curr_key,info) = FindBlock(key);

    Size_T k_begin = BlockBegin(b);
    
    switch( info )
    {
        case 0  : break; // Move on to search within the block.
        case 1  : return {values[k_begin]              , ErrorFlag_T::Success     };
        case 2  : return {values[key_count - Size_T(1)], ErrorFlag_T::Success     };
        case 3  : return {DefaultValue                 , ErrorFlag_T::NotFound    };
        case 4  : return {DefaultValue                 , ErrorFlag_T::NotFound    };
        case 5  : return {DefaultValue                 , ErrorFlag_T::InvalidQuery};
        default : return {DefaultValue                 , ErrorFlag_T::InvalidQuery};
    }
    
    if( curr_key == key )
    {
        return {values[k_begin], ErrorFlag_T::Success};
    }
    
    Size_T k_end = k_begin + ThisBlockSize(b);
    Size_T ptr = static_cast<Size_T>(block_ptr[b]);
    
    for( Size_T k = k_begin + Size_T{1}; k < k_end; ++k )
    {
        const Byte_T delta_byte_count = buffer[ptr];
        ++ptr;
        
        // We only overwrite the `delta_byte_count` least significant bytes of curr_key.
        curr_key.template ReadBytes<internal_endian,true>(&buffer[ptr], delta_byte_count);
        
        auto cmp = (curr_key <=> key);
        if( cmp == 0 ) { return {values[k]   ,ErrorFlag_T::Success }; }
        if( cmp  > 0 ) { return {DefaultValue,ErrorFlag_T::NotFound}; }
        
        ptr += static_cast<Size_T>(delta_byte_count);
    }
     
    return {DefaultValue,ErrorFlag_T::NotFound};
}

template<IntQ B_T, IntQ ExtInt>
FindResult_T Find( cptr<B_T> key_byte_seq, ExtInt key_size_ ) const
{
    // We reject byte sequences that are longer than the keys.
    if( std::cmp_greater(key_size_,KeyByteCount()) )
    {
        return {DefaultValue,ErrorFlag_T::InvalidQuery};
    }
    
    Key_T key;
    key.template ReadBytes<external_endian>(key_byte_seq, key_size_);
    
    return Find(key);
}
