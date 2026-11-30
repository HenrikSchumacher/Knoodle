private:

template<bool sortedQ, typename K_T, typename V_T, IntQ I_0>
int LoadBlock(
    const Int  b,
    const Int  leaf_idx,
    mref<Int>  ptr,
    cptr<K_T>  keys, cptr<V_T> vals, cptr<I_0> ordering
)
{
    if constexpr ( !sortedQ ) { (void)ordering; }
    
    // Remember the starting position of this block in `buffer`.
    block_ptr[b] = ptr;
    
    // Get start and end of block.
    const Int k_begin = BlockBegin(b);
    const Int k_end   = static_cast<Int>(k_begin + ThisBlockSize(b));
//    TOOLS_LOGDUMP(b);
//    TOOLS_LOGDUMP(k_begin);
//    TOOLS_LOGDUMP(k_end);
    
    Int l = COND( sortedQ, k_begin, static_cast<Int>(ordering[k_begin]) );
    values[k_begin] = static_cast<Value_T>(vals[l]);
    
    // Only the key of the block to the right of a leaf node needs to be stored  explicitly.
    if( b % Int{2} )
    {
        node_keys[leaf_idx] = static_cast<Key_T>(keys[l]);
    }
                     

    Key_T prev_key = static_cast<Key_T>(keys[l]);
    Key_T this_key;
    
    // We write the first key of each block to block_keys.
    // No need to store it in buffer.
    
    for( Int k = static_cast<Int>(k_begin + Int{1}); k < k_end; ++k )
    {
        l = COND( sortedQ, k, static_cast<Int>(ordering[k]) );
        values[k] = static_cast<Value_T>(vals[l]);
        this_key = static_cast<Key_T>(keys[l]);
        
        const Size_T delta_byte_count = DeltaByteCount(this_key, prev_key);
        
        // key and last_key coincide. Abort.
        if( delta_byte_count == Size_T{0} )
        {
            Msgr::eprint("LoadBlock","this_key and prev_key coincide. Input keys contain duplicates.");
            TOOLS_LOGDUMP(this_key);
            TOOLS_LOGDUMP(prev_key);
            return 10;
        }

        buffer[ptr] = static_cast<Byte_T>(delta_byte_count);
        ++ptr;
        this_key.template Write<internal_endian>( &buffer[ptr], delta_byte_count );
        
        prev_key = this_key;
        ptr += delta_byte_count;
    }
    
    return 0;
}

template<bool sortedQ, typename K_T, typename V_T, IntQ I_0>
int Load_impl( cptr<K_T> keys, cptr<V_T> vals, cptr<I_0> ordering )
{
    Node_T node = T.Root();
    
    bool continueQ = true;
    
    // TODO: Insert correct error flag here.
    
    buffer.template RequireSize<false>(KeyCount() * (KeyByteCount() + Int{1}) );
    
    if( key_count == 0 ) {return -1; }
    
    auto perm = [ordering]( const Int k ) -> Int
    {
        if constexpr ( sortedQ )
        {
            (void)ordering;
            return k;
        }
        else
        {
            return static_cast<Int>(ordering[k]);
        }
    };
        
    {
        Int k = 0;
        Int l = perm(k);
        first_key = static_cast<Key_T>(keys[l]);
    }
    {
        Int k = key_count - Int{1};
        Int l = perm(k);
        last_key = static_cast<Key_T>(keys[l]);
    }
    
    int info;
    Int ptr = 0;
    
    while( continueQ )
    {
        if( node.LeafQ() )
        {
            // Beware: each Leaf node holds two blocks.
            const Int b_L = static_cast<Int>(Int{2} * node.Column()         );
            const Int b_R = static_cast<Int>(Int{2} * node.Column() + Int{1});
            
            info = this->template LoadBlock<sortedQ>(b_L, node.Index(), ptr, keys, vals, ordering);
            if( info ) { return info; };
            info = this->template LoadBlock<sortedQ>(b_R, node.Index(), ptr, keys, vals, ordering);
            if( info ) { return info; };
            
            node = node.Parent();
        }
        else
        {
            switch( node.From() )
            {
                case 'P':
                {
                    const Int k = BlockBegin(Block(node));
                    const Int l = perm(k);
                    node_keys[node.Index()] = static_cast<Key_T>(keys[l]);
                    
                    node = node.Left();
                    break;
                }
                case 'L': node = node.Right(); break;
                case 'R': node = node.Parent(); break;
                case 'N':
                {
                    continueQ = false;
                    break;
                }
                default:
                {
                    Msgr::eprint("Load_impl","Unknow value of node.from. Aborting.");
                    auto c = node.From();
                    TOOLS_DUMP(std::string_view(&c,&c+1));
                    continueQ = false;
                    failedQ = true;
                    break;
                }
            }
        }
    }
    
    block_ptr[BlockCount()] = ptr;
    buffer.template Resize<true>(ptr);
    loadedQ = true;
    
    return 0;
}

