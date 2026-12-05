private:

template<IntQ I_0, IntQ I_1>
int Reset( I_0 key_count_, I_1 max_block_size_ = default_block_size )
{
    loadedQ = false;
    failedQ = false;
    
    key_count = ToSize_T(key_count_);
    
    constexpr UInt8 max_d = static_cast<UInt8>(std::numeric_limits<Ptr_T>::digits - 1);
    
    if( std::cmp_greater( key_count_, Size_T{1} << max_d ) )
    {
        Msgr::eprint("Reset", "Requested key count is too big. Aborting.");
        failedQ = true;
        return 1;
    }
    
    Size_T max_block_size = Max(Size_T{2}, ToSize_T(max_block_size_));
    
    UInt8 d;
    
    // LookupTree needs at least two blocks because it has at least one node.
    // This is why we have to start at d = 1. (We have to subtract 1 when we build the tree.
    for( d = 1; d <= max_d; ++d )
    {
        block_count = Size_T{1} << d;
        block_size = (key_count + block_count - 1) >> d;
        
        if(
           (block_size > Size_T{0})
           && (block_size <= max_block_size)
           && ((block_size - 1) * block_count < key_count)
        )
        {
            break;
        }
    }
    
    full_block_count = block_count - (block_count * block_size - key_count);
    
//    TOOLS_DUMP(d);
//    TOOLS_DUMP(block_count);
//    TOOLS_DUMP(block_size);
//    TOOLS_DUMP(full_block_count);
//
//    TOOLS_DUMP((block_size - 1) * block_count);
//    TOOLS_DUMP(key_count);
//    TOOLS_DUMP(block_size * block_count);
    
    assert( block_count * block_size >= key_count );
    assert( full_block_count <= block_count );
    assert( full_block_count * block_size + (block_count - full_block_count) * (block_size - 1) == key_count );
    
    if( key_count != full_block_count * block_size + (block_count - full_block_count) * (block_size - 1))
    {
        Msgr::eprint("Reset", "Failed to compute block_size, block_count, and full_block_count.");
        failedQ = true;
        return 8;
    }
    
    T = Tree_T(static_cast<UInt8>(d - UInt8{1}));
    
    assert( T.NodeCount() + Size_T{1} == this->BlockCount() );
    
//    node_keys = Tensor1<Key_T  ,Size_T>(T.InteriorNodeCount());
    node_keys = Tensor1<Key_T  ,Size_T>(T.NodeCount(),Key_T());
    block_ptr = Tensor1<Ptr_T  ,Size_T>(BlockCount() + Size_T{1});
    values    = Tensor1<Value_T,Size_T>(KeyCount());
    
    return 0;
}
