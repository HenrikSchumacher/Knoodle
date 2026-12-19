#pragma once

namespace Knoodle
{
    /*!@brief Name space for things related to chirality transformations. */
    namespace Chiral
    {
        /*!@brief The cosets of the group of chiral transformations. */
        enum class Coset : UInt8
        {
            e        =   UInt8{1} << ToUnderlying(Group::e),
            m        =   UInt8{1} << ToUnderlying(Group::m),
            r        =   UInt8{1} << ToUnderlying(Group::r),
            mr       =   UInt8{1} << ToUnderlying(Group::mr),
            
            e_m      =   (UInt8{1} << ToUnderlying(Group::e))
                       | (UInt8{1} << ToUnderlying(Group::m)),
            e_r      =   (UInt8{1} << ToUnderlying(Group::e))
                       | (UInt8{1} << ToUnderlying(Group::r)),
            e_mr     =   (UInt8{1} << ToUnderlying(Group::e))
                       | (UInt8{1} << ToUnderlying(Group::mr)),
            
            m_r      =   (UInt8{1} << ToUnderlying(Group::m))
                       | (UInt8{1} << ToUnderlying(Group::r)),
            m_mr     =   (UInt8{1} << ToUnderlying(Group::m))
                       | (UInt8{1} << ToUnderlying(Group::mr)),
            r_mr     =   (UInt8{1} << ToUnderlying(Group::r))
                       | (UInt8{1} << ToUnderlying(Group::mr)),
            
            e_m_r_mr =   (UInt8{1} << ToUnderlying(Group::e))
                       | (UInt8{1} << ToUnderlying(Group::m))
                       | (UInt8{1} << ToUnderlying(Group::r))
                       | (UInt8{1} << ToUnderlying(Group::mr)),
            
            Invalid  = 0
        };
        
        constexpr std::array<Coset,11> Cosets = {
            Coset::e, Coset::m, Coset::r, Coset::mr, Coset::e_m, Coset::e_r, Coset::e_mr, Coset::m_r, Coset::m_mr, Coset::r_mr, Coset::e_m_r_mr
        };
        
        
        /*!@brief Return the coset obtained by applying the chirality transform `g` to the coset `c`. */
        constexpr Coset Transform( Coset c, Group g  )
        {
            UInt8 a = ToUnderlying(c);
            
            switch( g )
            {
                case Group::e  : return c;
                case Group::m  :
                {
                    return Coset(
                        (get_bit(a,0)<<1) | (get_bit(a,1)<<0) | (get_bit(a,2)<<3) | (get_bit(a,3)<<2)
                    );
                }
                case Group::r  :
                {
                    return Coset(
                        (get_bit(a,0)<<2) | (get_bit(a,1)<<3) | (get_bit(a,2)<<0) | (get_bit(a,3)<<1)
                    );
                }
                case Group::mr :
                {
                    return Coset(
                        (get_bit(a,0)<<3) | (get_bit(a,1)<<2) | (get_bit(a,2)<<1) | (get_bit(a,3)<<0)
                    );
                }
                default: return Coset::Invalid;
            }
        }
        
        /*!@brief Return the coset obtained by applying the chirality transform defined by `mirrorQ` and `reverseQ` to the coset `c`. */
        constexpr Coset Transform( Coset c, bool mirrorQ, bool reverseQ )
        {
            return Transform(c, ToGroup(mirrorQ,reverseQ));
        }
        
        // Syntax sugar.
        
        constexpr Coset operator*( Group g, Coset c )
        {
            // The group is abelian, so left and right translation are the same.
            return Transform(c,g);
        }
        
        constexpr Coset operator*( Coset c, Group g )
        {
            // The group is abelian, so left and right translation are the same.
            return Transform(c,g);
        }
        
        constexpr Coset operator/( Coset c, Group g )
        {
            // Every element in the group is an involution, so division equals multiplication.
            return Transform(c,g);
        }
        
        
    } // namespace Chiral
    
