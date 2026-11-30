#pragma  once

#include "IntegerByteSequenceConversion.hpp"
#include "ByteSequence.hpp"
#include "IntegerKey.hpp"

namespace Knoodle
{
    /*!@brief A static lookup tree, using blocked front coding or blacked coding coombined with a static perfect binary tre for lookup. Compatible `Key_T` are `ByteSequence` and `IntegerKey`.
     */
    
    template<typename Key_T_, typename Value_T_, IntQ Int_, std::endian external_endian_>
    class LookupTree final
    {
    public:
        
        using Key_T     = Key_T_;
        using Value_T   = Value_T_;
        using Int       = Int_;

        using Class_T   = LookupTree;
        using Tree_T    = PerfectBinaryTree<Int>;
        using Node_T    = Tree_T::Node_T;
        
        // Endianess of byte sequences used by the external world.
//        static constexpr std::endian external_endian = std::endian::big;
        static constexpr std::endian external_endian = external_endian_;
        // Endianess of byte sequences used by the internal routines.
        static constexpr std::endian internal_endian = Key_T::Endianness();
        
        using ByteSequence_T = ByteSequence<Key_T::ByteCount(),external_endian>;
        using Byte_T         = ByteSequence_T::Byte_T;
        
        struct FindResult_T
        {
            const Value_T & val;
            int             err = false;
            
            friend std::string ToString( const FindResult_T & r )
            {
                switch( r.err )
                {
                    case 0:  return Tools::ToString(r.val);
                    case 1:  return "NotLoaded";
                    case 2:  return "Failed";
                    case 3:  return "NotFound";
                    default: return "Failed due to unknown error.";
                }
            }
        };

        static constexpr Value_T DefaultValue = Value_T();
        
        static constexpr FindResult_T NotLoaded    = {DefaultValue,1};
        static constexpr FindResult_T Failed       = {DefaultValue,2};
        static constexpr FindResult_T NotFound     = {DefaultValue,3};
        static constexpr FindResult_T InvalidQuery = {DefaultValue,4};
        
        static constexpr Int default_block_size = 64;
        
    private:
        
        Int key_count   = 0;
//        Int key_size    = sizeof(Key_T);
        Int block_count = 0;
        Int block_size  = 0;
        Int full_block_count = 0;
        
        Tree_T T;

        Tensor1<Key_T,Int>   node_keys;
        Tensor1<Value_T,Int> values;
        Tensor1<Int    ,Int> block_ptr;
        Tensor1<Byte_T ,Int> buffer;
        
        Key_T invalid_key = Key_T{};
        Key_T first_key;
        Key_T last_key;
        
        bool loadedQ  = false;
        bool failedQ  = false;
        
    public:
        
        LookupTree() = default;
        
        ~LookupTree() = default;
        
        template<IntQ I_0, IntQ I_1>
        LookupTree( I_0 key_count_, I_1 max_block_size_ = default_block_size )
        {
            // TODO: Check error flag.
            (void)Reset( key_count_, max_block_size_ );
        }
        

        constexpr Int BlockBegin( Int b ) const
        {
            if( b < full_block_count )
            {
                return block_size * b;
            }
            else
            {
                return block_size * full_block_count + (block_size - Int{1}) * (b - full_block_count);
            }
        }
        
        constexpr Int ThisBlockSize( Int b ) const
        {
            if( b < full_block_count )
            {
                return block_size;
            }
            else
            {
                return static_cast<Int>(block_size - Int{1});
            }
        }
        
        bool LoadedQ() const
        {
            return loadedQ;
        }
        
        bool FailedQ() const
        {
            return failedQ;
        }
        
        Int KeyCount() const
        {
            return key_count;
        }
        
        Int BlockCount() const
        {
            return block_count;
        }
        
        Int BlockSize() const
        {
            return block_size;
        }
        
        Int BufferSize() const
        {
            return buffer.Size();
        }
        
        const Key_T & FirstKey() const
        {
            return first_key;
        }
        
        const Key_T & LastKey() const
        {
            return last_key;
        }

        const Tensor1<Key_T,Int> & NodeKeys() const
        {
            return node_keys;
        }
        
        const Tensor1<Byte_T,Int> & Buffer() const
        {
            return buffer;
        }
        
        const Tensor1<Value_T,Int> & Values() const
        {
            return values;
        }

        const Tensor1<Int,Int> & BlockPointers() const
        {
            return block_ptr;
        }
        
        const Tree_T & Tree() const
        {
            return T;
        }
        
        
        
        static constexpr Int KeyByteCount()
        {
            return Key_T::ByteCount();
        }
        
        static constexpr std::endian KeyEndianness()
        {
            return Key_T::Endianness();
        }
        
        static constexpr Size_T ValueByteCount()
        {
            return sizeof(Value_T);
        }
        
        static constexpr Size_T IntByteCount()
        {
            return sizeof(Int);
        }
        
        Size_T AllocatedByteCount() const
        {
            Size_T byte_count = 0;
            
            byte_count += block_ptr.AllocatedByteCount();
            byte_count += node_keys.AllocatedByteCount();
            byte_count += buffer.AllocatedByteCount();
            byte_count += values.AllocatedByteCount();
                    
            return byte_count;
        }

        std::string AllocatedByteCountString() const
        {
            return OutString::FromMisc( ClassName(), " allocations \n"
                , "\t" , TOOLS_MEM_DUMP_STRING(block_ptr)
                , "\t" , TOOLS_MEM_DUMP_STRING(node_keys)
                , "\t" , TOOLS_MEM_DUMP_STRING(buffer)
                , "\t" , TOOLS_MEM_DUMP_STRING(values) );
        }
        
        static LookupTree InvalidLookupTree()
        {
            LookupTree lut;
            lut.failedQ = true;
            return lut;
        }
        
#include "LookupTree/Helpers.hpp"
#include "LookupTree/Reset.hpp"
#include "LookupTree/Load.hpp"
#include "LookupTree/Get.hpp"
#include "LookupTree/Find.hpp"
#include "LookupTree/ToFile.hpp"
#include "LookupTree/FromFile.hpp"
                       
    public:
        
        using Msgr = Tools::Messenger<Class_T>;

        template<typename A>
        static auto MethodName( const A & tag )
        {
            return Msgr::MethodName(tag);
        }
        
        static auto ClassName()
        {
            return std::string("LookupTree<") + Key_T::ClassName() + "," + TypeName<Value_T> + "," + TypeName<Int> + "," + Tools::ToString(external_endian) + ">";
        }
    
    }; // class LookupTree

} // namespace Knoodle

