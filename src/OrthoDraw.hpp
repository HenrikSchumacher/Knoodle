#pragma once

// TODO: Make this optional.
#ifdef KNOODLE_USE_CLP
#include "../submodules/Tensors/Clp.hpp"
#endif


// For this, the user has to put the following directories onto the search path:
//      "../submodules/Min-Cost-Flow-Class/OPTUtils/",
//      "../submodules/Min-Cost-Flow-Class/MCFClass/",
//      "../submodules/Min-Cost-Flow-Class/MCFSimplex/",
//      "../submodules/Min-Cost-Flow-Class/RelaxIV/"

namespace MCF
{
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wmisleading-indentation"
    
    #include "MCFSimplex.C"
    #include "RelaxIV.C"
    
#pragma GCC diagnostic pop
    
    template<typename Solver_T>
    constexpr auto SolverTag = Tools::ct_string("UnknowSolver");

    template<> constexpr auto SolverTag<MCFSimplex> = Tools::ct_string("MCF::MCFSimplex");
    template<> constexpr auto SolverTag<RelaxIV>    = Tools::ct_string("MCF::RelaxIV");
    
}

namespace Knoodle
{

/*!@brief A class for drawing orthogonal layouts of _connected_ planar diagrams.
 *
 * The constructor does all the work, so only very few class methods will be needed in practive. Configure the class by  a `struct` `Settings_T` sent to the constructor. After the constructor has terminated, all relevant data is computed. Retrieve the diagram information needed for drawing by calling `ArcLines()` or `ArcSplines()`. The coordinates of all vertices can be accessed also by `VertexCoordinates()`.
 *
 * Nomenclature:
 * - The active _crossings_ of the input diagram are also vertices of the class instance; their indices remain the same. Inactive crossings are ignored. Further vertices for the bends on the arcs are appended.
 *
 * - Each active _arc_ of the input diagram is subdivided into several straight edges, interleaved by new corner vertices. Inactive arcs are ignored.
 *
 * - A _vertex_ can be a crossing of the original diagram or a corner vertice introduced by the bend of an arc.
 *
 * - A _face_ has the same meaning as in the input planar diagram: it is formed by directed arcs by cycling counterclockwise. They are computed once and fixed by the constructor.
 *
 * - A _region_ is formed by directed edges by cycling counterclockwise. Since (directed) edges are added, e.g., also by a process called `turn regularization`, a face may consist of several regions.
 *
 * @tparam PD_T_ The type parameter for the input planar diagram. At the moment, only really `PlanarDiagram<Int>` for some integer type `Int` works here.
 */
    
    template<class PD_T_>
    class OrthoDraw final : CachedObject<1,0,0,0>
    {
    private:
        
        using Base_T = CachedObject<1,0,0,0>;
        
    public:
        
        /*!@brief Alias for `PlanarDiagram`.*/
        using PD_T       = PD_T_;
        /*!@brief Integral type used for all sorts of indices.*/
        using Int        = PD_T::Int;
        
        using Class_T    = OrthoDraw;
        
#include "OrthoDraw/Types.hpp"
#include "OrthoDraw/Constants.hpp"
        
    private:
        
        static constexpr Int ToDarc( const Int a, const bool d )
        {
            return PD_T::ToDarc(a,d);
        }
        
        static constexpr std::pair<Int,bool> FromDarc( const Int da )
        {
            return PD_T::FromDarc(da);
        }

    public:
        
        // TODO: Add this when the class is finished:
        // TODO: swap
        // TODO: copy assignment
        // TODO: move constructor
        // TODO: move assignment

