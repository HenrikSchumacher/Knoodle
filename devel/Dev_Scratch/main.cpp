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

using Klutter_T    = Knoodle::Klutter2<1>;
using Klut_T       = Klutter_T::Klut_T;
using Path_T       = std::filesystem::path;


using KnotSymbol_T = Klut_T::KnotSymbol_T;

using Group_T      = KnotSymbol_T::Group_T;
using Coset_T      = KnotSymbol_T::Coset_T;


int main()
{
    
    //    Path_T path = "/Volumes/RamDisk";
    Path_T path = "/Users/Henrik/Experiments/Klut";
    
    Profiler::Clear(path);
    
    Path_T klutter_path = path / "Klutter";
    Path_T klut_path    = path / "Klut";
    
    
    //    const Size_T c            = 13;
    //    const Size_T thread_count = 10;
    //
    //    Klutter_T klutter ( klutter_path, klut_path, c, thread_count );
    //
    //    klutter.LoadKnotInfo();
    
    
    std::string str;
    for( auto & c : Knoodle::Chiral::Cosets )
    {
        str += ' ';
        str += to_ct_string(c);
    }
    
    print("Parsing string str = ",str);
    
    InString s (str);
    Coset_T c;
    
    for( Size_T i = 0; i < Knoodle::Chiral::Cosets.size(); ++i )
    {
        print("\nRun s.SkipChar(' ');");
        s.SkipChar(' ');
        if( s.FailedQ() )
        {
            eprint("Failed at position ",s.Position(), " with character ", "'", std::string{s.CurrentChar()}, "'", ".");
            print("\"",s.View(),"\"");
            break;
        }
        
        print("Run s.Take(c);");
        s.Take(c);
        if( s.FailedQ() )
        {
            eprint("Failed at position ",s.Position(), " with character ", "'", std::string{s.CurrentChar()}, "'", ".");
            print("\"",s.View(),"\"");
            break;
        }
        valprint("coset",ToString(c));
    }
    
    
    KnotSymbol_T k {13,231,0,Coset_T::e_m};
    TOOLS_DUMP(k);
    TOOLS_DUMP(ChiralityTransform(k,Group_T::e ));
    TOOLS_DUMP(ChiralityTransform(k,Group_T::m ));
    TOOLS_DUMP(ChiralityTransform(k,Group_T::r ));
    TOOLS_DUMP(ChiralityTransform(k,Group_T::mr));
    
    for( auto coset : Knoodle::Chiral::Cosets )
    {
        print( coset, " -> ", bool(ToUnderlying(coset) & ToUnderlying(Chiral::Group::e)) );
    }
    
    print(to_ct_string(UInt8{0}));
    print(to_ct_string(UInt8{1}));
    print(to_ct_string(UInt8{2}));
    print(to_ct_string(UInt8{3}));
    print(to_ct_string(UInt8{4}));
//
//    
//    std::string str2 = OutString::FromMisc( Knoodle::Chiral::Cosets );
//    InString s_in (str2);
//    
//    Tensor1<Coset,Size_T> a ( Knoodle::Chiral::Cosets.size() );
//    TOOLS_DUMP(a.Size());
//    s_in.TakeVector(a.WriteAccess(), a.Size());
//    print(a);
    return EXIT_SUCCESS;
}
