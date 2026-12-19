#pragma once

namespace Knoodle
{
    template<IntQ Id_T_ = UInt32>
    struct KnotSymbol
    {
        using Id_T = Id_T_;
        using C_T  = UInt8;
        
        using Group_T = Chiral::Group;
        using Coset_T = Chiral::Coset;
        
        // We probably do not want to address knots with more than 254 crossings.
        // So c = 255 stands for "Unidentified".
        
        // The storage order seems weird, but since Id_T is usually a type with 4-8 bytes, and because the others are single-bytes, it is better to put Id_T in front for alignment reasons.
        // This way, if ID_T is a word, the whole thing fits into a double word.
        // If once puts the UInt8 in front, then this would not work.
        Id_T    id     = Scalar::Max<Id_T>;
        C_T     c      = 255;
        bool    altQ   = false;
        Coset_T coset  = Chiral::Coset::e;
        
        KnotSymbol() = default;
        
        KnotSymbol( C_T c_, Id_T id_, bool altQ_, Coset_T coset_ )
        :   id    { id_ }
        ,   c     { c_ }
        ,   altQ  { altQ_ }
        ,   coset { coset_ }
        {}
        
        friend bool operator==( cref<KnotSymbol> K, cref<KnotSymbol> L )
        {
            return (K.id == L.id) && (K.c == L.c) && (K.altQ == L.altQ) && (K.coset == L.coset);
        }

        static KnotSymbol Unknot()
        {
            return KnotSymbol{0, 1, true, Coset_T::e_m_r_mr};
        }
        
        static KnotSymbol Unknown()
        {
            return KnotSymbol{255, Scalar::Max<Id_T>,true, Coset_T::e};
        }
        
        static KnotSymbol Invalid()
        {
            return KnotSymbol{255, Scalar::Max<Id_T>, false, Coset_T::e};
        }
        
        friend std::string ToString( cref<KnotSymbol> k )
        {
            return OutString::FromMisc(k);
        }
        
    }; // KnotSymbol
    
    
    namespace Chiral
    {
        /*!@brief Return the knot symbol obtained by applying the chirality transform `g` to the knot symbol `k`. */
        template<IntQ Id_T>
        constexpr KnotSymbol<Id_T> Transform( cref<KnotSymbol<Id_T>> k, Group g  )
        {
            return KnotSymbol<Id_T>{ k.c, k.id, k.altQ, Transform(k.coset,g) };
        }
        
        /*!@brief Return the knot symbol obtained by applying the chirality transform `g` to the knot symbol `k`. */
        template<IntQ Id_T>
        constexpr KnotSymbol<Id_T> Transform( cref<KnotSymbol<Id_T>> k, bool mirrorQ, bool reverseQ )
        {
            return KnotSymbol<Id_T>{ k.c, k.id, k.altQ, Transform(k.coset,mirrorQ,reverseQ) };
        }
        
        template<IntQ Id_T>
        constexpr KnotSymbol<Id_T> operator*( cref<KnotSymbol<Id_T>> k, Group g )
        {
            return Transform(k,g);
        }
        
        template<IntQ Id_T>
        constexpr KnotSymbol<Id_T> operator/( cref<KnotSymbol<Id_T>> k, Group g )
        {
            return Transform(k,g);
        }
        
        template<IntQ Id_T>
        constexpr KnotSymbol<Id_T> operator*( Chiral::Group g, cref<KnotSymbol<Id_T>> k )
        {
            return Transform(k,g);
        }
        
    } // namespace Chiral
    
} // namespace Knoodle


namespace Tools
{
    // FromChars has to live in namespace Tools
    
    template<IntQ Id_T>
    struct FromChars<Knoodle::KnotSymbol<Id_T>>
    {
        static constexpr bool implementedQ = true;
        
