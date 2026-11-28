private:

Int ThisBlockSize( Int b ) const
{
    return ((b + Int{1}) == block_count) ? last_block_size : block_size;
}

public:

static int MemCmp( const Byte_T * key_0, const Byte_T * key_1, const Int n )
{
    return std::memcmp(key_0,key_1,static_cast<Size_T>(n));
}


public:

#ifdef TOOLS_INT128_AVAILABLE

static UInt128 Bytes_to_UInt128_LittleEndian( cptr<Byte_T> b, int n )
{
    UInt128 x = 0;
    for( int i = 0; i < Min(16,n); ++i )
    {
        x |= (UInt128{b[i]} << (8 * i));
    }
    return x;
}

static UInt128 Bytes_to_UInt128_BigEndian( cptr<Byte_T> b, int n )
{
    UInt128 x = 0;
    int m = n - 1;
    for( int i = 0; i < Min(16,n); ++i )
    {
        x |= (UInt128{b[m-i]} << (8 * i));
    }
    
    return x;
}

static UInt128 Bytes_to_UInt128( cptr<Byte_T> b, int n )
{
    UInt128 x;
    std::copy_n(b,n,reinterpret_cast<Byte_T *>(&x));
    return x;
}

#endif
