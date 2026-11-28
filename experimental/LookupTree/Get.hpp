
public:

template<IntQ ExtInt>
Key_T Key( ExtInt key_index ) const
{
    const Int k = int_cast<Int>(key_index);
    
    Int b       = FloorDivide(k,block_size);
    Int k_begin = BlockBegin(b);
    Int k_end   = k_begin + ThisBlockSize(b);
    
    while( k_end <= k )
    {
        ++b;
        k_begin = k_end;
        k_end += ThisBlockSize(b);
    }
    
//    TOOLS_DUMP(k);
//    TOOLS_DUMP(b);
//    TOOLS_DUMP(BlockBegin(b));
//    TOOLS_DUMP(BlockBegin(b+1));
    
    Key_T curr_key;
    
    if( b <= Int{0} )
    {
        curr_key = first_key;
    }
    else if( b >= BlockCount() )
    {
        return last_key;
    }
    else
    {
        Node_T node = T.Root();
        
        while( true )
        {
            const Int node_block = node.LeafQ()
                                 ? Int{2} * node.Column() + Int{1}
                                 : Int{2} * node.Right().Begin();
            
            if( b < node_block )
            {
                node = node.Left();
                continue;
            }
            else if( b > node_block )
            {
                node = node.Right();
                continue;
            }
            else if( b == node_block )
            {
                break;
            }
            
            if ( node.LeafQ() )
            {
                Msgr::eprint("Get","Leaf node reached without finding correct block.");
                TOOLS_DUMP(node);
                TOOLS_DUMP(node_block);
                TOOLS_DUMP(b);
            }
            
        } // while( true )
        
        curr_key = node_keys[node.Index()];
    }
    
//    valprint("block_key_seq",ToByteSequence(curr_key));
        
    Int ptr = block_ptr[b];
    
    Int i;
    for( i = k_begin; i < k; ++i )
    {
//        TOOLS_DUMP(i);
        const Int delta_byte_count = buffer[ptr];
//        TOOLS_DUMP(delta_byte_count);
        ++ptr;
        FromLittleEndian<VarSize,true>(&buffer[ptr], curr_key, delta_byte_count);
        ptr += delta_byte_count;
    }
    
//    valprint("key_seq",ToByteSequence(curr_key));
    
    return curr_key;
}

template<typename B_T>
void WriteBlock( Int b, cref<Key_T> block_key, mptr<B_T> keys ) const
{
    const Int k_begin = BlockBegin(b);
    const Int k_end   = k_begin + ThisBlockSize(b);
    
    Key_T curr_key = block_key;

    ToLittleEndian<KeyByteCount()>(curr_key, &keys[KeyByteCount() * k_begin]);
    
    Int ptr = block_ptr[b];
    
    for( Int k = k_begin + Int{1}; k < k_end; ++k )
    {
        const Int delta_byte_count = buffer[ptr];
        ++ptr;
        FromLittleEndian<VarSize,true>(&buffer[ptr], curr_key, delta_byte_count);
        ptr += delta_byte_count;
        
        ToLittleEndian<KeyByteCount()>(curr_key, &keys[KeyByteCount() * k]);
    }
}

Tensor2<Byte_T,Int> KeySequences() const
{
    Tensor2<Byte_T,Int> keys ( KeyCount(), KeyByteCount() );
        
    WriteBlock(Int{0},first_key,keys.data());
    
    Node_T node = T.Root();
    bool continueQ = true;

    while( continueQ )
    {
        if( node.LeafQ() )
        {
            const Int b = Int{2} * node.Column() + Int{1};
            WriteBlock(b, node_keys[node.Index()], keys.data());
            node = node.Parent();
        }
        else
        {
            switch( node.From() )
            {
                case 'P' :
                {
                    // Node is visited for the first time from its parent.
                    const Int b = Int{2} * node.Right().Begin();
                    WriteBlock(b,node_keys[node.Index()] ,keys.data());
                    node = node.Left();
                    break;
                }
                case 'L' : node = node.Right(); break;
                case 'R' : node = node.Parent(); break;
                case 'N' :
                {
                    continueQ = false;
                }
                default:
                {
                    continueQ = false;
                }
            }
        }
        
    } // while( continueQ )
    
    return keys;
}