public:

template<IntQ B_T, typename V_T, IntQ I_1, IntQ I_2>
int LoadSorted(
    cptr<B_T> keys,
    cptr<V_T> vals,
    const I_1 key_count_,
    const I_2 max_block_size_ = default_block_size
)
{
    int info = Reset( key_count_, max_block_size_ );
    
    if( info )
    {
        Msgr::eprint("LoadSorted","Function Reset raised error code = ", info, ".");
        return info;
    }
    
    Int * ordering = nullptr;
    
    info = this->Load_impl<true>( keys, vals, ordering );
    
    if( info )
    {
        failedQ = true;
        Msgr::eprint("LoadSorted", "Failed with wrror code = ", info, ".");
    }
    
    return info;
}

template<typename K_T, typename V_T>
int LoadUnsorted(
    cptr<K_T> keys,
    cptr<V_T> vals,
    const IntQ auto key_count_,
    const IntQ auto max_block_size_ = default_block_size
)
{
    int info = Reset( key_count_, max_block_size_ );
    
    if( info )
    {
        Msgr::eprint("LoadUnsorted","Function Reset raised error code = ", info, ".");
        failedQ = true;
        return info;
    }
    
    Tensor1<Int,Int> ordering ( KeyCount() );
    iota_buffer( ordering.data(), KeyCount() );
    
//    tic(MethodName("LoadUnsorted") + " sort");
    std::sort(
        ordering.begin(),
        ordering.end(),
        [keys]( const Size_T i, const Size_T j ) -> bool
        {
//            return (i != j) && ( static_cast<Key_T>(keys[i]) <  static_cast<Key_T>(keys[j]) );
            return ( static_cast<Key_T>(keys[i]) <  static_cast<Key_T>(keys[j]) );
        }
    );
//    toc(MethodName("LoadUnsorted") + " sort");
                            
//    tic(MethodName("LoadUnsorted") + " load");
    info = this->Load_impl<false>( keys, vals, ordering.data() );
//    toc(MethodName("LoadUnsorted") + " load");
    
    if( info )
    {
        failedQ = true;
        Msgr::eprint("LoadUnsorted", "Failed with error code = ", info, ".");
    }
    
    return info;
}




template<IntQ B_T, typename V_T>
int LoadUnsortedByteSequences(
    cptr<B_T> keys,
    cptr<V_T> vals,
    const IntQ auto key_count_,
    const IntQ auto key_size_,
    const IntQ auto max_block_size_ = default_block_size
)
{
    if( std::cmp_greater(key_size_, sizeof(Key_T)) )
    {
        failedQ = true;
        Msgr::eprint("LoadUnsortedByteSequences", "key size ", key_size_, " is too big for key type ", TypeName<Key_T>, ".");
        // TODO: Organize error codes.
        return 1;
    }
    
    const Int n = int_cast<Int>(key_count_);
    const Int m = int_cast<Int>(key_size_);
    
//    tic(MethodName("LoadUnsortedByteSequences") + " convert");
    Tensor1<Key_T,Int> key_buffer( n );
    
    for( Int k = 0; k < n; ++k )
    {
        key_buffer[k].template Read<external_endian>(&keys[m * k], m);
    }
//    toc(MethodName("LoadUnsortedByteSequences") + " convert");
    
    int info = this->LoadUnsorted( key_buffer.data(), vals, key_count_, max_block_size_ );
    
    if( info )
    {
        failedQ = true;
        Msgr::eprint("LoadUnsortedByteSequences", "Failed with error code = ", info, ".");
    }
    
    return info;
}
