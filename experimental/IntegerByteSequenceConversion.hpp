#pragma once

namespace Tools
{

    std::string ToString( std::endian e )
    {
        if ( e == std::endian::little )
        {
            return "LittleEndian";
        }
        else if ( e == std::endian::big )
        {
            return "BigEndian";
        }
        else
        {
            return "Unknown";
        }
    }
    
    constexpr auto to_ct_string( std::endian e )
    {
        if ( e == std::endian::little )
        {
            return ct_string("LilEndian");
        }
        else if  ( e == std::endian::big )
        {
            return ct_string("BigEndian");
        }
        else
        {
            return ct_string("MixEndian");
        }
    }
    
    /*!@brief Convert a little-endian byte sequence to an unsigned integer.
     *
     * The _first_ byte of the input is interpreted as _least_ significant; it is moved to the least significant byte of the output. Superfluous input bytes are ignored.
     *
     * @param b Input pointer to a sequence of bytes.
     *
     * @param x Output integer.
     *
     * @param n Length of the byte sequence.
     *
     * @tparam N Compile-time length of byte sequence; when > 0, the input `N` is used as byte length; otherwise, `n` is used.
     *
     * @tparam keep_high_bytesQ Whether to keep the high bytes of `x` as they were. If you want to overwrite only the lower `n` bytes of `x`, but keep the other ones, then set this to `false`.
     */
    template<
        Size_T N = VarSize,
        bool keep_high_bytesQ = false,
        IntQ Byte_T, UnsignedIntQ UInt, IntQ ExtInt = Size_T
    >
    constexpr void FromLittleEndian( cptr<Byte_T> b, mref<UInt> x, const ExtInt n = static_cast<ExtInt>(N) )
    {
        if constexpr( std::endian::native == std::endian::little )
        {
            if constexpr ( !keep_high_bytesQ )
            {
                x = UInt{0};
            }
            copy_buffer<N>( b, reinterpret_cast<UInt8 *>(&x), ToSize_T(n) );
        }
        else
        {
            if constexpr ( N == VarSize )
            {
                const Size_T byte_count = std::min(sizeof(UInt),ToSize_T(n));
                
                if constexpr ( keep_high_bytesQ )
                {
                    x >>= (CHAR_BIT * byte_count);
                    x <<= (CHAR_BIT * byte_count);
                }
                else
                {
                    x = UInt{0};
                }
                
                for( Size_T i = 0; i < byte_count; ++i )
                {
                    x |= ( static_cast<UInt>(static_cast<UInt8>(b[i])) << (CHAR_BIT * i) );
                }
            }
            else
            {
                const Size_T byte_count = std::min(sizeof(UInt),N);
                
                if constexpr ( keep_high_bytesQ )
                {
                    x >>= (CHAR_BIT * byte_count);
                    x <<= (CHAR_BIT * byte_count);
                }
                else
                {
                    x = UInt{0};
                }
                
                for( Size_T i = 0; i < byte_count; ++i )
                {
                    x |= ( static_cast<UInt>(static_cast<UInt8>(b[i])) << (CHAR_BIT * i) );
                }
            }
        }
    }
    
    /*!@brief Convert an unsigned integer to a little-endian byte sequence.
     *
     * The _first_ byte of the output is interpreted as least significant; the least significant byte of the input is moved into it. Superfluous input bytes are ignored.
     *
     * @param x Input integer.
     *
     * @param b Output pointer to a sequence of bytes.
     *
     * @param n Length of the byte sequence.
     *
     * @tparam N Compile-time length of byte sequence; when > 0, the input `N` is used as byte length; otherwise, `n` is used.
     */
    template<Size_T N = VarSize, UnsignedIntQ UInt, IntQ Byte_T, IntQ ExtInt = Size_T>
    constexpr void ToLittleEndian( cref<UInt> x, mptr<Byte_T> b, const ExtInt n = static_cast<ExtInt>(N) )
    {
        
        if constexpr( std::endian::native == std::endian::little )
        {
            copy_buffer( reinterpret_cast<const UInt8 *>(&x), b, ToSize_T(n) );
        }
        else
        {
            if constexpr ( N == VarSize )
            {
                const Size_T byte_count = std::min(sizeof(UInt),ToSize_T(n));
                
                for( Size_T i = 0; i < byte_count; ++i )
                {
                    b[i] = static_cast<Byte_T>( static_cast<UInt8>(x >> (CHAR_BIT * i)) );
                }
            }
            else
            {
                const Size_T byte_count = std::min(sizeof(UInt),N);
                
                for( Size_T i = 0; i < byte_count; ++i )
                {
                    b[i] = static_cast<Byte_T>( static_cast<UInt8>(x >> (CHAR_BIT * i)) );
                }
            }
        }
    }

