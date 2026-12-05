#pragma  once

#include "IntegerByteSequenceConversion.hpp"
#include "ByteSequence.hpp"
#include "IntegerKey.hpp"

namespace Knoodle
{
    /*!@brief A static lookup tree, using blocked front coding or blacked coding coombined with a static perfect binary tre for lookup. Compatible `Key_T` are `ByteSequence` and `IntegerKey`.
     */
    
    template<typename Key_T_, typename Value_T_, IntQ Ptr_T_, std::endian external_endian_>
    class LookupTree final
    {
    public:
        
        using Key_T     = Key_T_;
        using Value_T   = Value_T_;
        
        // Int must be big enough to hold KeyCount() * (KeyByteCount() + Int{1})
        using Ptr_T     = Ptr_T_;
        
        
        // TODO: Currently, we do many calculations in Int, while there is no real reason to do so. Int might be a small, but slow type. And we have little control over what Int really is. Do we have to guard against overflow or not? We could reduce the number of possible issues by using Size_T for that and reserving the use of Int solely for the values in buffer_ptr, which we cast to Size_T when extracted.

        using Class_T   = LookupTree;
        using Tree_T    = PerfectBinaryTree<Size_T>;
        using Node_T    = Tree_T::Node_T;
        
        // Endianess of byte sequences used by the external world.
//        static constexpr std::endian external_endian = std::endian::big;
        static constexpr std::endian external_endian = external_endian_;
        // Endianess of byte sequences used by the internal routines.
        static constexpr std::endian internal_endian = Key_T::Endianness();
        
        using ByteSequence_T = ByteSequence<Key_T::ByteCount(),external_endian>;
        using Byte_T         = ByteSequence_T::Byte_T;
        
        
        enum class ErrorFlag_T : int
        {
            Success      = 0,
            NotLoaded    = 1,
            Failed       = 2,
            NotFound     = 3,
            InvalidQuery = 4
        };
        
        friend std::string ToString( const ErrorFlag_T & f )
        {
            switch( f )
            {
                case ErrorFlag_T::Success:      return "Success";
                case ErrorFlag_T::NotLoaded:    return "NotLoaded";
                case ErrorFlag_T::Failed:       return "Failed";
                case ErrorFlag_T::NotFound:     return "NotFound";
                case ErrorFlag_T::InvalidQuery: return "InvalidQuery";
                default: return "Failed.";
            }
        }
        
        struct FindResult_T
        {
            const Value_T & val;
            ErrorFlag_T     err = ErrorFlag_T::Failed;
            
            friend std::string ToString( const FindResult_T & r )
            {
                if( r.err == ErrorFlag_T::Success )
                {
                    return Tools::ToString(r.val);
                }
                else
                {
                    return ToString(r.err);
                }
            }
        };

        static constexpr Value_T DefaultValue = Value_T{};
        
        static constexpr Size_T default_block_size = 64;
        
    private:
        
        Size_T key_count   = 0;
//        Size_T key_size    = sizeof(Key_T);
        Size_T block_count = 0;
        Size_T block_size  = 0;
        Size_T full_block_count = 0;
        
        Tree_T T;

        Tensor1<Key_T  ,Size_T> node_keys;
        Tensor1<Value_T,Size_T> values;
        Tensor1<Ptr_T  ,Size_T> block_ptr;
        Tensor1<Byte_T ,Size_T> buffer;
        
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
        
        void Clear()
        {
            Reset(Size_T{0},Size_T{0});
        }

        constexpr Size_T BlockBegin( Size_T b ) const
        {
            if( b < full_block_count )
            {
                return block_size * b;
            }
            else
            {
                return block_size * full_block_count + (block_size - Size_T{1}) * (b - full_block_count);
            }
        }
        
        constexpr Size_T ThisBlockSize( Size_T b ) const
        {
            if( b < full_block_count )
            {
                return block_size;
            }
            else
            {
                return block_size - Size_T{1};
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
        
        Size_T KeyCount() const
        {
            return key_count;
        }
        
        Size_T BlockCount() const
        {
            return block_count;
        }
        
        Size_T BlockSize() const
        {
            return block_size;
        }
        
        Size_T BufferSize() const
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

        const Tensor1<Key_T,Size_T> & NodeKeys() const
        {
            return node_keys;
        }
        
        const Tensor1<Byte_T,Size_T> & Buffer() const
        {
            return buffer;
        }
        
        const Tensor1<Value_T,Size_T> & Values() const
        {
            return values;
        }

        const Tensor1<Ptr_T,Size_T> & BlockPointers() const
        {
            return block_ptr;
        }
        
        const Tree_T & Tree() const
        {
            return T;
        }
        
        
        
        static constexpr Size_T KeyByteCount()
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
        
        static constexpr Size_T PointerByteCount()
        {
            return sizeof(Ptr_T);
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
            return std::string("LookupTree<") + Key_T::ClassName() + "," + TypeName<Value_T> + "," + TypeName<Ptr_T> + "," + Tools::ToString(external_endian) + ">";
        }
    
    }; // class LookupTree

} // namespace Knoodle