        /*!@brief Construct for `PlanarDiagram` pd.
         *
         * @param pd Instance of `PlanarDiagram` whose orthogonal layout is to be computed.
         *
         * @param exterior_face_ The index of the face that is to be made the exterior region in the diagram. If a negative value is supplied, then a face with maximum number of arcs will be made the exterior face.
         *
         * @param settings_ The settings to be used for the layout.
         */
        template<SignedIntQ ExtInt = ToSigned<Int>>
        OrthoDraw(
            cref<PD_T> pd,
            const ExtInt exterior_face_ = ExtInt(-1),
            Settings_T settings_ = Settings_T()
        )
        :   settings( settings_ )
        {
            if( !pd.ValidQ() ) { return; }
            
            LoadPlanarDiagram( pd, exterior_face_ );
            
            if( turn_regularizeQ )
            {
                TurnRegularize();
            }
            
            ComputeConstraintGraphs();
            
            switch( settings.compaction_method )
            {
                case CompactionMethod_T::TopologicalNumbering:
                {
                    ComputeVertexCoordinates_TopologicalNumbering();
                    break;
                }
                case CompactionMethod_T::TopologicalOrdering:
                {
                    ComputeVertexCoordinates_TopologicalOrdering();
                    break;
                }
                case CompactionMethod_T::Length_MCF:
                {
                    ComputeVertexCoordinates_Compaction_MCF_Default();
                    break;
                }
                case CompactionMethod_T::Length_MCF_Simplex:
                {
                    this->ComputeVertexCoordinates_Compaction_MCF<MCF::MCFSimplex>();
                    break;
                }
                case CompactionMethod_T::Length_MCF_RelaxIV:
                {
                    this->ComputeVertexCoordinates_Compaction_MCF<MCF::RelaxIV>();
                    break;
                }
#ifdef KNOODLE_USE_CLP
                case CompactionMethod_T::Length_CLP:
                {
                    ComputeVertexCoordinates_Compaction_CLP(false);
                    break;
                }
                case CompactionMethod_T::AreaAndLength_CLP:
                {
                    ComputeVertexCoordinates_Compaction_CLP(true);
                    break;
                }
#endif
                default:
                {
                    Msgr::wprint(ClassName(), "Unknown compaction method ", ToString(settings.compaction_method), ". Using default (CompactionMethod_T::Length_MCF).");
                    ComputeVertexCoordinates_Compaction_MCF_Default();
                    break;
                }
            }
        }
                                 
        // Default constructor
        OrthoDraw() = default;
        // Destructor (virtual because of inheritance)
        virtual ~OrthoDraw() override = default;
        // Copy constructor
        OrthoDraw( const OrthoDraw & other ) = delete;              // Because of random_engine.
        // Copy assignment operator
        OrthoDraw & operator=( const OrthoDraw & other ) = delete;  // Because of random_engine.
        // Move constructor
        OrthoDraw( OrthoDraw && other ) noexcept = default;
        // Move assignment operator
        OrthoDraw & operator=( OrthoDraw && other ) noexcept = default;
        
    private:
        
        Int crossing_count      = 0; // number of active crossings
        Int arc_count           = 0; // number of active arcs
        
        Int bend_count          = 0;
        Int vertex_count        = 0; // number of active vertices
        Int edge_count          = 0; // number of active, non-virtual edges 
        Int virtual_edge_count  = 0;
        
        Int exterior_face       = 0;
        Int max_face_size       = 0;
        
        // Indices to the last active vertex and edge.
        Int V_end               = 0;
        Int E_end               = 0;
        
        CrossingContainer_T C_A;
        ArcContainer_T A_C;
        
        Tiny::VectorList_AoS<2,bool,Int> A_overQ;
        
        Tensor1<Turn_T,Int> A_bends;

        RaggedList<Int,Int> F_dA;
        
        RaggedList<Int,Int> A_V;
        RaggedList<Int,Int> A_E;
        
        // Entries are _outgoing_ directed edge indices. Use FromDedge to get actual arc index and direction.
        VertexContainer_T   V_dE;
        mutable VertexFlagContainer_T V_flag;
        // General purpose buffers. May be used in all routines as temporary space.
        mutable Tensor1<Int,Int> V_scratch;


        // Undirected edge indices to undirected arc indices.
        Tensor1<Int,Int>    E_A;
        EdgeContainer_T     E_V;
        // Entries are _directed_ edge indices. Use FromDedge to get actual arc index and direction.
        EdgeContainer_T     E_left_dE;
        EdgeTurnContainer_T E_turn;
        Tensor1<Dir_T,Int>  E_dir; // Cardinal direction of _undirected_ edges.

        
        mutable Tensor1<Int,Int>     E_scratch;
        mutable EdgeFlagContainer_T  E_flag;
        
        Settings_T settings;
        
        // May be switched off only in special cases, e.g., of CompactionMethod::TopologicalOrdering is used.
                bool turn_regularizeQ     = true;
        mutable bool proven_turn_regularQ = false;
        
        PRNG_T random_engine { InitializedRandomEngine<PRNG_T>() };
        
    public:
        
