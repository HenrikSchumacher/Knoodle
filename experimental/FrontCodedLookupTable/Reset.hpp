private:

template<IntQ I_0, IntQ I_1, IntQ I_2>
int Reset(
    const I_0 key_count_,
    const I_1 key_size_,
    const I_2 block_size_ = default_block_size
)
{
    loadedQ = false;
    failedQ = true;
    
    // TODO: We have to check whether Int is large enough.
    
    if( std::cmp_less(key_size_, 0) ) { return 1; }

    if( std::cmp_greater(key_size_, 256) ) { return 2; }

    if( std::cmp_less(key_count_, 0) ) { return 3; }
    
    if( std::cmp_less(block_size_, 0) ) { return 4; }
    
    
    key_count   = static_cast<Int>(Ramp(key_count_));
    key_size    = Max(Int{1},static_cast<Int>(Ramp(key_size_)));
    values      = Tensor1<Value_T,Int>(key_count);
    
    block_size  = Max(Int{1},static_cast<Int>(Ramp(block_size_)));
    blockedQ    = (block_size > Int{1});
    
    block_count = blockedQ ? CeilDivide(key_count,block_size) : key_count;

//    TOOLS_DUMP(blockedQ);
    
    if( blockedQ )
    {
        block_count = CeilDivide(key_count,block_size);
        last_block_size = (block_count > Int{0}) ? (key_count - (block_count - Int{1}) * block_size) : Int{0};
        block_keys  = Tensor2<Byte_T,Int>(block_count + Int{1}, key_size);
        block_ptr   = Tensor1<Int   ,Int>( block_count + Int{1});
        buffer      = Tensor1<Byte_T,Int>((key_count - block_count) * key_size, static_cast<Byte_T>(-1));
    }
    else
    {
        block_count = 0;
        last_block_size = 0;
        block_keys  = Tensor2<Byte_T,Int>(key_count, key_size);
        block_ptr   = Tensor1<Int   ,Int>(Int{0});
        buffer      = Tensor1<Byte_T,Int>(Int{0});
    }
    
    last_key    = Tensor1<Byte_T,Int>(key_size);
    this_key    = Tensor1<Byte_T,Int>(key_size);

    loadedQ     = false;
    failedQ     = false;
    
//    TOOLS_DUMP(key_count);
//    TOOLS_DUMP(block_count);
    
    return 0;
}
