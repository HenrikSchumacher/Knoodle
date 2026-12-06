#pragma once

namespace Knoodle
{
    // TODO: Klut should not have any write routines that may alter its database; otherwise, the user might accidentally invalidate everything. Hence, Klutter must call directly into Klut::Lut_T and Klut::NameList_T.
    
    
    /*!@brief A class to hold a prime knot table.*/
    
    template<bool chirality_compressQ_ = true>
    class Klut2 final
    {
    public:

        using Class_T = Klut2;
        
        static constexpr bool chirality_compressQ = chirality_compressQ_;
        
        // We have one byte per crossing.
        // We need to store a number in [0,...,n[ per crossing.
        // And we need two extra bits for over/under and left/right-handed.
        using CodeInt = UInt8;
        
        static constexpr Size_T max_crossing_count = 16;
        
        
        // There are 1388705 knots with 16 crossings.
        // So, an UInt32 should suffice for enumerating them.
        
        /*!@brief An integral type to store IDs for all knot classes in the lookup table.*/
//        using Id_T = UInt32;
        using Id_T = Size_T;    // TODO: Find optimal type for this!
        
        
        /*!@brief Integral type for indexing. Must be large enough to address all bytes in LookupTree.*/
//        using Int    = UInt32;
        using Int = Size_T;    // TODO: Find optimal type for this!
        
        static constexpr Size_T block_size = 32;
        
        /*!@brief The ID signaling that a MacLeod code could not be found in the lookup table.*/
        static constexpr Id_T not_found = std::numeric_limits<Id_T>::max();
        /*!@brief The ID signaling that an error occured during lookup.*/
        static constexpr Id_T error     = not_found - Id_T(1);
        /*!@brief The ID signaling that the input was invalid.*/
        static constexpr Id_T invalid   = not_found - Id_T(2);
        
        // Ordering according to _reverse_ MacLeod code leads to better compression that forward ordering.
        static constexpr std::endian external_endian = std::endian::little;
        
        /*!@brief The type for the keys in the lookup table. It is a compressed encoding of a MacLeod code.*/
//        using Key_T       = ByteSequence<max_crossing_count>; // keys have length of 16 bytes
        using Key_T       = IntegerKey<UInt128>; // keys have length of 16 bytes
//        using Hash_T      = Tools::Hash<Key_T>;
//        using KeySet_T    = SetContainer<Key_T,Hash_T>;
        using Lut_T       = LookupTree<Key_T,Id_T,Int,external_endian>;
        using Flag_T      = Lut_T::ErrorFlag_T;
        using NameList_T  = StringList<Id_T>;
        using Path_T      = std::filesystem::path;

        /*!@brief A key reserved for an invalid key.*/
        static constexpr Key_T InvalidKey = Key_T{};
        
#include "Klut2/Subtable.hpp"
        
    private:
        
        Path_T data_directory;
        
        std::vector<Subtable> subtables {1};
        
        Tensor1<CodeInt,Size_T> s_mac_leod_buffer { max_crossing_count };
        
    public:
        
        Klut2() = default;
        
        /*!@brief Initialize from path `data_directory_` and maximal number of crossings `crossing_count`. The tables are lazy-loaded.
         *
         * The tables can be a bit big; so we hesitate to load them already by the constructor. Instead, we do lazy-loading: a subtable is loaded only the first time it is needed.  In principle, this allows one to inspect the files for the subtables through the class's interface (e.g., find out their file sizes) and take appropriate measures.
         *
         * @param data_directory_ A path to a directory containing files with names of the form `Klut_Keys_??.bin` and `Klut_Values_??.bin`. These files hold the relevant information of the lookup tables and thei content will be loaded.
         *
         * @param crossing_count Provide tables for prime knots of up to this many crossings (if the corresponding files exist).
         */
        Klut2(
            cref<Path_T> data_directory_,
            Size_T crossing_count = max_crossing_count // build up to this number of crossings.
        )
        :   data_directory (data_directory_)
        {
            // TODO: Check size of max_crossing_count!
            
            Size_T c_count = std::min(max_crossing_count,crossing_count);
            
            subtables = std::vector<Subtable>( c_count + Size_T{1});

            for( Size_T c = 3; c <= c_count; ++c )
            {
                subtables[c] = Subtable(c, TableFile(c), KnotNameFile(c));
            }
        }
        
        /*!@brief Return the maximal number of crossings for which a table exists in this data structure.*/
        Size_T CrossingCount() const
        {
            return subtables.size() - Size_T{1};
        }
        
        [[deprecated("We removed lazy loading as it was a footgun. This function is a dummy now and only there for backward compatibility.")]]
        void RequireSubtables() {}
        
        [[deprecated("We removed lazy loading as it was a footgun. This function is a dummy now and only there for backward compatibility.")]]
        void LoadSubtables() {}
        
    public:

        const Path_T & Path()
        {
            return data_directory;
        }
        
        static Path_T TableFile( cref<Path_T> dir, Size_T crossing_count )
        {
            return dir / ("Klut_Table_" + StringWithLeadingZeroes(crossing_count,Size_T{2}) + ".txt");
        }
        
        /*!@brief Return the path to the file that contains the table for all prime knots of exactly `crossing_count` crossings.*/
        Path_T TableFile( Size_T crossing_count ) const
        {
            return TableFile(data_directory,crossing_count);
        }

        static Path_T KnotNameFile( cref<Path_T> dir, Size_T crossing_count )
        {
            return dir / ("Klut_KnotNames_" + StringWithLeadingZeroes(crossing_count,Size_T{2}) + ".txt");
        }
        
        /*!@brief Return the path to the file that contains the names for all prime knots of exactly `crossing_count` crossings.*/
        Path_T KnotNameFile( Size_T crossing_count ) const
        {
            return KnotNameFile(data_directory,crossing_count);
        }
        
        const Subtable & operator[]( Size_T i ) const
        {
            return subtables[i];
        }

        Size_T KeyCount() const
        {
            Size_T result = 0;
            
            for( const auto & subtable : subtables )
            {
                result += subtable.KeyCount();
            }
            
            return result;
        }
        
        Size_T KnotTypeCount() const
        {
            Size_T result = 0;
            
            for( const auto & subtable : subtables )
            {
                result += subtable.KnotTypeCount();
            }
            
            return result;
        }
        
        Size_T AllocatedByteCount() const
        {
            Size_T result = 0;
            
            for( const auto & subtable : subtables )
            {
                result += subtable.AllocatedByteCount();
            }
            
            return result;
        }
        
    public:
        
#include "Klut2/Key.hpp"
#include "Klut2/FindId.hpp"
#include "Klut2/FindName.hpp"
        
// Should be deligated to Subtable classes.
//#include "Klut2/Export.hpp"
        
    public:
        
        using Msgr = Tools::Messenger<Class_T>;
                
        template<typename A>
        static consteval auto MethodName( const A & tag )
        {
            return Msgr::MethodName(tag);
        }
        
        static consteval auto ClassName()
        {
            return ct_string("Klut2<") + to_ct_string(chirality_compressQ) + ">";
        }
        
    }; // class Klut2
    
} // namespace Knoodle


