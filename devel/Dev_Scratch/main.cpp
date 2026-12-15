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
using CodeInt = Int32;
using PD_T = PlanarDiagram<Int>;

//using OrthoDraw_T = OrthoDraw<PlanarDiagram<Int>>;

using Klutter_T    = Knoodle::Klutter2<1>;
using Klut_T       = Klutter_T::Klut_T;
using Path_T       = std::filesystem::path;


//using KnotSymbol_T = Klut_T::KnotSymbol_T;
//
//using Group_T      = KnotSymbol_T::Group_T;
//using Coset_T      = KnotSymbol_T::Coset_T;


constexpr Int n = 12;
constexpr Int m = 2 * n;

using KeyVec_T     = std::array<CodeInt,n>;
using LongKeyVec_T = std::array<CodeInt,m>;

int main()
{
//    std::array<Int,m> workspace;
    
    //    Path_T path = "/Volumes/RamDisk";
//    Path_T path = "/Users/Henrik/Experiments/Klut";
    
    Profiler::Clear();
    KeyVec_T s_mac_leod0 = {86, 45, 47, 53, 15, 60, 54, 14, 20, 22, 20, 22};
    valprint("s_mac_leod0", s_mac_leod0);
    
    auto [key,g] = Klut_T::ToMaximalKey(&s_mac_leod0[0], n);
    
    valprint("key", ToString(key) );
    valprint("g", ToString(g) );
    
    KeyVec_T s_mac_leod1;
    
    Klut_T::KeyToMacLeodCode(key,&s_mac_leod1[0], n);
    valprint("s_mac_leod1", s_mac_leod1);
    
    
    return EXIT_SUCCESS;
}
