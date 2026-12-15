
public:

template<IntQ ExtInt>
Key_T Key( ExtInt key_index ) const
{
    const Size_T k = ToSize_T(key_index);
    
    Size_T b       = FloorDivide(k,block_size);
    Size_T k_begin = BlockBegin(b);
    Size_T k_end   = k_begin + ThisBlockSize(b);
    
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
    
    if( b <= Size_T{0} )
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
            const Size_T node_block = node.LeafQ()
                                    ? Size_T{2} * node.Column() + Size_T{1}
                                    : Size_T{2} * node.Right().Begin();
            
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
        
    Size_T ptr = static_cast<Size_T>(block_ptr[b]);
    
    Size_T i;
    for( i = k_begin; i < k; ++i )
    {
        const Byte_T delta_byte_count = buffer[ptr];
        ++ptr;
        curr_key.template ReadBytes<internal_endian,true>(&buffer[ptr], delta_byte_count);
        ptr += static_cast<Size_T>(delta_byte_count);
    }
    
    return curr_key;
}

template<IntQ ExtInt>
ByteSequence_T KeyByteSequence( ExtInt key_index ) const
{
    return ToByteSequence(Key(key_index));
}


template<typename B_T>
void WriteBlock( Size_T b, cref<Key_T> block_key, mptr<B_T> keys ) const
{
    const Size_T k_begin = BlockBegin(b);
    const Size_T k_end   = k_begin + ThisBlockSize(b);
    
    Key_T curr_key = block_key;
    
    curr_key.template WriteBytes<external_endian>(&keys[KeyByteCount() * k_begin], KeyByteCount());
    
    Size_T ptr = static_cast<Size_T>(block_ptr[b]);
    
    for( Size_T k = k_begin + Size_T{1}; k < k_end; ++k )
    {
        const Byte_T delta_byte_count = buffer[ptr];
        ++ptr;
        curr_key.template ReadBytes<internal_endian,true>(&buffer[ptr], delta_byte_count);
        ptr += delta_byte_count;
        curr_key.template WriteBytes<external_endian>(&keys[KeyByteCount() * k], KeyByteCount());
    }
}


template<IntQ Ext_T>
void WriteKeyByteSequences( mptr<Ext_T> key_seqs ) const
{
    WriteBlock(Size_T{0},first_key,key_seqs);
    
    Node_T node = T.Root();
    bool continueQ = true;

    while( continueQ )
    {
        if( node.LeafQ() )
        {
            const Size_T b = Size_T{2} * node.Column() + Size_T{1};
            WriteBlock(b, node_keys[node.Index()], key_seqs);
            node = node.Parent();
        }
        else
        {
            switch( node.From() )
            {
                case 'P' :
                {
                    // Node is visited for the first time from its parent.
                    const Size_T b = Size_T{2} * node.Right().Begin();
                    WriteBlock(b,node_keys[node.Index()] ,key_seqs);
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
}

template<IntQ T = Byte_T, IntQ ExtInt = Size_T>
Tensor2<T,ExtInt> KeyByteSequences() const
{
    Tensor2<T,ExtInt> key_seqs ( KeyCount(), KeyByteCount() );
        
    WriteKeyByteSequences( key_seqs.data() );
    
    return key_seqs;
}
