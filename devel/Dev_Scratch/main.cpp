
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
using Int     = UInt32;

using Key_T   = IntegerKey<UInt128>;
//using Key_T   = ByteSequence<16,std::endian::big>;
//using Key_T   = UInt128;
using Value_T = UInt16;


using Tree_T  = PerfectBinaryTree<Int>;
using Node_T  = Tree_T::Node_T;
using LUT_T   = LookupTree<Key_T,Value_T,Int,std::endian::little>;
//using LUT_T   = FrontCodedLookupTable<Int,Value_T>;
using FindResult_T = LUT_T::FindResult_T;


int main()
{
//    Tree_T T ( 10 );
//
//    T.CheckDFS();
    
//    LUT_T lut( 1500, 64 );
//    
//    lut.Tree().CheckDFS();
    
    const auto loc = std::source_location::current();
    
    std::filesystem::path path = std::filesystem::path(loc.file_name()).parent_path();
    
    std::filesystem::path klut_path = path.parent_path().parent_path() / "data" / "Klut";
    Tools::print("Knot lookup data will be read from ", klut_path, ".");
    
    tic("Knoodle::Klut");
    Knoodle::Klut klut ( klut_path );
    klut.RequireSubtables();
    toc("Knoodle::Klut");
    
    TOOLS_DUMP(Knoodle::Klut::Subtable::ClassName());

    tic("Knoodle::LookupTree");
    LUT_T lut = LUT_T::FromFile("/Users/Henrik/a.txt");
    toc("Knoodle::LookupTree");
    

    std::vector<std::string> s_vec;
    s_vec.push_back("abc");
    s_vec.push_back("xyz");
    s_vec.push_back(std::string("xyzasdsasd ada!"));
    
    StringList<Int16> s;

    
    s.Push("abc");
    s.Push("xyz");
    s.Push(std::string("xyzasdsasd ada!"));
    
    TOOLS_DUMP(s[0]);
    TOOLS_DUMP(s[1]);
    TOOLS_DUMP(s[2]);
    
    TOOLS_DUMP(sizeof(StringList<Int16>));
    TOOLS_DUMP(sizeof(RaggedList<char,Int16>));
    TOOLS_DUMP(sizeof(Aggregator<Int16,Int16>));
    TOOLS_DUMP(sizeof(Aggregator<char,Int16>));
    
    TOOLS_DUMP(s.CharCount());
    TOOLS_DUMP(s.StringCount());
    TOOLS_DUMP(s.AllocatedByteCount());
    
    s.WriteToFile("/Users/Henrik/b.txt");
    
    auto t = StringList<Int16>::FromFile("/Users/Henrik/b.txt");
    TOOLS_DUMP(t.CharCount());
    TOOLS_DUMP(t.StringCount());
    TOOLS_DUMP(t.AllocatedByteCount());
    
    
    {
        print(WInt128::ClassName(), " ", ToString(Op::Id), " ",  ThreadTensor3<Real64,Int64>::ClassName());
    }
    
    return EXIT_SUCCESS;
}
