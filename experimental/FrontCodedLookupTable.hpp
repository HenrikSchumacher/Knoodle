#pragma  once


namespace Knoodle
{
    /*!@brief A class for a lookup table whose keys are fixed-size byte sequences. This is optimized for low storage space and descently fast lookup. An insertion operation has been omitted intentionally.
     */
    
    template<IntQ Int_,typename Value_T_>
    class FrontCodedLookupTable final
    {
        
    public:
        
        using Int     = Int_;
        using Byte_T  = unsigned char;
        using Value_T = Value_T_;
        
        using Class_T = FrontCodedLookupTable;
        
        struct FindResult_T
        {
            const Value_T & val;
            int             err = false;
            
            friend std::string ToString( const FindResult_T & r )
            {
                switch( r.err )
                {
                    case 0:  return ToString(r.val);
                    case 1:  return "NotLoaded";
                    case 2:  return "Failed";
                    case 3:  return "NotFound";
                    default: return "Failed due to unknown error.";
                }
            }
        };

        static constexpr Value_T DefaultValue = Value_T();
        
        static constexpr FindResult_T NotLoaded = {DefaultValue,1};
        static constexpr FindResult_T Failed    = {DefaultValue,2};
        static constexpr FindResult_T NotFound  = {DefaultValue,3};
        
        static constexpr Int default_block_size = 64;
        
    private:
        
        Int key_count   = 0;
        Int key_size    = 0;
        Int block_count = 0;
        Int block_size  = default_block_size;
        Int last_block_size = 0;
        
        Tensor2<Byte_T ,Int> block_keys;
        Tensor1<Int    ,Int> block_ptr;
        Tensor1<Byte_T ,Int> buffer;
        Tensor1<Value_T,Int> values;
        mutable Tensor1<Byte_T,Int> last_key;
        mutable Tensor1<Byte_T,Int> this_key;
        
        bool blockedQ = false;
        bool loadedQ  = false;
        bool failedQ  = false;
        
    public:
        
        FrontCodedLookupTable() = default;
        
        ~FrontCodedLookupTable() = default;

        bool BlockedQ() const
        {
            return blockedQ;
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
        
        Int KeySize() const
        {
            return key_size;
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

        const Tensor1<Int,Int> & BlockPointers() const
        {
            return block_ptr;
        }
        
        const Tensor1<Byte_T,Int> & LastKey() const
        {
            return last_key;
        }

        const Tensor2<Byte_T,Int> & BlockKeys() const
        {
            return block_keys;
        }
        
        const Tensor1<Byte_T,Int> & Buffer() const
        {
            return buffer;
        }
        
        const Tensor1<Value_T,Int> & Values() const
        {
            return values;
        }
        
        Size_T ValueByteCount() const
        {
            return sizeof(Value_T);
        }
        
        Size_T IntByteCount() const
        {
            return sizeof(Int);
        }
        
        Size_T AllocatedByteCount() const
        {
            Size_T byte_count = 0;
            
            byte_count += ToSize_T(block_ptr.Size() ) * sizeof(Int    );
            byte_count += ToSize_T(last_key.Size()  ) * sizeof(Byte_T );
            byte_count += ToSize_T(this_key.Size()  ) * sizeof(Byte_T );
            byte_count += ToSize_T(block_keys.Size()) * sizeof(Byte_T );
            byte_count += ToSize_T(buffer.Size()    ) * sizeof(Byte_T );
            byte_count += ToSize_T(values.Size()    ) * sizeof(Value_T);
            
            return byte_count;
        }
        
        std::string AllocatedByteCountString() const
        {
            return OutString::FromMisc( ClassName(), " allocations \n"
                , "\t" , TOOLS_MEM_DUMP_STRING(block_ptr)
                , "\t" , TOOLS_MEM_DUMP_STRING(last_key)
                , "\t" , TOOLS_MEM_DUMP_STRING(this_key)
                , "\t" , TOOLS_MEM_DUMP_STRING(block_keys)
                , "\t" , TOOLS_MEM_DUMP_STRING(buffer)
                , "\t" , TOOLS_MEM_DUMP_STRING(values) );
        }

#include "FrontCodedLookupTable/Helpers.hpp"
#include "FrontCodedLookupTable/Reset.hpp"
#include "FrontCodedLookupTable/Load.hpp"
#include "FrontCodedLookupTable/Find.hpp"
                       
    public:
        
        using Msgr = Tools::Messenger<Class_T>;

        template<typename A>
        static consteval auto MethodName( const A & tag )
        {
            return Msgr::MethodName(tag);
        }
        
        static consteval auto ClassName()
        {
            return ct_string("FrontCodedLookupTable<") + TypeName<Int> + "," + TypeName<Value_T> + ">";
        }
    
    }; // class FrontCodedLookupTable

} // namespace Knoodle