    /*!@brief Convert a big-endian byte sequence to an unsigned integer type `I`.
     *
     * The _last_ byte of the output is interpreted as least significant; it is moved to the least significant byte of the output. Superfluous input bytes are ignored.
     *
     * @param b Input pointer to a sequence of bytes.
     *
     * @param x Output integer.
     *
     * @param n Length of the byte sequence.
     *
     * @tparam N Compile-time length of byte sequence; when > 0, the input `N` is used as byte length; otherwise, `n` is used.
     *
     * @tparam keep_high_bytesQ Whether to keep the high bytes of `x` as they were. If you want to overwrite only the lower `n` bytes of `x`, but keep the other ones, then set this to `false`.
     */
    template<Size_T N = VarSize, bool keep_high_bytesQ = false, IntQ Byte_T, UnsignedIntQ UInt, IntQ ExtInt = Size_T>
    constexpr void FromBigEndian( cptr<Byte_T> b, mref<UInt> x, const ExtInt n = static_cast<ExtInt>(N) )
    {
        if constexpr ( N == VarSize )
        {
            const Size_T byte_count = std::min(sizeof(UInt),ToSize_T(n));
            const Size_T m = byte_count - 1;
            
            if constexpr ( keep_high_bytesQ )
            {
                x >>= (CHAR_BIT * byte_count);
                x <<= (CHAR_BIT * byte_count);
            }
            else
            {
                x = UInt{0};
            }
            
            for( Size_T i = 0; i < byte_count; ++i )
            {
                x |= ( static_cast<UInt>(static_cast<UInt8>(b[m - i])) << (CHAR_BIT * i) );
            }
        }
        else
        {
            constexpr Size_T byte_count = std::min(sizeof(UInt),N);
            constexpr Size_T m = byte_count - 1;
            
            if constexpr ( keep_high_bytesQ )
            {
                x >>= (CHAR_BIT * byte_count);
                x <<= (CHAR_BIT * byte_count);
            }
            else
            {
                x = UInt{0};
            }
            
            for( Size_T i = 0; i < byte_count; ++i )
            {
                x |= ( static_cast<UInt>(static_cast<UInt8>(b[m - i])) << (CHAR_BIT * i) );
            }
        }
    }

    /*!@brief Convert an unsigned integer to a big-endian byte sequence.
     *
     * The _last_ byte of the output is interpreted as least significant; the least significant byte of the input is moved into it. Superfluous input bytes are i
     *
     * @param x Input integer.
     *
     * @param b Output pointer to a sequence of bytes.
     *
     * @param n Length of the byte sequence.
     *
     * @tparam N Compile-time length of byte sequence; when > 0, the input `N` is used as byte length; otherwise, `n` is used.
     */
    template<Size_T N = VarSize, UnsignedIntQ UInt, IntQ Byte_T, IntQ ExtInt = Size_T>
    constexpr void ToBigEndian( cref<UInt> x, mptr<Byte_T> b, const ExtInt n = static_cast<ExtInt>(N) )
    {
        if constexpr ( N == VarSize )
        {
            const Size_T byte_count = std::min(sizeof(UInt),ToSize_T(n));
            const Size_T m = byte_count - 1;
            
            for( Size_T i = 0; i < byte_count; ++i )
            {
                b[m - i] = static_cast<Byte_T>( static_cast<UInt8>(x >> (CHAR_BIT * i)) );
            }
        }
        else
        {
            constexpr Size_T byte_count = std::min(sizeof(UInt),N);
            constexpr Size_T m = byte_count - 1;
            
            for( Size_T i = 0; i < byte_count; ++i )
            {
                b[m - i] = static_cast<Byte_T>( static_cast<UInt8>(x >> (CHAR_BIT * i)) );
            }
        }
    }

    template<UnsignedIntQ UInt>
    static constexpr Size_T SignificantByteCount( const UInt & a )
    {
        return static_cast<Size_T>(static_cast<int>(sizeof(UInt)) - FloorDivide(std::countl_zero(a), CHAR_BIT));
    }
    
    template<UnsignedIntQ UInt>
    static Size_T DeltaByteCount( const UInt & a, const UInt & b )
    {
        return SignificantByteCount(a ^ b);
    }
    
} // namespace Tools
