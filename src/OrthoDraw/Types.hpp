public:

using PRNG_T     = Knoodle::PRNG_T;

// TODO: Are signed integers really necessary here?
//        static_assert(SignedIntQ<Int>,"");

/*!@brief Unsigned integral type.*/
using UInt       = UInt32;
/*!@brief Type indicating the direction of each directed edge (i.e., north, east, south, west).*/
using Dir_T      = UInt8;
/*!@brief Type used for indicated the state of edges.*/
using EdgeFlag_T = UInt8;
/*!@brief Integral type counting the number of turns per arc.*/
using Turn_T     = ToSigned<Int>;
/*!@brief Arithmetic type used for cost computations.*/
using Cost_T     = ToSigned<Int>;

/*!@brief Enum class for storing vertex state. */
enum class VertexFlag_T : Int8
{
    Inactive    =  0, /**< Vertex is inactive.*/
    RightHanded =  1, /**< Vertex is a crossing of the planar diagram and right-handed.*/
    LeftHanded  = -1, /**< Vertex is a crossing of the planar diagram and left-handed.*/
    Corner      =  2  /**< Vertex is corner point, not a crossing.*/
};

/*!@brief Enum class for choosing the method for bend optimization in `OrthoDraw`. */
enum class BendMethod_T : Int8
{
    Unknown             = -1
    , Bends_MCF         =  0 /**< Use default min-cost-flow solver for minimizing the number of bends. */
    , Bends_CLP         =  1 /**< Use CLP for minimizing the number of bends. */
    , Bends_MCF_Simplex =  2 /**< Use MCF::MCFSimplex for minimizing the number of bends.*/
    , Bends_MCF_RelaxIV =  3 /**< Use MCF::RelaxIV for minimizing the number of bends. */
};

friend std::string ToString( BendMethod_T b )
{
    switch(b)
    {
        case BendMethod_T::Bends_MCF:         return "Bends_MCF";
        case BendMethod_T::Bends_CLP:         return "Bends_CLP";
        case BendMethod_T::Bends_MCF_Simplex: return "Bends_MCF_Simplex";
        case BendMethod_T::Bends_MCF_RelaxIV: return "Bends_MCF_RelaxIV";
        default:                              return "Unknown";
    }
}

/*!@brief Enum class for choosing the compaction method in `OrthoDraw`. */
enum class CompactionMethod_T : Int8
{
    Unknown                = -1
    , TopologicalNumbering =  0 /**< Use a topological numbering (Kahn's algorithm). */
    , TopologicalOrdering  =  1 /**< Use a topological ordering (Kahn's algorithm). */
    , Length_MCF           =  2 /**< Use default min-cost-flow solver for minimizing length. */
    , Length_CLP           =  3 /**< Use CLP for minimizing length. */
    , AreaAndLength_CLP    =  4 /**< Use CLP for minimizing area and length. */
    , Length_MCF_Simplex   =  5 /**< Use default min-cost-flow solver for minimizing length. */
    , Length_MCF_RelaxIV   =  6 /**< Use MCF::RelaxIV for minimizing length. */
};

friend std::string ToString( CompactionMethod_T c )
{
    switch(c)
    {
        case CompactionMethod_T::TopologicalNumbering: return "TopologicalNumbering";
        case CompactionMethod_T::TopologicalOrdering:  return "TopologicalOrdering";
        case CompactionMethod_T::Length_MCF:           return "Length_MCF";
        case CompactionMethod_T::Length_CLP:           return "Length_CLP";
        case CompactionMethod_T::AreaAndLength_CLP:    return "AreaAndLength_CLP";
        case CompactionMethod_T::Length_MCF_Simplex:   return "Length_MCF_Simplex";
        case CompactionMethod_T::Length_MCF_RelaxIV:   return "Length_MCF_RelaxIV";
        default:                                       return "Unknown";
    }
}

/*!@brief Enum class for choosing special diagram layouts.
 *
 * `Orthogonal` is the default and probably creates the cleanest diagrams for visual inspection.
 *
 * `Rectangular` produces rectangular diagrams as they are required, e.g., for Dynnikov's algorithm.
 *
 * `NorthEast` produces diagrams in which all edges at a crossing point either north or east. Rotation by 45 degrees produces diagrams ich which all edges at a crossing point upwards (north-west or north-east) as they are required in some works by Louis Kauffman.*
 */
enum class Layout_T : Int8
{
    Orthogonal  = 0,
    Rectangular = 1,
    NorthEast   = 2
};


friend std::string ToString( Layout_T x )
{
    switch(x)
    {
        case Layout_T::Orthogonal:  return "Orthogonal";
        case Layout_T::Rectangular: return "Rectangular";
        case Layout_T::NorthEast:   return "NorthEast";
        default:                    return "Unknown";
    }
}

