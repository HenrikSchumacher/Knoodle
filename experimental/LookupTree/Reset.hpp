private:

template<IntQ I_0, IntQ I_1>
int Reset( I_0 key_count_, I_1 max_block_size_ = default_block_size )
{
    // DEBUGGING
    logprint(MethodName("Reset"), "<", TypeName<I_0>, ",", TypeName<I_1>, ">");
    
    loadedQ = false;
    failedQ = false;
    
    // DEBUGGING
    TOOLS_LOGDUMP(key_count_);
    TOOLS_LOGDUMP(max_block_size_);
    
    constexpr UInt8 max_d = static_cast<UInt8>(std::numeric_limits<Ptr_T>::digits - 1);
    
    if( std::cmp_greater( key_count_, Size_T{1} << max_d ) )
    {
        Msgr::eprint("Reset", "Requested key count is too big. Aborting.");
        failedQ = true;
        return 1;
    }
    
    key_count = ToSize_T(key_count_);

    TOOLS_LOGDUMP(key_count);
    
    // Here something special happens. When we have 0 or 1 key, then our tree consists only of the root node, which is also a leaf node. Then there must be at least two blocks, but we have not enough keys to fill them all. So we must allow empty nodes by setting `block_size` to 1. If we have exactly 2 keys, then we also must allow `block_size == 1`. So, `max_block_size` must at least be `1`. In all other cases, we can make the `block_size` 2 or greater.
    
    const bool tinyQ = (key_count < Size_T{3});
    
    const Size_T min_block_size = tinyQ ? Size_T{1} : Size_T{2};
    
    const Size_T max_block_size = Max( min_block_size, ToSize_T(max_block_size_) );
    
    TOOLS_LOGDUMP(min_block_size);
    TOOLS_LOGDUMP(max_block_size);
    
    UInt8 d;
    
    if( tinyQ )
    {
        d = 1;
        block_count      = Size_T{2};
        block_size       = Size_T{1};
        full_block_count = key_count;
    }
    else
    {
        // LookupTree needs at least two blocks because it has at least one node.
        // This is why we have to start at d = 1. (We have to subtract 1 when we build the tree.
        // We start with big block_size and successively decrease it, until we have block_size <= max_block_size.
        for( d = 1; d <= max_d; ++d )
        {
            block_count = Size_T{1} << d;
            block_size = (key_count + block_count - 1) >> d;
            
            if( block_size <= max_block_size ) { break; }
        }
    }

    TOOLS_LOGDUMP(d);
    TOOLS_LOGDUMP(block_count);
    TOOLS_LOGDUMP(block_size);
    assert( block_size >= min_block_size );
    assert( block_size <= max_block_size );
    assert( block_count * block_size >= key_count );
    
    // This formular is correct also if tinyQ == true;
    full_block_count = block_count - (block_count * block_size - key_count);

    TOOLS_LOGDUMP(full_block_count);
    
    assert( full_block_count <= block_count );
    assert( key_count == (full_block_count * block_size + (block_count - full_block_count) * (block_size - 1)) );
    
    T = Tree_T(static_cast<UInt8>(d - UInt8{1}));
    
    TOOLS_LOGDUMP(T.NodeCount());
    
    assert( (T.NodeCount() + Size_T{1}) == block_count );
    
    node_keys = Tensor1<Key_T  ,Size_T>(T.NodeCount(),Key_T());
    block_ptr = Tensor1<Ptr_T  ,Size_T>(block_count + Size_T{1});
    values    = Tensor1<Value_T,Size_T>(key_count);
    
    if( tinyQ ) { block_ptr.SetZero(); }
    
    return 0;
}
