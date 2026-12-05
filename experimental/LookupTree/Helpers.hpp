private:

//Size_T ThisBlockSize( Size_T b ) const
//{
//    return ((b + Size_T{1}) == block_count) ? last_block_size : block_size;
//}
//
//public:
//
//static int MemCmp( const Byte_T * key_0, const Byte_T * key_1, const Size_T n )
//{
//    return std::memcmp(key_0,key_1,static_cast<Size_T>(n));
//}


static ByteSequence_T ToByteSequence( cref<Key_T> key )
{
    ByteSequence_T a;
    key.template WriteBytes<ByteSequence_T::endian>(a.data(),Key_T::ByteCount());
    return a;
}

static Size_T Block( cref<Node_T> node )
{
    if( node.LeafQ() )
    {
        return Size_T{2} * node.Column() + Size_T{1};
    }
    else
    {
        return Size_T{2} * node.Right().Begin();
    }
}
