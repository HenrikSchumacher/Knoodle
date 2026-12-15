#pragma once

namespace Knoodle
{
    // TODO: Shall we make this work with WideInt?
    // TODO: Or shall WideInt get the same interface?
    
    /*!@brief Wrapper type around an unsigned integer type to be used as `Key_T` in `LookupTree`.
     */
    template<UnsignedIntQ UInt_>
    class IntegerKey
    {
    public:
        
        using UInt    = UInt_;
        using Byte_T  = UInt8;
        using Class_T = IntegerKey;
        
    private:
        
        UInt x = 0;
        
    public:

        IntegerKey() = default;
        ~IntegerKey() = default;
        
        static constexpr Size_T ByteCount()
        {
            return sizeof(UInt);
        }
        
        static constexpr std::endian Endianness()
        {
            return std::endian::native;
        }
        
        constexpr UInt Underlying() const
        {
            return x;
        }
        
//        Byte_T * data()
//        {
//            return static_cast<Byte_T *>(&x);
//        }
//        
//        const Byte_T * data() const
//        {
//            return static_cast<Byte_T *>(&x);
//        }
//        
//        template<IntQ I>
//        Byte_T & operator[]( const I i )
//        {
//            return data()[i];
//        }
//        
//        template<IntQ I>
//        const Byte_T & operator[]( const I i ) const
//        {
//            return data()[i];
//        }

        
        friend std::strong_ordering operator<=>( const IntegerKey & a, const IntegerKey & b )
        {
            return a.x <=> b.x;
        }
        
        friend bool operator==( const IntegerKey & a, const IntegerKey & b )
        {
            return a.x ==  b.x;
        }
        
        friend constexpr Size_T SignificantByteCount( const IntegerKey & a )
        {
            return Tools::SignificantByteCount(a.x);
        }
        
        friend Size_T DeltaByteCount( const IntegerKey & a, const IntegerKey & b )
        {
            return DeltaByteCount(a.x,b.x);
        }
        
        
        template<
            std::endian a_endian,
            bool keep_high_bytesQ = false,
            IntQ a_T, IntQ ExtInt
        >
        void ReadBytes( cptr<a_T> a, const ExtInt m )
        {
            static_assert((a_endian == std::endian::big) || (a_endian == std::endian::little), "");
            
            // TODO: Optimize for m that is compile-time known?
            
            if constexpr ( a_endian == std::endian::big )
            {
                FromBigEndian<VarSize,keep_high_bytesQ>( a, x, m );
            }
            else // if constexpr ( a_endian == std::endian::little )
            {
                FromLittleEndian<VarSize,keep_high_bytesQ>( a, x, m );
            }
        }
        
        template<
            std::endian a_endian,
            IntQ a_T, IntQ ExtInt
        >
        void WriteBytes( mptr<a_T> a, const ExtInt m ) const
        {
            static_assert((a_endian == std::endian::big) || (a_endian == std::endian::little), "");
            
            if constexpr ( a_endian == std::endian::big )
            {
                ToBigEndian<VarSize>( x, a, m );
            }
            else // if constexpr ( a_endian == std::endian::little )
            {
                ToLittleEndian<VarSize>( x, a, m );
            }
        }
        
//        friend std::string ToString( cref<IntegerKey> key )
//        {
//            return ToString(key.x);
//        }
        
        friend std::string ToString( cref<IntegerKey> key )
        {
            return ToString(key.x);
        }
        
        using Msgr = Tools::Messenger<Class_T>;
        
        template<typename A>
        static consteval auto MethodName( const A & tag )
        {
            return Msgr::MethodName(tag);
        }
        
        static consteval auto ClassName()
        {
            return ct_string("IntegerKey<") + TypeName<UInt> + ">";
        }
        
    }; // class IntegerKey
    
} // namespace Knoodle

namespace Tools
{
    template<UnsignedIntQ UInt>
    struct ToChars<Knoodle::IntegerKey<UInt>>
    {
        static constexpr bool implementedQ = true;
        
//        static constexpr Size_T char_count = ToChars<UInt>::char_count;
//        
//        ToCharResult operator()( char * begin, char * end, const Knoodle::IntegerKey<UInt> & key ) const
//        {
//            return ToChars<UInt>()( begin, end, key.Underlying() );
//        }
        
        static constexpr Size_T char_count = sizeof(UInt);
        
        ToCharResult operator()( char * begin, char * end, const Knoodle::IntegerKey<UInt> & key ) const
        {
            if( begin + char_count > end )
            {
                return {.ptr = begin, .failedQ = true};
            }
            
            // Using network order
            key.template WriteBytes<std::endian::big>(begin,char_count);
            
            return {.ptr = begin + char_count, .failedQ = false};
        }
    };
    
    template<UnsignedIntQ UInt>
    struct FromChars<Knoodle::IntegerKey<UInt>>
    {
        static constexpr bool implementedQ = true;
  
//        FromCharResult operator()( char * begin, char * end, const Knoodle::IntegerKey<UInt> & key ) const
//        {
//            return FromChars<UInt>()( begin, end, key.Underlying() );
//        }
        
        FromCharResult operator()( const char * const begin, const char * const end, Knoodle::IntegerKey<UInt> & key ) const
        {
            constexpr Size_T char_count = sizeof(UInt);
            
            if( begin + char_count > end )
            {
                return {.ptr = begin, .failedQ = true};
            }
            
            // Using network order
            key.template ReadBytes<std::endian::big>(begin,char_count);
            
            return {.ptr = begin + char_count, .failedQ = false};
        }
    };

    template<UnsignedIntQ UInt>
    struct Hash<Knoodle::IntegerKey<UInt>>
    {
        using is_avalanching = std::true_type; // instruct Boost.Unordered to not use post-mixing
        
        inline std::size_t operator()( cref<Knoodle::IntegerKey<UInt>> key ) const
        {
            return Tools::Hash<UInt>()( key.Underlying() );
        }
    };
    
} // namespace Tools
