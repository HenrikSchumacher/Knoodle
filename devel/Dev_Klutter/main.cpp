#define NDEBUG

//#define TOOLS_ENABLE_PROFILER
#define TOOLS_AGGRESSIVE_INLINING
//#define TOOLS_USE_BOOST_UNORDERED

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


using Klut_T    = Klut2;
using Klutter_T = Knoodle::Klutter2<Klut_T>;
using Path_T    = std::filesystem::path;

int main()
{
    print("Command-line program for running Klutter.");
    
#ifndef NDEBUG
    wprint("Running without NDEBUG.");
#endif
    
    //    const auto loc = std::source_location::current();
    
    //    Path_T path = std::filesystem::path(loc.file_name()).parent_path();
    
    //    Path_T klut_path = path.parent_path().parent_path() / "data" / "Klut";
    //    Tools::print("Knot lookup data will be read from ", klut_path, ".");
    
    
    //    Path_T path = "/Volumes/RamDisk";
    Path_T path = "/Users/Henrik/Experiments/Klut";
    
    Profiler::Clear(path);
    
    using namespace Chiral;

    print("");
    
    TOOLS_DUMP(sizeof(Klutter_T::Id_T));
    TOOLS_DUMP(sizeof(Klut_T::Id_T));

    TOOLS_DUMP(sizeof(Klutter_T::SubbucketIdx_T));
    TOOLS_DUMP(sizeof(Klutter_T::KnotSymbol_T));

    print("");
    
    Klutter_T::CreateTables(
        path / "Klutter",
        path / "Klut",
        {
            .c_min            = 15,
            .c_max            = 15,
            
            .thread_count     =  8,
            .embedding_trials =  2,
            .rotation_trials  =  2,
            .max_iter         = 20
        }
    );
    
    return EXIT_SUCCESS;
}

// TODO: Kutter2::Subklutter::GenerateUnidentified -- check precision issue in Reapr.