        /*!@brief Make room for more virtual edges. */
        void Resize( const Int max_edge_count_ )
        {
            const Int max_edge_count = Max(Int(0), max_edge_count_ );
            
            // We do not change E_A. This way we still know how many nonvirtual edges we had in the beginning.
            
            const Int old_max_edge_count = E_V.Dim(0);
                     
            if( max_edge_count == old_max_edge_count) { return; };
            
            // Might or might not be necessary.
            this->ClearAllCache();
            
//            print("before");
//            TOOLS_DUMP(E_V.Dim(0));
//            TOOLS_DUMP(E_flag.Dim(0));
//            TOOLS_DUMP(E_flag);
            
            E_A.      template Resize<true >( max_edge_count );
            E_V.      template Resize<true >( max_edge_count );
            E_left_dE.template Resize<true >( max_edge_count );
            E_turn.   template Resize<true >( max_edge_count );
            E_dir.    template Resize<true >( max_edge_count );
            E_flag.   template Resize<true >( max_edge_count );
            E_scratch.template Resize<false>( max_edge_count * Int(2) );

            if( max_edge_count > old_max_edge_count )
            {
                const Int p = old_max_edge_count;
                const Int d = max_edge_count - old_max_edge_count;
                
                fill_buffer( E_A.data(p)        , Uninitialized, d          );
                fill_buffer( E_V.data(p)        , Uninitialized, d * Int(2) );
                fill_buffer( E_left_dE.data(p)  , Uninitialized, d * Int(2) );
                fill_buffer( E_turn.data(p)     , Turn_T(0)    , d * Int(2) );
                fill_buffer( E_dir.data(p)      , NoDir        , d          );
                fill_buffer( E_flag.data(p)     , EdgeFlag_T(0), d * Int(2) );
            }
        }
        
    private:

#include "OrthoDraw/Bends_MCF.hpp"
#include "OrthoDraw/Bends.hpp"
#ifdef KNOODLE_USE_CLP
#include "OrthoDraw/Bends_CLP.hpp"
#endif

#include "OrthoDraw/LoadPlanarDiagram.hpp"
#include "OrthoDraw/Vertices.hpp"
#include "OrthoDraw/Edges.hpp"
#include "OrthoDraw/Regions.hpp"
#include "OrthoDraw/TurnRegularize.hpp"
        
#include "OrthoDraw/SaturateRegions.hpp"
#include "OrthoDraw/ConstraintGraphs.hpp"
#include "OrthoDraw/Compaction_TopologicalOrdering.hpp"
#include "OrthoDraw/Compaction_TopologicalNumbering.hpp"
#include "OrthoDraw/Compaction_MCF.hpp"
#ifdef KNOODLE_USE_CLP
#include "OrthoDraw/Compaction_CLP.hpp"
#endif
        
#include "OrthoDraw/PostProcessing.hpp"

#include "OrthoDraw/Coordinates.hpp"
#include "OrthoDraw/Plotting.hpp"
#include "OrthoDraw/FindIntersections.hpp"


//###########################################################
//##        Accessor Routines
//###########################################################
        
    public:
        
        /*!@brief Return number of crossings. */
        Int CrossingCount() const
        {
            return crossing_count;
        }
        
        /*!@brief Return how much space is reserved for crossings. */
        Int MaxCrossingCount() const
        {
            return C_A.Dim(0);
        }
        
        /*!@brief Expose the container that holds the crossings, read only. */
        cref<CrossingContainer_T> Crossings() const
        {
            return C_A;
        }
        
        /*!@brief Return number of arcs. */
        Int ArcCount() const
        {
            return arc_count;
        }
        
        /*!@brief Return how much space is reserved for arcs. */
        Int MaxArcCount() const
        {
            return A_C.Dim(0);
        }
        
        /*!@brief Expose the container that holds the arcs, read only. */
        cref<ArcContainer_T> Arcs() const
        {
            return A_C;
        }
        
        /*!@brief Return number of vertex. (Every crossing is a vertex, but not every vertex is a crossing.*/
        Int VertexCount() const
        {
            return vertex_count;
        }
        
        /*!@brief Return how much space is reserved for vertices. */
        Int MaxVertexCount() const
        {
            return V_dE.Dim(0);
        }
        
        /*!@brief Expose the container that holds the vertex flags, read only. */
        cref<VertexFlagContainer_T> VertexFlags() const
        {
            return V_flag;
        }
        
        /*!@brief Return a list that contains all deges (= directed edges) for each vertex, read only. */
        cref<VertexContainer_T> VertexDedges() const
        {
            return V_dE;
        }
        
        /*!@brief Return the number of edges. (Every arc is an edge, but not every edge is an arc.*/
        Int EdgeCount() const
        {
            return edge_count;
        }
        
        /*!@brief Return how much space is reserved for edges. */
        Int MaxEdgeCount() const
        {
            return E_V.Dim(0);
        }
        
        /*!@brief Expose the container that holds the edges, read only. */
        cref<EdgeContainer_T> Edges() const
        {
            return E_V;
        }
        
        /*!@brief Expose the container that holds the edge flags. */
        cref<EdgeFlagContainer_T> EdgeFlags() const
        {
            return E_flag;
        }
                
        /*!@brief Return the number of virtual edges. (Virtual edges are invisible edges that are added by turn regularization.)*/
        Int VirtualEdgeCount() const
        {
            return virtual_edge_count;
        }
        
