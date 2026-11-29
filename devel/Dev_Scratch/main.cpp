#define TOOLS_ENABLE_PROFILER

#define TOOLS_AGGRESSIVE_INLINING

//#define TOOLS_ENABLE_PROFILER

//#define PD_DEBUG
//#define PD_VERBOSE
//#define PD_TIMINGQ
//#define PD_COUNTERS

//#define TOOLS_DEBUG
//#define TENSORS_BOUND_CHECKS
//#define TENSORS_ALLOCATION_LOGS

#ifdef __APPLE__
    #include "../../submodules/Tensors/Accelerate.hpp"
#else
    #include "../../submodules/Tensors/OpenBLAS.hpp"
#endif


#include "../../Knoodle.hpp"
#include "../../experimental/PerfectBinaryTree.hpp"
#include "../../experimental/IntegerByteSequenceConversion.hpp"
#include "../../experimental/IntegerKey.hpp"
#include "../../experimental/ByteSequence.hpp"
#include "../../experimental/LookupTree.hpp"
//#include "../../experimental/FrontCodedLookupTable.hpp"

using namespace Knoodle;
using namespace Tensors;
using namespace Tools;



//using Int     = Int64;
using Int     = Int16;

using Key_T   = IntegerKey<UInt64>;
//using Key_T   = UInt128;
using Value_T = UInt32;

using Tree_T  = PerfectBinaryTree<Int>;
using Node_T  = Tree_T::Node_T;
using LUT_T   = LookupTree<Key_T,Value_T,Int>;
//using LUT_T   = FrontCodedLookupTable<Int,Value_T>;
using FindResult_T = LUT_T::FindResult_T;

int main()
{
//    Tree_T T ( 10 );
//
//    T.CheckDFS();
    
    LUT_T lut( 1500, 64 );
    
    lut.Tree().CheckDFS();
    
//    Tensor1<Key_T,Int>   keys ( lut.KeyCount() );
//    Tensor1<Value_T,Int> vals ( lut.KeyCount() );
//    
//    
    
    
//    for( Int b = 0; b < lut.BlockCount(); ++b )
//    {
//        print(b," -> ",lut.BlockBegin(b));
//    }
    
    return EXIT_SUCCESS;
}
