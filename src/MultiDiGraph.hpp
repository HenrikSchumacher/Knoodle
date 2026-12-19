#pragma once

namespace Knoodle
{
    // TODO: Make this ready for unsigned integers.

    /*!@brief A class for directed multi-graphs.
     *
     * @tparam VInt_ Integral type for vertex indices.
     *
     * @tparam EInt_ Integral type for edge indices.
     *
     * @tparam Sign_T_ Singed integral type to store signedness information.
     *
     * @tparam parQ_ Whether to use `Parallel_T::Sequential` or `Parallel_T::Parallel` mode. Parallelism is currently not supported. We keep this here for future use.
     */
    
    template<
        typename VInt_   = Int64,
        typename EInt_   = VInt_,
        typename Sign_T_ = Int8,
        Parallel_T parQ_ = Sequential
    >
    class alignas( ObjectAlignment ) MultiDiGraph : public MultiGraphBase<VInt_,EInt_,Sign_T_,parQ_>
    {
        // This implementation is single-threaded only so that many instances of this object can be used in parallel.

    public:
        
        using Base_T            = MultiGraphBase<VInt_,EInt_,Sign_T_,parQ_>;
        using VInt              = Base_T::VInt;
        using EInt              = Base_T::EInt;
        using Sign_T            = Base_T::Sign_T;
        using HeadTail_T        = Base_T::HeadTail_T;
        using Edge_T            = Base_T::Edge_T;
        using EdgeContainer_T   = Base_T::EdgeContainer_T;
        using InOut             = Base_T::InOut;
        using IncidenceMatrix_T = Base_T::IncidenceMatrix_T;
        using IncidenceInt      = Base_T::IncidenceInt;
        
        using Base_T::parQ;
        
        using VV_Vector_T       = Base_T::VV_Vector_T;
        using EE_Vector_T       = Base_T::EE_Vector_T;
        using EV_Vector_T       = Base_T::EV_Vector_T;
        using VE_Vector_T       = Base_T::VE_Vector_T;
        
        template<IntQ Int, bool nonbinQ>
        using SignedMatrix_T = Base_T::template SignedMatrix_T<Int,nonbinQ>;
        
        using Base_T::Tail;
        using Base_T::Head;
        using Base_T::TrivialEdgeFunction;
        using Base_T::UninitializedVertex;
        using Base_T::UninitializedEdge;
        
    protected:
        
        using Base_T::vertex_count;
        using Base_T::edges;
        using Base_T::V_scratch;
        using Base_T::E_scratch;
        
        mutable bool proven_acyclicQ = false;
        mutable bool proven_cyclicQ  = false;
        
    public:
        
        // Default constructor
        MultiDiGraph() = default;
        // Destructor (virtual because of inheritance)
        virtual ~MultiDiGraph() override  = default;
        // Copy constructor
        MultiDiGraph( const MultiDiGraph & other ) = default;
        // Copy assignment operator
        MultiDiGraph & operator=( const MultiDiGraph & other ) = default;
        // Move constructor
        MultiDiGraph( MultiDiGraph && other ) = default;
        // Move assignment operator
        MultiDiGraph & operator=( MultiDiGraph && other ) = default;

        
        // Provide a list of edges in interleaved form.
        template<typename I_0, typename I_1, typename I_2>
        MultiDiGraph(
            const I_0 vertex_count_,
            cptr<I_1> edges_,
            const I_2 edge_count_
        )
        :   Base_T( vertex_count_, edges_, edge_count_ )
        {}
        
        // Provide list of edges in noninterleaved form.
        template<typename I_0, typename I_1>
        MultiDiGraph(
            const I_0 vertex_count_,
            cptr<I_0> tails,
            cptr<I_0> heads,
            const I_1 edge_count_
        )
        :   Base_T( vertex_count_, tails, heads, edge_count_ )
        {}

        // Provide an EdgeContainer_T.
        template<typename I_0>
        MultiDiGraph(
            const I_0 vertex_count_,
            cref<EdgeContainer_T> edges_
        )
        :   Base_T( vertex_count_, edges_ )
        {}
        
        // Provide an EdgeContainer_T. Caution: this destroys the container.
        template<typename I_0>
        MultiDiGraph(
            const I_0 vertex_count_, EdgeContainer_T && edges_
        )
        :   Base_T( vertex_count_, std::move(edges_) )
        {}
        
        // Provide a list of edges by a PairAggregator.
        template<typename I_0, typename I_1>
        MultiDiGraph(
            const I_0 vertex_count_, cref<PairAggregator<I_0,I_0,I_1>> pairs
        )
        :   Base_T( vertex_count_, pairs )
        {}
        
    public:
        
        using Base_T::VertexCount;
        using Base_T::EdgeCount;
        using Base_T::Edges;
        using Base_T::OrientedIncidenceMatrix;
        using Base_T::InIncidenceMatrix;
        using Base_T::OutIncidenceMatrix;
        
        using Base_T::VertexDegree;
        using Base_T::VertexInDegree;
        using Base_T::VertexOutDegree;
        
        using Base_T::VertexDegrees;
        using Base_T::VertexInDegrees;
        using Base_T::VertexOutDegrees;
        
    public:
        
        /*!@brief Compute the signed adjacency matrix.
         *
         * @tparam Scal Signed integral type used for the entries of the matrix.
         */
        template<typename Scal = ToSigned<EInt>>
        cref<Sparse::MatrixCSR<Scal,VInt,EInt,parQ>> AdjacencyMatrix() const
        {
            return this->template DirectedAdjacencyMatrix<Scal>();
        }
        
        /*!@brief Compute the graph Laplacian.
         *
         * @tparam Scal Signed integral type used for the entries of the matrix.
         */
        template<typename Scal = ToSigned<EInt>>
        cref<Sparse::MatrixCSR<Scal,VInt,EInt,parQ>> Laplacian() const
        {
            const std::string tag = std::string("Laplacian<") + TypeName<Scal> + ">";
            
            if(!this->InCacheQ(tag))
            {
                this->SetCache(tag,this->template CreateLaplacian<false,Scal>());
            }
            
            return this->template GetCache<cref<Sparse::MatrixCSR<Scal,VInt,EInt,parQ>>>(tag);
        }
        
        
        /*!@brief Return internal flag that signals whether the graph has been proven to be acyclic.*/
        bool ProvenAcyclicQ() const
        {
            return proven_acyclicQ;
        }
        
        /*!@brief Return internal flag that signals whether the graph has been proven to be cyclic.*/
        bool ProvenCyclicQ() const
        {
            return proven_cyclicQ;
        }

#include "MultiDiGraph/KahnsAlgorithm.hpp"
        
        
    public:
        
        static constexpr std::string MethodName( const std::string & tag )
        {
            return ClassName() + "::" + tag;
        }
                
        static constexpr std::string ClassName()
        {
            return std::string("MultiDiGraph")
                + "<" + TypeName<VInt>
                + "," + TypeName<EInt>
                + "," + TypeName<Sign_T>
                + ">";
        }
        
    };
    
} // namespace Knoodle
