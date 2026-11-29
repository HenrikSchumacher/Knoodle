#pragma once

namespace Knoodle
{
    /*!@brief A type storing `n_` bytes with comparison function corresponding to `std::memcmp`, i.e., lexicographical ordering with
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

        
        constexpr friend std::strong_ordering operator<=>( cref<IntegerKey> a, cref<IntegerKey> b )
        {
            return a.x <=> b.x;
        }
        
        constexpr friend Size_T DeltaByteCount( cref<IntegerKey> a, cref<IntegerKey> b )
        {
            return DeltaByteCount(a.x,b.x);
        }
        
        
        template<
            std::endian a_endian,
            bool keep_high_bytesQ = false,
            IntQ a_T, IntQ ExtInt
        >
        void Read( cptr<a_T> a, const ExtInt m )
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
        void Write( cptr<a_T> a, const ExtInt m ) const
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
            return ct_string("IntegeKey<") + TypeName<UInt> + ">";
        }
        
    }; // class IntegerKey
}