        /*!@brief Return the virtual edges. */
        EdgeContainer_T VirtualEdges() const
        {
            EdgeContainer_T virtual_edges ( virtual_edge_count );
            
            copy_buffer(
                E_V.data( E_V.Dim(0) - virtual_edge_count ),
                virtual_edges.data(),
                Int(2) * virtual_edge_count
            );
            
            return virtual_edges;
        }
        
        /*!@brief Return index of exterior face. */
        Int ExteriorFace() const
        {
            return exterior_face;
        }
        
        /*!@brief Return the number of faces.*/
        Int FaceCount() const
        {
            return F_dA.SublistCount();
        }
        
        /*!@brief Expose the darcs (= directed arcs) per each face in counterclockwise order.*/
        cref<RaggedList<Int,Int>> FaceDarcs() const
        {
            return F_dA;
        }
        
        /*!@brief Expose the arc per each face in counterclockwise order.*/
        cref<Tensor1<Int,Int>> EdgeArcs() const
        {
            return E_A;
        }

        /*!@brief Expose the vertices per arc.*/
        cref<RaggedList<Int,Int>> ArcVertices() const
        {
            return A_V;
        }
        
        /*!@brief Expose the edges per arc.*/
        cref<RaggedList<Int,Int>> ArcEdges() const
        {
            return A_E;
        }
        
        /*!@brief Expose the container holding the number of turns on each edge. Edge `e` has two turns: one for the forward edge (`EdgeTurns()(e,1)`) and one for the backward edge (`EdgeTurns()(e,0)`).*/
        cref<EdgeTurnContainer_T> EdgeTurns() const
        {
            return E_turn;
        }
        
        /*!@brief Return the number of turns of directed edge `de`.*/
        Turn_T EdgeTurn( const Int de ) const
        {
            return E_turn.data()[de];
        }

        /*!@brief Return the number of turns of edge `e` in direction `d` (`1` means forward, `0` means forward).*/
        Turn_T EdgeTurn( const Int e, const bool d )  const
        {
            return E_turn(e,d);
        }

        
        cref<EdgeContainer_T> EdgeLeftDedges() const
        {
            return E_left_dE;
        }
        
        Int DedgeLeftDedge( const Int de ) const
        {
            return E_left_dE.data()[de];
        }
        
        std::pair<Int,bool> EdgeLeftEdge( const Int e, const bool d ) const
        {
            return std::pair(e,d);
        }
        
        Int EdgeLeftDedge( const Int e, const bool d )  const
        {
            return E_left_dE(e,d);
        }
        
        
        cref<Tensor1<Dir_T,Int>> EdgeDirections() const
        {
            return E_dir;
        }
        
        /*!@brief Return the total number of bends.*/
        Int BendCount() const
        {
            return bend_count;
        }
        
        /*!@brief Expose the total number of bends.*/
        cref<Tensor1<Turn_T,Int>> Bends() const
        {
            return A_bends;
        }
        
        /*!@brief Return an array that holds at position `a` the arc next to arc `a`.*/
        cref<Tensor1<Int,Int>> ArcNextArc() const
        {
            std::string tag ("ArcNextArc");
            
            TOOLS_PTIMER(timer,MethodName("ArcNextArc"));
            
            if( !this->InCacheQ(tag) )
            {
                const Int n = C_A.Dim(0);
                const Int m = A_C.Dim(0);
                
                Tensor1<Int,Int> A_next_A ( m, Uninitialized );
                
                for( Int c = 0; c < n; ++c )
                {
                    if( VertexActiveQ(c) )
                    {
                        Tiny::Matrix<2,2,Int,Int> C ( C_A.data(c) );
                        A_next_A(C[In][Left ]) = C[Out][Right];
                        A_next_A(C[In][Right]) = C[Out][Left ];
                    }
                }
                this->SetCache(tag,std::move(A_next_A));
            }
            return this->GetCache<Tensor1<Int,Int>>(tag);
        }


    public:
        
        static std::string DirectionString( const Dir_T dir )
        {
            switch ( dir )
            {
                case East:      return "east";
                case North:     return "north";
                case West:      return "west";
                case South:     return "south";                    
                default:        return "invalid";
            }
        }
        
        
    public:
        
        cref<Settings_T> Settings() const
        {
            return settings;
        }
        
        void PrintSettings() const
        {
            logvalprint("Settings()", ToString(settings));
        }
        
    public:
        
        using Msgr = Tools::Messenger<Class_T>;

        template<typename A>
        static consteval auto MethodName( const A & tag )
        {
            return Msgr::MethodName(tag);
        }
        
        static consteval auto ClassName()
        {
            return ct_string("OrthoDraw<") + PD_T::ClassName() + ">";
        }
        
    }; // class OrthoDraw
    
} // namespace Knoodle
