private:

//Int ThisBlockSize( Int b ) const
//{
//    return ((b + Int{1}) == block_count) ? last_block_size : block_size;
//}

public:

static int MemCmp( const Byte_T * key_0, const Byte_T * key_1, const Int n )
{
    return std::memcmp(key_0,key_1,static_cast<Size_T>(n));
}


static std::array<Byte_T,KeyByteCount()> ToByteSequence( cref<Key_T> key )
{
    std::array<Byte_T,KeyByteCount()> a;
    
    ToLittleEndian(key, &a[Size_T(0)],KeyByteCount());
    
    return a;
}

//static std::string ToByteSequenceString( cref<Key_T> key )
//{
//    std::array<Byte_T,KeyByteCount()> a;
//    
//    ToLittleEndian(key, &a[Size_T(0)],KeyByteCount());
//    
//    return ToString(a);
//}

static Int Block( cref<Node_T> node )
{
    if( node.LeafQ() )
    {
        return static_cast<Int>( Int{2} * node.Column() + Int{1} );
    }
    else
    {
        return static_cast<Int>( Int{2} * node.Right().Begin() );
    }
}
