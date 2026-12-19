public:

struct Subklutter
{
    using Class_T = Subklutter;
    
    Lut_T identified_lut;
    AssociativeContainer<Key_T, SubbucketIdx_T> unidentified_lut;
//    AssociativeContainer<Id_T,KeySet_T> identified_buckets;
    std::vector<Bucket> buckets;
    std::vector<Key_T> stack;
    
    // I am not so happy having pointer here that is not hidden; preferably, this would be a reference to be set by the constructor. Alas, at the time the constructor is called, the list of knot symbols is not yet loaded and the final pointer is unknown.
    // So, this is brittle, but Subklutter is not supposed to be used outside Klutter, so it might be okay.
    const KnotSymbol_T * symbols = nullptr;
    const KnotSymbolLut_T * symbol_lut = nullptr;
    
    Int  crossing_count = 0;
    Inv_T inv;
    
public:
    
    using Msgr = Tools::Messenger<Class_T>;

    template<typename A>
    static consteval auto MethodName( const A & tag )
    {
        return Msgr::MethodName(tag);
    }
    
    static consteval auto ClassName()
    {
        return ct_string("Subklutter<") + TypeName<Int> + ">";
    }
    
    
public:
    
    Subklutter() = delete;
    
    Subklutter( const Int crossing_count_, const Inv_T inv_ )
    :   crossing_count { crossing_count_ }
    ,   inv            { inv_            }
    {}
    
    ~Subklutter() = default;
    
    
#include "Subklutter/Identified.hpp"
#include "Subklutter/Unidentified.hpp"
#include "Subklutter/GenerateUnidentified.hpp"
    
    friend std::string ToString( const Subklutter & subklutter )
    {
        OutString s;
        
        s << "invariant = " << subklutter.inv << "\n";
        
        for( Size_T bucket_idx = 0; bucket_idx < subklutter.buckets.size(); ++bucket_idx )
        {
            s << "  bucket_idx = " << bucket_idx << "\n";
            
            for( Chiral::Group g : Chiral::GroupElements )
            {
                s << "    g = " << g << "\n";
                
                for( const Key_T & key : subklutter.buckets[bucket_idx][g] )
                {
                    s << "      " << Klut_T::KeyString(key) << "\n";
                }
            }
        }

        return s;
    }
    
}; // struct Subklutter
