#pragma once

namespace Knoodle
{
    /*!@brief A type storing `n_` bytes with comparison function corresponding to `std::memcmp`, i.e., lexicographical ordering with
     */
    template<Size_T n_, std::endian endian_ = std::endian::big>
    class ByteSequence
    {
    public:
        static_assert(n_ > Size_T{0}, "");
        static_assert((endian_ == std::endian::big) || (endian_ == std::endian::little), "");
        
        static constexpr Size_T n   = n_;
        static constexpr Size_T n_1 = n - Size_T{1};
        
        static constexpr std::endian endian = endian_;
        
        using Byte_T  = UInt8;
        using Class_T = ByteSequence;
        
    private:
        
        std::array<Byte_T,n> byte_seq = {};
        
    public:
        
        ByteSequence() = default;
        ~ByteSequence() = default;
        
        static constexpr Size_T ByteCount()
        {
            return n;
        }
        
        Byte_T * data()
        {
            return &byte_seq[Size_T(0)];
        }
        
        const Byte_T * data() const
        {
            return &byte_seq[Size_T(0)];
        }
        
        template<IntQ I>
        Byte_T & operator[]( const I i )
        {
            return data()[i];
        }
        
        template<IntQ I>
        const Byte_T & operator[]( const I i ) const
        {
            return data()[i];
        }
        
        constexpr friend std::strong_ordering operator<=>( cref<ByteSequence> a, cref<ByteSequence> b )
        {
            if constexpr ( endian == std::endian::big )
            {
                return std::memcmp( a.data(), b.data() );
            }
            else // if constexpr ( endian == std::endian::little )
            {
                for( Size_T i = n; i --> 0; )
                {
                    if( a[i] < b[i] ) { return std::strong_ordering::less; }
                    if( a[i] > b[i] ) { return std::strong_ordering::greater; }
                }
                
                return std::strong_ordering::equal;
            }
        }
        
        constexpr friend Size_T DeltaByteCount( cref<ByteSequence> a, cref<ByteSequence> b )
        {
            if constexpr ( endian == std::endian::big )
            {
                for( Size_T ptr = 0; ptr < n; ++ptr )
                {
                    if( a[ptr] != b[ptr] ) { return n - ptr; }
                }
                return 0;
            }
            else // if constexpr ( endian == std::endian::little )
            {
                for( Size_T ptr = n; ptr --> Size_T{0}; )
                {
                    if( a[ptr] != b[ptr] ) { return ptr + Size_T{1}; }
                }
                return 0;
            }
        }
        
        
        template<
        std::endian a_endian,
        bool keep_high_bytesQ = false,
        IntQ a_T, IntQ ExtInt>
        void Read( cptr<a_T> a, const ExtInt m )
        {
            static_assert((a_endian == std::endian::big) || (a_endian == std::endian::little), "");
            
            // TODO: Optimize for m that is compile-time known?
            
            const Size_T m_ = static_cast<Size_T>(m);
            
            if constexpr ( endian == std::endian::big )
            {
                if constexpr ( !keep_high_bytesQ )
                {
                    zerofy_buffer( &byte_seq[Size_T(0)], n - m_ );
                }
                
                if constexpr ( a_endian == std::endian::big )
                {
                    copy_buffer( a, &byte_seq[n - m_], m_ );
                }
                else // if constexpr ( a_endian == std::endian::little )
                {
                    for( Size_T i = 0; i < m_; ++i )
                    {
                        byte_seq[n_1 - i] = static_cast<Byte_T>(a[i]);
                    }
                }
            }
            else // if constexpr ( endian == std::endian::little )
            {
                if constexpr ( !keep_high_bytesQ )
                {
                    zerofy_buffer( &byte_seq[m_], n - m_ );
                }
                
                if constexpr ( a_endian == std::endian::big )
                {
                    for( Size_T i = 0; i < m_; ++i )
                    {
                        byte_seq[m_ - Size_T(1) - i] = static_cast<Byte_T>(a[i]);
                    }
                }
                else // if constexpr ( a_endian == std::endian::little )
                {
                    copy_buffer( a, &byte_seq[Size_T(0)], m_ );
                }
            }
        }
        
        template<
        std::endian a_endian,
        IntQ a_T, IntQ ExtInt>
        void Write( cptr<a_T> a, const ExtInt m ) const
        {
            static_assert((a_endian == std::endian::big) || (a_endian == std::endian::little), "");
            
            // TODO: Optimize for m that is compile-time known?
            
            const Size_T m_ = ToSize_T(m);
            
            if constexpr ( endian == std::endian::big )
            {
                if constexpr ( a_endian == std::endian::big )
                {
                    copy_buffer( &byte_seq[n - m_], a, m_ );
                }
                else // if constexpr ( a_endian == std::endian::little )
                {
                    for( Size_T i = 0; i < m_; ++i )
                    {
                        a[i] = static_cast<a_T>(byte_seq[n_1 - i]);
                    }
                }
            }
            else // if constexpr ( endian == std::endian::little )
            {
                if constexpr ( a_endian == std::endian::big )
                {
                    for( Size_T i = 0; i < m_; ++i )
                    {
                        a[i] = static_cast<a_T>(byte_seq[m - Size_T(1) - i]);
                    }
                }
                else // if constexpr ( a_endian == std::endian::little )
                {
                    copy_buffer( &byte_seq[Size_T(0)], a, m_ );
                }
            }
        }
        
        friend std::string ToString( cref<ByteSequence> b )
        {
            if constexpr ( endian == std::endian::big )
            {
                return OutString::FromMisc( "BigEndian", b.byte_seq );
            }
            else // if constexpr ( endian == std::endian::little )
            {
                return OutString::FromMisc( "LittleEndian", b.byte_seq );
            }
        }
        
        
        using Msgr = Tools::Messenger<Class_T>;
        
        template<typename A>
        static auto MethodName( const A & tag )
        {
            return Msgr::MethodName(tag);
        }
        
        static auto ClassName()
        {
            if constexpr ( endian == std::endian::big )
            {
                return std::string("BigEndian<") + ToString(n) + ">";
            }
            else // if constexpr ( endian == std::endian::little )
            {
                return std::string("LittleEndian<") + ToString(n) + ">";
            }
        }
        
    }; // class ByteSequence
    
} // namespace Knoodle
