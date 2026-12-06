//#define TOOLS_ENABLE_PROFILER
#define TOOLS_AGGRESSIVE_INLINING
#define TOOLS_USE_BOOST_UNORDERED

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
#include "../../experimental/Klut2.hpp"
#include "../../experimental/Klutter2.hpp"

using namespace Knoodle;
using namespace Tensors;
using namespace Tools;

using Int = Int32;

using Klutter_T = Knoodle::Klutter2<Int>;
using Klut_T    = Klutter_T::Klut_T;
using Path_T    = std::filesystem::path;

int main()
{
    
//    Path_T path = "/Volumes/RamDisk";
    Path_T path = "/Users/Henrik/Experiments/Klut";
    
    Profiler::Clear(path);
    
    Path_T klutter_path = path / "Klutter";
    Path_T klut_path    = path / "Klut";
    
    
    const Size_T c            = 14;
    const Size_T thread_count = 10;
    
    Class_T klutter ( klutter_path, klut_path, c, thread_count );
    
    klutter.LoadKnotInfo();
    
    return EXIT_SUCCESS;
}
