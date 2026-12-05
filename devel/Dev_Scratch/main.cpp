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
    const Size_T c_max        = 10;
    const Size_T thread_count =  8;
    
    print("\n\nRunning ", Klutter_T::ClassName(), " for crossing_count from ", c_min, " to ", c_max, ".");
    
    for( Size_T c = c_min; c <= c_max; ++c)
    {
        logprint("\n\nRunning ", Klutter_T::ClassName(), " for crossing_count = ", c, ".");
        valprint("crossing_count", c);
        
        Klutter_T klutter ( klutter_path, klut_path, c, thread_count );
        
        klutter.LoadKnotInfo();
        klutter.LoadPlantriPDCodes();
        
        TOOLS_LOGDUMP(klutter.SubklutterCount());
        TOOLS_LOGDUMP(klutter.InvariantsToSubklutters().Size());
        TOOLS_LOGDUMP(klutter.KnotTypeCount());
        TOOLS_LOGDUMP(klutter.IdentifiedKeyCount());
        
        
        Size_T max_iter = 100;
        Size_T iter = 0;
        Size_T unidentified_key_count = klutter.UnidentifiedKeyCount();
        TOOLS_LOGDUMP(unidentified_key_count);
        
        while( iter < max_iter )
        {
            if( unidentified_key_count == Size_T{0} )
            {
                break;
            }
            
            ++iter;
            TOOLS_LOGDUMP(iter);
            klutter.GenerateUnidentified(20,20);
            unidentified_key_count = klutter.UnidentifiedKeyCount();
            TOOLS_LOGDUMP(unidentified_key_count);
        }
        
        if( klutter.SucceededQ() )
        {
            logprint("Klutter succeeded after ", iter, " iterations.");
            
            if( klutter.ExportTable() )
            {
                logprint("Succeeded in exporting table to file \"", klutter.TableFile(), "\".");
                TOOLS_LOGDUMP(klutter.KeyCount());
            }
            else
            {
                logprint("Failed to export table to file \"", klutter.TableFile(), "\".");
            }
            
            if( klutter.ExportValues() )
            {
                logprint("Succeeded in exporting knot names to file \"", klutter.ValueFile(), "\".");
            }
            else
            {
                eprint("Failed to export knot names to file \"", klutter.ValueFile(), "\".");
            }
            
        }
        else
        {
            eprint("Klutter failed after ", iter, " iterations.");
        }
    }
    
    print("Done.");
    
    
    Klut_T klut ( klut_path, c_max );
    
    TOOLS_DUMP(Klut_T::ClassName());
    
    for( Size_T c = 3; c <= klut.CrossingCount(); ++c)
    {
        TOOLS_DUMP(c);
        TOOLS_DUMP(klut.TableFile(c));
        TOOLS_DUMP(klut.ValueFile(c));
        TOOLS_DUMP(klut[c].FailedQ());
        TOOLS_DUMP(klut[c].LoadedQ());
        TOOLS_DUMP(klut[c].CrossingCount());
        TOOLS_DUMP(klut[c].KeyCount());
        TOOLS_DUMP(klut[c].AllocatedByteCount());
    }
    
    return EXIT_SUCCESS;
}