        FromCharResult operator()(
            const char * const begin, const char * const end, Knoodle::KnotSymbol<Id_T> & k
        ) const
        {
            
            using KnotSymbol_T = Knoodle::KnotSymbol<Id_T>;
            using Coset_T      = KnotSymbol_T::Coset_T;
            
            FromCharResult fail = { .ptr = begin, .failedQ = true };
            
            const char * ptr = begin;
            
            auto skipChar = [&ptr,end]( const char c )
            {
                return ( (ptr >= end) || (*(ptr++) != c) );
            };
            
            KnotSymbol_T k_;
            FromCharResult r;
            
            // Format is "K[c,id,altQ,\"coset\"]".
            // The \" and \" are mandatory to allow Mathematica to process it.
            
            if( skipChar('K') ) { return fail; }
            if( skipChar('[') ) { return fail; }
            
            r = FromChars<UInt8>()(ptr, end, k_.c);
            if( r.failedQ ) { return fail; }
            ptr = r.ptr;
            
            if( skipChar(',') ) { return fail; }
            
            r = FromChars<Id_T>()(ptr, end, k_.id);
            if( r.failedQ ) { return fail; }
            ptr = r.ptr;
            
            if( skipChar(',') ) { return fail; }
            
            r = FromChars<bool>()(ptr, end, k_.altQ);
            if( r.failedQ ) { return fail; }
            ptr = r.ptr;
            
            if( skipChar(',') ) { return fail; }
            if( skipChar('\"') ) { return fail; }
            
            r = FromChars<Coset_T>()(ptr, end, k_.coset);
            if( r.failedQ ) { return fail; }
            ptr = r.ptr;
            
            if( skipChar('\"') ) { return fail; }
            if( skipChar(']') ) { return fail; }
            
            k = k_;
            
            return { .ptr = ptr, .failedQ = false };
        }
    };
    
    
    template<IntQ Id_T> struct ToChars<Knoodle::KnotSymbol<Id_T>>
    {
        static constexpr bool implementedQ = true;
        
        // digits10 is the number of actual decimal digits _rounded down_.
        static constexpr Size_T char_count = 2;

        ToCharResult operator()(
            char * begin, char * end, const Knoodle::KnotSymbol<Id_T> & k
        ) const
        {
            using KnotSymbol_T = Knoodle::KnotSymbol<Id_T>;
            using Coset_T      = KnotSymbol_T::Coset_T;
            
            char * ptr = begin;
            
            ToCharResult fail { .ptr = begin, .failedQ = true};
            ToCharResult r;
            
            if( ptr >= end ) {  return fail; }
            *(ptr++) = 'K';
            
            if( ptr >= end ) {  return fail; }
            *(ptr++) = '[';
            
            r = ToChars<UInt8>()( ptr, end, k.c );
            if( r.failedQ ) { return fail; }
            ptr = r.ptr;
            
            if( ptr >= end ) {  return fail; }
            *(ptr++) = ',';
            
            r = ToChars<Id_T>()( ptr, end, k.id );
            if( r.failedQ ) { return fail; }
            ptr = r.ptr;
            
            if( ptr >= end ) {  return fail; }
            *(ptr++) = ',';
            
            r = ToChars<bool>()( ptr, end, k.altQ );
            if( r.failedQ ) { return fail; }
            ptr = r.ptr;
            
            if( ptr >= end ) {  return fail; }
            *(ptr++) = ',';
            
            if( ptr >= end ) {  return fail; }
            *(ptr++) = '\"';
            
            r = ToChars<Coset_T>()( ptr, end, k.coset );
            if( r.failedQ ) { return fail; }
            ptr = r.ptr;
            
            if( ptr >= end ) {  return fail; }
            *(ptr++) = '\"';
            
            if( ptr >= end ) {  return fail; }
            *(ptr++) = ']';
            
            return { .ptr = ptr, .failedQ = false};
        }
    };

    template<IntQ Id_T>
    struct Hash<Knoodle::KnotSymbol<Id_T>>
    {
        using is_avalanching [[maybe_unused]] = std::true_type; // instruct Boost.Unordered to not use post-mixing
        
        using Type_T = Knoodle::KnotSymbol<Id_T>;
        
        inline Size_T operator()(const Type_T & K ) const
        {
            static_assert(sizeof(decltype(K.c)) < Size_T{8},"");
            Size_T seed = 0;
            HashCombine(seed, K.id);
            Size_T val =   (static_cast<Size_T>(K.c) << CHAR_BIT)
                         | (static_cast<Size_T>(K.altQ) << 4)
                         |  static_cast<Size_T>(ToUnderlying(K.coset));
            HashCombine(seed, val);
            return seed;
        }
    };
    
} // namespace Tools