    /*!@brief A rudimentary routine to extract a coset for a string. For large scale input better use `FromChars<Chiral::Coset>()::opertaor()`.*/
    constexpr Chiral::Coset StringToCoset( std::string_view s )
    {
        using Chiral::Coset;
        
        switch (s.size())
        {
            case 1:
            {
                if(s == "e")
                {
                    return Coset::e;
                }
                else if(s == "m")
                {
                    return Coset::m;
                }
                else if(s == "r")
                {
                    return Coset::r;
                }
                else
                {
                    return Coset::Invalid;
                }
            }
            case 2:
            {
                if(s == "mr")
                {
                    return Coset::mr;
                }
                else
                {
                    return Coset::Invalid;
                }
            }
            case 3:
            {
                if(s == "e/m")
                {
                    return Coset::e_m;
                }
                else if(s == "e/r")
                {
                    return Coset::e_r;
                }
                else if(s == "m/r")
                {
                    return Coset::m_r;
                }
                else
                {
                    return Coset::Invalid;
                }
            }
            case 4:
            {
                if(s == "e/mr")
                {
                    return Coset::e_mr;
                }
                else if(s == "m/mr")
                {
                    return Coset::m_mr;
                }
                else if(s == "r/mr")
                {
                    return Coset::r_mr;
                }
                else
                {
                    return Coset::Invalid;
                }
            }
            default:
            {
                if( s == "e/m/r/mr" )
                {
                    return Coset::e_m_r_mr;
                }
                else
                {
                    return Coset::Invalid;
                }
            }
        }
    }
    
    
    
} // namespace Knoodle


namespace Tools
{
    /*!@brief A rudimentary routine to convert a coset for to std::string. For large scale export better use `ToChars<Chiral::Coset>()::operator()`.*/
    std::string ToString( Knoodle::Chiral::Coset type )
    {
        using Knoodle::Chiral::Coset;
        
        switch(type)
        {
            case Coset::e        : return "e";
            case Coset::m        : return "m";
            case Coset::r        : return "r";
            case Coset::mr       : return "mr";
                
            case Coset::e_m      : return "e/m";
            case Coset::e_r      : return "e/r";
            case Coset::e_mr     : return "e/mr";
                
            case Coset::m_r      : return "m/r";
            case Coset::m_mr     : return "m/mr";
            case Coset::r_mr     : return "r/mr";
                
            case Coset::e_m_r_mr : return "e/m/r/mr";
                
            default: return "Invalid";
        }
    }
    
    // to_ct_string better lives in namespace Tools or it will confuse ADL
    
    constexpr auto to_ct_string( Knoodle::Chiral::Coset coset )
    {
        using Coset = Knoodle::Chiral::Coset;
        
        switch(coset)
        {
            case Coset::e        : return ct_string("e\0\0\0\0\0\0\0");
            case Coset::m        : return ct_string("m\0\0\0\0\0\0\0");
            case Coset::r        : return ct_string("r\0\0\0\0\0\0\0");
            case Coset::mr       : return ct_string("mr\0\0\0\0\0\0");
                
            case Coset::e_m      : return ct_string("e/m\0\0\0\0\0");
            case Coset::e_r      : return ct_string("e/r\0\0\0\0\0");
            case Coset::e_mr     : return ct_string("e/mr\0\0\0\0");
                
            case Coset::m_r      : return ct_string("m/r\0\0\0\0\0");
            case Coset::m_mr     : return ct_string("m/mr\0\0\0\0");
            case Coset::r_mr     : return ct_string("r/mr\0\0\0\0");
                
            case Coset::e_m_r_mr : return ct_string("e/m/r/mr");
                
            default: return ct_string("Invalid\0");
        }
    }
    
    // FromChars has to live in namespace Tools
    