/*!@brief Control `struct` for holding settings of `OrthoDraw`. */
struct Settings_T
{
    /*! The method to be used for bend minimization. */
    BendMethod_T  bend_method               = BendMethod_T::Bends_MCF;
    Layout_T layout                         = Layout_T::Orthogonal;
    /*! Whether to use the dual simplex algorithm. Only relevant when using CLP. */
    bool use_dual_simplexQ                  = false;
    /*! After a minimal distribution of bends is found, randomly turn each crossing this many times. Each time, the crossing is turned by -90, 0, or +90 degrees with probability 1/3. */
    int  randomize_bends                    = 0;
    /*! Try to balance the bends at each crossing. Does not change the number of bends. Only active if `randomize_bends = 0`. */
    bool redistribute_bendsQ                = true;
    /*! Flip a coin to determine whether virtual edges (some invisible edges that have to be added to prevent self-intersections) are placed horizontally or vertically. */
    bool randomize_virtual_edgesQ           = false;
    /*! Reduce the number of saturing edges by some ad hoc rules for small faces. */
    bool filter_saturating_edgesQ           = true;
    /*! The method to be used for compaction. */
    CompactionMethod_T compaction_method    = CompactionMethod_T::Length_MCF;
    
    
    /*! The distance between two grid points in horizontal direction. */
    Int  x_grid_size                        = 20;
    /*! The distance between two grid points in vertical direction. */
    Int  y_grid_size                        = 20;
    /*! The size of gaps (when an arcs goes over another arc) in horizontal direction. */
    Int  x_gap_size                         =  4;
    /*! The size of gaps (when an arcs goes over another arc) in vertical direction. */
    Int  y_gap_size                         =  4;
    /*! The rounding "radius in x direction" used for bends. */
    Int  x_rounding_radius                  =  4;
    /*! The rounding "radius in y direction" used for bends. */
    Int  y_rounding_radius                  =  4;
};

friend std::string ToString( cref<Settings_T> args )
{
    return OutString::FromMisc(
          "{ bend_method = ", ToString(args.bend_method)
        , ", layout = ", ToString(args.layout)
        , ", use_dual_simplexQ = ", args.use_dual_simplexQ
        , ", randomize_bends = ", args.randomize_bends
        , ", redistribute_bendsQ = ", args.redistribute_bendsQ
        , ", randomize_virtual_edgesQ = ", args.randomize_virtual_edgesQ
        , ", filter_saturating_edgesQ = ", args.filter_saturating_edgesQ
//        , ", parallelizeQ = ", args.parallelizeQ
        , ", compaction_method = ", ToString(args.compaction_method)
        , ", x_grid_size = ", args.x_grid_size
        , ", y_grid_size = ", args.y_grid_size
        , ", x_gap_size = ", args.x_gap_size
        , ", y_gap_size = ", args.y_gap_size
        , ", x_rounding_radius = ", args.x_rounding_radius
        , ", y_rounding_radius = ", args.y_rounding_radius
        , " }");
}

using DiGraph_T             = MultiDiGraph<Int,Int>;
using HeadTail_T            = DiGraph_T::HeadTail_T;
/*!@brief A container for the vertices.*/
using VertexContainer_T     = Tiny::VectorList_AoS<4,Int,Int>;
/*!@brief A container for the edges.*/
using EdgeContainer_T       = DiGraph_T::EdgeContainer_T;
/*!@brief A container for the turns of the directed edges.*/
using EdgeTurnContainer_T   = Tiny::VectorList_AoS<2,Turn_T,Int>;
/*!@brief A container for coordinates.*/
using CoordsContainer_T     = Tiny::VectorList_AoS<2,Int,Int>;
/*!@brief A container for the `VertexFlag_T` of each vertex.*/
using VertexFlagContainer_T = Tensor1<VertexFlag_T,Int>;
/*!@brief A container for the `EdgeFlag_T` of each edge.*/
using EdgeFlagContainer_T   = Tiny::VectorList_AoS<2,EdgeFlag_T,Int>;
using Vector_T              = Tiny::Vector<2,Int,Int>;
using CrossingContainer_T   = PD_T::CrossingContainer_T;
using ArcContainer_T        = PD_T::ArcContainer_T;

/*!@brief A container holding the lines or splines for each arc. Technically, it holds a list of points for each arc.*/
using ArcSplineContainer_T  = RaggedList<std::array<Int,2>,Int>;


#ifdef KNOODLE_USE_CLP
using COIN_Real  = double;
using COIN_Int   = int;
using COIN_LInt  = CoinBigIndex;
using COIN_Matrix_T = Sparse::MatrixCSR<COIN_Real,COIN_Int,COIN_LInt,Sequential>;
using COIN_Agg_T = TripleAggregator<COIN_Int,COIN_Int,COIN_Real,COIN_LInt>;
#endif // KNOODLE_USE_CLP
