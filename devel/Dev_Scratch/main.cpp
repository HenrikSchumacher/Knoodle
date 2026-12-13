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
//#include "../../experimental/Klut2.hpp"
//#include "../../experimental/Klutter2.hpp"

using namespace Knoodle;
using namespace Tensors;
using namespace Tools;

using Int = Int32;
using PD_T = PlanarDiagram<Int>;

using OrthoDraw_T = OrthoDraw<PlanarDiagram<Int>>;

//using Klutter_T    = Knoodle::Klutter2<1>;
//using Klut_T       = Klutter_T::Klut_T;
using Path_T       = std::filesystem::path;


//using KnotSymbol_T = Klut_T::KnotSymbol_T;
//
//using Group_T      = KnotSymbol_T::Group_T;
//using Coset_T      = KnotSymbol_T::Coset_T;


int main()
{
    
    //    Path_T path = "/Volumes/RamDisk";
//    Path_T path = "/Users/Henrik/Experiments/Klut";
    
    Profiler::Clear();
    
    std::vector mac_leod {95, 85, 79, 53, 47, 77, 79, 52, 38, 20, 14, 28, 30};
    
//    Int mac_leod [3] = { 14, 12, 14 };
    
    PD_T pd = PD_T::FromMacLeodCode( &mac_leod[0], mac_leod.size(), Int{0} );
    
    OrthoDraw_T::Settings_T plot_settings {
        .x_grid_size              = 8,
        .y_grid_size              = 4,
        .x_gap_size               = 1,
        .y_gap_size               = 1
    };
    
    OrthoDraw_T H(pd,-1,plot_settings);
    
    print(H.DiagramString());
    {
        std::ofstream s ("/Users/Henrik/Orthogonal.txt");
        s << H.DiagramString();
    }
    
    
    OrthoDraw_T::Settings_T plot_settings2 = plot_settings;
    
    plot_settings2.layout = OrthoDraw_T::Layout_T::Rectangular;
    
    OrthoDraw_T H2(pd,-1,plot_settings2);
    
    print(H2.DiagramString());
    {
        std::ofstream s ("/Users/Henrik/Rectangular.txt");
        s << H2.DiagramString();
    }
    
    OrthoDraw_T::Settings_T plot_settings3 = plot_settings2;
    
    plot_settings3.layout = OrthoDraw_T::Layout_T::NorthEast;
    
    OrthoDraw_T H3(pd,-1,plot_settings3);
    
    print(H3.DiagramString());
    {
        std::ofstream s ("/Users/Henrik/NorthEast.txt");
        s << H3.DiagramString();
    }
    
    return EXIT_SUCCESS;
}