    template<>struct FromChars<Knoodle::Chiral::Coset>
    {
        static constexpr bool implementedQ = true;
        
        FromCharResult operator()(
            const char * const begin, const char * const end, Knoodle::Chiral::Coset & coset
        ) const
        {
            using Coset = Knoodle::Chiral::Coset;
            using Group = Knoodle::Chiral::Group;
            
            FromCharResult fail = { .ptr = begin, .failedQ = true };
            
            const char * ptr = begin;
            
            FromCharResult r;
            FromChars<Group> from_chars;
            Group g;
            
            int iter = 0;
            
            // A coset must start with a group element; otherwise it is ill-formed.
            r = from_chars(ptr, end, g);
            if( r.failedQ ) { return fail; }
            ptr = r.ptr;
            UInt8 mask = static_cast<UInt8>(UInt8{1} << ToUnderlying(g));
            UInt8 coset_ = mask;
            
//            print("iter = ", iter, "; coset = ", ToString(Coset(coset_)) );
            
            while( ptr < end )
            {
                // There must not be more than 4 group elements in a coset.
                if( iter > 3 ) { return fail; }
                
                // The character '/' indicates that there must be at least one more element in the sequence.
                if( *ptr != '/' )
                {
                    break;
                }
                
                // After character '/', there must be a well-formed group element.
                ++ptr;
                r = from_chars(ptr, end, g);
                if( r.failedQ ) { return fail; }
                ptr = r.ptr;
                
                // If a group element appears twice in the coset sequence, then we consider the sequence as ill-formed.
                
                mask = static_cast<UInt8>(UInt8{1} << ToUnderlying(g));
                if( coset_ & mask ) { return fail; }
                coset_ |= mask;

                ++iter;
//                print("iter = ", iter, "; coset = ", ToString(Coset(coset_)) );
            }
            
            coset = Coset(coset_);
            
            return r;
        }
    };
    
    template<> struct ToChars<Knoodle::Chiral::Coset>
    {
        static constexpr bool implementedQ = true;
        
        // digits10 is the number of actual decimal digits _rounded down_.
        static constexpr Size_T char_count = 2;

        ToCharResult operator()(
            char * begin, char * end, const Knoodle::Chiral::Coset & coset
        ) const
        {
            using Group = Knoodle::Chiral::Group;
            
            char * ptr = begin;
            
            ToCharResult fail { .ptr = begin, .failedQ = true};
            
            ToChars<Group> to_chars;
            ToCharResult r;
            
            int iter = 0;
            
            UInt8 c = ToUnderlying(coset);
            
            if( c & static_cast<UInt8>(UInt8{1} << ToUnderlying(Group::e)) )
            {
                r = to_chars(ptr,end,Group::e);
                if( r.failedQ ) { return fail; }
                ptr = r.ptr;
                ++iter;
            }
            
            if( c & static_cast<UInt8>(UInt8{1} << ToUnderlying(Group::m)) )
            {
                if( iter > 0 )
                {
                    if( ptr >= end ) { return fail; }
                    ptr[0] = '/';
                    ++ptr;
                }
                
                r = to_chars(ptr,end,Group::m);
                if( r.failedQ ) { return fail; }
                ptr = r.ptr;
                ++iter;
            }
            
            if( c & static_cast<UInt8>(UInt8{1} << ToUnderlying(Group::r)) )
            {
                if( iter > 0 )
                {
                    if( ptr >= end ) { return fail; }
                    ptr[0] = '/';
                    ++ptr;
                }
                
                r = to_chars(ptr,end,Group::r);
                if( r.failedQ ) { return fail; }
                ptr = r.ptr;
                ++iter;
            }
            
            if( c & static_cast<UInt8>(UInt8{1} << ToUnderlying(Group::mr)) )
            {
                if( iter > 0 )
                {
                    if( ptr >= end ) { return fail; }
                    ptr[0] = '/';
                    ++ptr;
                }
                
                r = to_chars(ptr,end,Group::mr);
                if( r.failedQ ) { return fail; }
                ptr = r.ptr;
                ++iter;
            }
            
            return { .ptr = ptr, .failedQ = false};
        }
    };
    
    std::string ToString( cref<Knoodle::Chiral::Coset> c )
    {
        return OutString::FromMisc(c);
    }
    
} // namespace Tools

