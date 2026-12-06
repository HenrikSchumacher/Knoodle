private:

template<bool sortedQ, typename K_T, typename V_T, IntQ I_0>
int LoadBlock(
    const Size_T b,
    const Size_T leaf_idx,
    mref<Size_T> ptr,
    cptr<K_T>    keys, cptr<V_T> vals, cptr<I_0> ordering
)
{
    if constexpr ( !sortedQ ) { (void)ordering; }
    
    // Get start and end of block.
    const Size_T k_begin = BlockBegin(b);
    
    // When block_size == 1 and b > full_block_count, then this block is empty. There is nothing to load, so we can terminate without error.
    if( k_begin >= key_count ) { return 0; }
    
    // Remember the starting position of this block in `buffer`.
    if( StorePointer(ptr, b) ) { return 666; }
    
    const Size_T k_end = k_begin + ThisBlockSize(b);
//    TOOLS_LOGDUMP(b);
//    TOOLS_LOGDUMP(k_begin);
//    TOOLS_LOGDUMP(k_end);
    
    
    Size_T l = COND( sortedQ, k_begin, static_cast<Size_T>(ordering[k_begin]) );
    
    if constexpr ( !sortedQ )
    {
        if( l >= key_count )
        {
            Msgr::eprint("LoadBlock", "Index of supplied reordering is out of bounds.");
            return 9;
        }
    }
    
    values[k_begin] = static_cast<Value_T>(vals[l]);
    
    // Only the key of the block to the right of a leaf node needs to be stored  explicitly.
    if( b % Size_T{2} )
    {
        node_keys[leaf_idx] = static_cast<Key_T>(keys[l]);
    }
                     

    Key_T prev_key = static_cast<Key_T>(keys[l]);
    Key_T this_key;
    
    // We write the first key of each block to block_keys.
    // No need to store it in buffer.
    
    for( Size_T k = k_begin + Size_T{1}; k < k_end; ++k )
    {
        l = COND( sortedQ, k, static_cast<Size_T>(ordering[k]) );
        
        if constexpr ( !sortedQ )
        {
            if( l >= key_count )
            {
                Msgr::eprint("LoadBlock", "Index of supplied reordering is out of bounds.");
                return 9;
            }
        }
        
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
        this_key.template WriteBytes<internal_endian>( &buffer[ptr], delta_byte_count );
        
        prev_key = this_key;
        ptr += static_cast<Size_T>(delta_byte_count);
    }
    
    return 0;
}

template<bool sortedQ, typename K_T, typename V_T, IntQ I_0>
int Load_impl( cptr<K_T> keys, cptr<V_T> vals, cptr<I_0> ordering )
{
    Node_T node = T.Root();
    
    bool continueQ = true;
    
    // TODO: Insert correct error flag here.
    
    buffer.template RequireSize<false>(KeyCount() * (KeyByteCount() + Size_T{1}) );
    
    if( key_count == 0 ) {return -1; }
    
    auto perm = [ordering]( const Size_T k ) -> Size_T
    {
        if constexpr ( sortedQ )
        {
            (void)ordering;
            return k;
        }
        else
        {
            return static_cast<Size_T>(ordering[k]);
        }
    };
        
    {
        Size_T k = 0;
        Size_T l = perm(k);
        first_key = static_cast<Key_T>(keys[l]);
    }
    {
        Size_T k = key_count - Size_T{1};
        Size_T l = perm(k);
        last_key = static_cast<Key_T>(keys[l]);
    }
    
    int info;
    Size_T ptr = 0;
    
    while( continueQ )
    {
        if( node.LeafQ() )
        {
            // Beware: each Leaf node holds two blocks.
            const Size_T b_L = Size_T{2} * node.Column();
            const Size_T b_R = Size_T{2} * node.Column() + Size_T{1};
            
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
                    // If we have interior nodes, then no block is empty.
                    // So we do not have to check whether k < key_count.
                    const Size_T k = BlockBegin(Block(node));
                    
                    const Size_T l = perm(k);
                    
                    if( l >= key_count )
                    {
                        Msgr::eprint("Load_impl", "Index of supplied reordering is out of bounds.");
                        return 9;
                    }
                    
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
    
    if( StorePointer(ptr, BlockCount()) ) { return 666; }
        
    buffer.template Resize<true>(ptr);
    loadedQ = true;
    
    return 0;
}

private:

int StorePointer( const Size_T ptr, const Size_T b )
{
    if( !std::in_range<Ptr_T>(ptr) )
    {
        failedQ = true;
        return 1;
    }
    else
    {
        block_ptr[b] = static_cast<Ptr_T>(ptr);
        return 0;
    }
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
    
    Size_T * ordering = nullptr;
    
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
        Msgr::eprint("LoadUnsorted", "Function Reset raised error code = ", info, ".");
        failedQ = true;
        return info;
    }
    
    Tensor1<Size_T,Size_T> ordering ( KeyCount() );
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
    
    const Size_T n = int_cast<Size_T>(key_count_);
    const Size_T m = int_cast<Size_T>(key_size_);
    
//    tic(MethodName("LoadUnsortedByteSequences") + " convert");
    Tensor1<Key_T,Size_T> key_buffer( n );
    
    for( Size_T k = 0; k < n; ++k )
    {
        key_buffer[k].template ReadBytes<external_endian>(&keys[m * k], m);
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
