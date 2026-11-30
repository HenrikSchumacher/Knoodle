private:

//Int ThisBlockSize( Int b ) const
//{
//    return ((b + Int{1}) == block_count) ? last_block_size : block_size;
//}
//
//public:
//
//static int MemCmp( const Byte_T * key_0, const Byte_T * key_1, const Int n )
//{
//    return std::memcmp(key_0,key_1,static_cast<Size_T>(n));
//}


static ByteSequence_T ToByteSequence( cref<Key_T> key )
{
    ByteSequence_T a;
    key.template Write<ByteSequence_T::endian>(a.data(),Key_T::ByteCount());
    return a;
}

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
