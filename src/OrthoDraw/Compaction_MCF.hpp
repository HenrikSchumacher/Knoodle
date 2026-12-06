public:

void ComputeVertexCoordinates_Compaction_MCF_Default()
{
    this->template ComputeVertexCoordinates_Compaction_MCF<MCF::MCFSimplex>();
}

template<typename Solver_T>
void ComputeVertexCoordinates_Compaction_MCF()
{
    constexpr bool simplexQ = SameQ<Solver_T,MCF::MCFSimplex>;
    constexpr bool relaxivQ = SameQ<Solver_T,MCF::RelaxIV>;
    static_assert(simplexQ || relaxivQ, "");
    
    [[maybe_unused]] constexpr auto tag = ct_string("ComputeVertexCoordinates_Compaction_MCF<") + COND(simplexQ,ct_string("Simplex"),ct_string("RelaxIV")) + ">";
    
    TOOLS_PTIMER(timer,MethodName(tag));
    
    Tensor1<Int,Int> x = this->template Compaction_MCF<Solver_T>( Dv(), DvEdgeCosts() );
    Tensor1<Int,Int> y = this->template Compaction_MCF<Solver_T>( Dh(), DhEdgeCosts() );
    
    ComputeVertexCoordinates(x,y);
}


private:

template<typename Solver_T>
Tensor1<Int,Int> Compaction_MCF( cref<DiGraph_T> D, cref<Tensor1<Cost_T,Int>> edge_costs )
{
    TOOLS_MAKE_FP_STRICT();
    
    constexpr bool simplexQ = SameQ<Solver_T,MCF::MCFSimplex>;
    constexpr bool relaxivQ = SameQ<Solver_T,MCF::RelaxIV>;
    static_assert(simplexQ || relaxivQ, "");
    
    using R = Solver_T::FNumber;
    using I = Solver_T::Index;
    
    constexpr auto tag = ct_string("ComputeVertexCoordinates_Compaction_MCF<") + COND(simplexQ,ct_string("Simplex"),ct_string("RelaxIV")) + ">";
    
    TOOLS_PTIMER(timer,MethodName(tag));

    {
        Size_T max_idx = Max(static_cast<Size_T>(D.VertexCount()),static_cast<Size_T>(D.EdgeCount()));
        
        if( std::cmp_greater( max_idx, std::numeric_limits<I>::max() ) )
        {
            Msgr::eprint(tag, "Too many arcs to fit into type ", TypeName<I>, ".");
            
            return Tensor1<Int,Int>();
        }
    }
    
    const I n = static_cast<I>(D.VertexCount());
    const I m = static_cast<I>(D.EdgeCount());
    
    // The length minimization problem we want to solve is a minimum cost tension problem (MCT).
    // Its dual problem (in the LP sense) is a minimum cost flow problem (MCF).
    // We use MCFSimplex_T to solve this MCF problem; then MCFSimplex_T::MCFGetPi returns the dual solution.
    
    
//    Tensor1<R,I> capacities(m,Scalar::Infty<R>);
    
    Tensor1<R,I> capacities(m,static_cast<R>(Scalar::Max<Int>/Int{2}));
    Tensor1<I,I> tails     (m);
    Tensor1<I,I> heads     (m);
    Tensor1<R,I> costs     (m);
    Tensor1<R,I> demands   (n,R(0));
    
//    TOOLS_LOGDUMP(n);
//    TOOLS_LOGDUMP(m);
    
    // We use the edges of graph D, not of the OrthoDraw object itself. So we do not have to filter out deactivated edges.
    const auto & edges = D.Edges();
    
//    TOOLS_LOGDUMP(edges);
//    TOOLS_LOGDUMP(E_flag);
    
    for( I e = 0; e < m; ++e )
    {
        const I t = static_cast<I>(edges(e,I(0)));
        const I h = static_cast<I>(edges(e,I(1)));
        
        // MCFClass uses 1-based indexing.
        tails[e]  = t + I(1);
        heads[e]  = h + I(1);
        costs[e] = -1;
        
        const R primal_cost = static_cast<R>(edge_costs[e]);
        
        demands[t] -= primal_cost;
        demands[h] += primal_cost;
    }

//    TOOLS_LOGDUMP(tails.MinMax());
//    TOOLS_LOGDUMP(heads.MinMax());
//    TOOLS_LOGDUMP(tails);
//    TOOLS_LOGDUMP(heads);
//    TOOLS_LOGDUMP(costs);
//    TOOLS_LOGDUMP(capacities);
//    TOOLS_LOGDUMP(demands);
    
    Solver_T mcf (n,m);
    
    {
        TOOLS_MAKE_FP_STRICT()
        mcf.LoadNet(
            n, // maximal number of vertices
            m, // maximal number of edges
            n, // current number of vertices
            m, // current number of edges
            capacities.data(),
            costs.data(),
            demands.data(),
            tails.data(),
            heads.data()
        );
        
        mcf.SolveMCF();
    }
        
    Tensor1<R,Int> potentials (D.VertexCount());

    mcf.MCFGetPi(potentials.data());
    
    const R max_potential = potentials.Max();
    
    Tensor1<Int,Int> z (D.VertexCount());
    
    for( Int v = 0; v < D.VertexCount(); ++v )
    {
        z[v] = static_cast<Int>( std::round(max_potential - potentials[v]) );
    }
    
    return z;
}
