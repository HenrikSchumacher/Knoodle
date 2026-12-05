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
//    const auto loc = std::source_location::current();
    
//    Path_T path = std::filesystem::path(loc.file_name()).parent_path();
    
//    Path_T klut_path = path.parent_path().parent_path() / "data" / "Klut";
//    Tools::print("Knot lookup data will be read from ", klut_path, ".");

    
    Path_T path = "/Volumes/RamDisk";
    
    Profiler::Clear(path);
    
    Path_T klutter_path = path / "Klutter";
    Path_T klut_path    = path / "Klut";
    
    const Size_T c_min        =  3;
    const Size_T c_max        = 13;
    const Size_T thread_count =  8;
    
    Klutter_T::CreateTables( klutter_path, klut_path, c_min, c_max, thread_count );

    
    return EXIT_SUCCESS;
}
