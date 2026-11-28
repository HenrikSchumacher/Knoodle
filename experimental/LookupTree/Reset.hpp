private:

template<IntQ I_0, IntQ I_1>
int Reset( I_0 key_count_, I_1 max_block_size_ = default_block_size )
{
    loadedQ = false;
    failedQ = false;
    
    key_count = int_cast<Int>(key_count_);
    
    Int max_block_size = Max(Int{2}, int_cast<Int>(max_block_size_));
    
    // TODO: This while loop is a bit silly.
    Int x = key_count / max_block_size;
    UInt8 d = 1;
    
    while( x > Int{1} )
    {
        x /= Int{2};
        ++d;
    }

    block_count = static_cast<Int>(Int{1} << d);
    block_size = CeilDivide(key_count, block_count);
    full_block_count = block_count - (block_count * block_size - key_count);
    
//    TOOLS_DUMP(key_count);
//    TOOLS_DUMP(block_count);
//    TOOLS_DUMP(block_size);
//    TOOLS_DUMP(block_count * block_size);
//    TOOLS_DUMP(full_block_count);
    
    assert( block_count * block_size >= key_count );
    assert( full_block_count <= block_count );
    assert( full_block_count * block_size + (block_count - full_block_count) * (block_size - 1) == key_count );
    
    T = Tree_T(static_cast<UInt8>(d - UInt8{1}));
    
    assert( T.NodeCount() + Int{1} == this->BlockCount() );
    
//    node_keys = Tensor1<Key_T  ,Int>(T.InteriorNodeCount());
    node_keys = Tensor1<Key_T  ,Int>(T.NodeCount(),Key_T());
    block_ptr = Tensor1<Int    ,Int>(BlockCount() + Int{1});
    values    = Tensor1<Value_T,Int>(KeyCount());
    
    return 0;
}
