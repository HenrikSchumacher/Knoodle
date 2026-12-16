#pragma once

namespace Knoodle
{
    /*!@brief Name space for things related to chirality transformations. */
    namespace Chiral
    {
        /*!@brief The group of chiral transformations on links. */
        enum class Group : UInt8
        {
            e  = (1 << 0), /**< Identity element. */
            m  = (1 << 1), /**< Mirror reflection in ambient space. */
            r  = (1 << 2), /**< Reversal of internal orientation of the link. */
            mr = (1 << 3)  /**< Combined mirror reflection and reversal. */
        };
        
        constexpr Group Transform( Group g, Group h )
        {
            switch( g )
            {
                case Group::e: return h;
                case Group::m:
                {
                    UInt8 a = ToUnderlying(h);
                    return Group(
                        (get_bit(a,0)<<1) | (get_bit(a,1)<<0) | (get_bit(a,2)<<3) | (get_bit(a,3)<<2)
                    );
                }
                case Group::r:
                {
                    UInt8 a = ToUnderlying(h);
                    return Group(
                        (get_bit(a,0)<<2) | (get_bit(a,1)<<3) | (get_bit(a,2)<<0) | (get_bit(a,3)<<1)
                    );
                }
                case Group::mr:
                {
                    UInt8 a = ToUnderlying(h);
                    return Group(
                        (get_bit(a,0)<<3) | (get_bit(a,1)<<2) | (get_bit(a,2)<<1) | (get_bit(a,3)<<0)
                    );
                }
            }
        }
        
        constexpr Group Transform( Group g, bool mirrorQ, bool reverseQ )
        {
            if( mirrorQ )
            {
                if( reverseQ )
                {
                    return Transform(g,Group::mr);
                }
                else
                {
                    return Transform(g,Group::m);
                }
            }
            else
            {
                if( reverseQ )
                {
                    return Transform(g,Group::r);
                }
                else
                {
                    return g;
                }
            }
        }
        
        // Syntax sugar.
        
        constexpr Group operator*( Group g, Group h )
        {
            return Transform(g,h);
        }
        
        constexpr Group operator/( Group g, Group h )
        {
            // Every element in the group is an involution, so division equals multiplication.
            return Transform(g,h);
        }
        
    } // namespace Chiral


} // namespace Knoodle

namespace Tools
{
    // FromChars and ToChars have to live in namespace Tools
    
    template<>struct FromChars<Knoodle::Chiral::Group>
    {
        static constexpr bool implementedQ = true;
        
        FromCharResult operator()( const char * const begin, const char * const end, Knoodle::Chiral::Group & g ) const
        {
            using Group = Knoodle::Chiral::Group;

            if( begin == end ) { return { .ptr = begin, .failedQ = true}; }
            
            char c = begin[0];
            
            if( c == 'e' )
            {
                g = Group::e;
                return { .ptr = &begin[1], .failedQ = false};
            }
            
            if( c == 'r' )
            {
                g = Group::r;
                return { .ptr = &begin[1], .failedQ = false};
            }
            
            if( c == 'm' )
            {
                if( (&begin[1] < end) && (begin[1] == 'r') )
                {
                    g = Group::mr;
                    return { .ptr = &begin[2], .failedQ = false};
                }
                
                g = Group::m;
                return { .ptr = &begin[1], .failedQ = false};
            }
            
            return { .ptr = begin, .failedQ = true};
        }
    };
    
    
    template<> struct ToChars<Knoodle::Chiral::Group>
    {
        static constexpr bool implementedQ = true;
        
        // digits10 is the number of actual decimal digits _rounded down_.
        static constexpr Size_T char_count = 2;

        ToCharResult operator()( char * begin, char * end, const Knoodle::Chiral::Group & g ) const
        {
            using Group = Knoodle::Chiral::Group;
            
            if( begin >= end )  return { .ptr = begin, .failedQ = true};
            
            switch(g)
            {
                case Group::e:
                {
                    begin[0] = 'e';
                    return { .ptr = &begin[1], .failedQ = false};
                }
                case Group::m:
                {
                    begin[0] = 'm';
                    return { .ptr = &begin[1], .failedQ = false};
                }
                case Group::r:
                {
                    begin[0] = 'r';
                    return { .ptr = &begin[1], .failedQ = false};
                }
                case Group::mr:
                {
                    if( &begin[1] >= end )  return { .ptr = begin, .failedQ = true};
                    begin[0] = 'm';
                    begin[1] = 'r';
                    return { .ptr = &begin[2], .failedQ = false};
                }
                default:
                {
                    return { .ptr = begin, .failedQ = true};
                }
            }
        }
    };
    
    std::string ToString( cref<Knoodle::Chiral::Group> g )
    {
        return OutString::FromMisc(g);
    }
    
} // namespace Tools
