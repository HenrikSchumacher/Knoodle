public:

auto Bends_MCF_Default( cref<PD_T> pd, const IntQ auto ext_region)
{
    return this->Bends_MCF<MCF::MCFSimplex>(pd,ext_region);
}

/*!@brief Computes a vector `bends` whose entries are signed integers. For each arc `a` the entry `bends[a]` is the number of 90-degree bends for that arc. Positive numbers mean bends to the left; positive numbers mean bend to the right. The l^1 norm of `bends` subject to the constraints that for each face `f` the sum of bends along bounday arcs of `d` and of the number of corners of `f` have to sum to 4, which corresponds to winding number 1. These constraints are linear, so that this is a linearly constraint and l^1 optimization problem. It is reformulated as linear programming problem and solved with a simplex-based method to obtain a basis solution `bend`. By the structure of this problem, all entries of `bends` are guaranteed to be integers.
 *  This approach is similar to Tamassia, On embedding a graph in the grid with the minimum number of bends. Siam J. Comput. 16 (1987) http://dx.doi.org/10.1137/0216030. The main difference is that we can assume that each vertex in the graph underlying the planar diagram has valence 4. Moreover, we do not use the elaborate formulation as min cost flow problem, which would allow us to use a potentially faster network solver. Instead, we use a CLP, a generic solver for linear problems.
 *
 * @param pd Planar diagram whose bends we want to compute.
 *
 * @param ext_region Specify which face shall be treated as exterior region. If `ext_region < 0` or `ext_region > pd.FaceCount()`, then a face with maximum number of arcs is chosen.
 */

template<typename Solver_T>
Tensor1<Turn_T,Int> Bends_MCF(
    cref<PD_T> pd, const IntQ auto ext_region = -1
)
{
    TOOLS_MAKE_FP_STRICT();
    
    constexpr bool simplexQ = SameQ<Solver_T,MCF::MCFSimplex>;
    constexpr bool relaxivQ = SameQ<Solver_T,MCF::RelaxIV>;
    static_assert(simplexQ || relaxivQ, "");

    constexpr auto tag = ct_string("ComputeVertexCoordinates_Compaction_MCF<") + COND(simplexQ,ct_string("Simplex"),ct_string("RelaxIV")) + ">";
    
    TOOLS_PTIMER(timer,MethodName(tag));
    
    Int ext_region_ = int_cast<Int>(ext_region);
    
    using R = Solver_T::FNumber;
    using I = Solver_T::Index;
            
    {
        // TODO: Replace pd.Arcs().Dim(0) by pd.ArcCount().
        Size_T max_idx = Size_T(2) * static_cast<Size_T>(pd.MaxArcCount());
        
        if( std::cmp_greater( max_idx, std::numeric_limits<I>::max() ) )
        {
            Msgr::eprint(tag, "Too many arcs to fit into type ", TypeName<I>, ".");
            
            return Tensor1<Turn_T,Int>();
        }
    }

    cptr<Int> dA_F = pd.ArcFaces().data();
    
    const I n = Bends_ConCount<I>(pd);
    const I m = Bends_VarCount<I>(pd);
    
    Tensor1<I,I> tails     (m);
    Tensor1<I,I> heads     (m);

    const Int a_count = pd.MaxArcCount();
    
    Int a_counter = 0;
    
    for( Int a = 0; a < a_count; ++a )
    {
        if( !pd.ArcActiveQ(a) ) { continue; };
        
        // right face of a
        const I f_0  = static_cast<I>( dA_F[pd.ToDarc(a,Tail)] );
        // left  face of a
        const I f_1  = static_cast<I>( dA_F[pd.ToDarc(a,Head)] );

        const I di_0 = static_cast<I>( PD_T::ToDarc(a_counter,Tail) );
        const I di_1 = static_cast<I>( PD_T::ToDarc(a_counter,Head) );
        ++a_counter;
        
        // MCF uses 1-based vertex indices!
        
        tails[di_0] = f_1 + I(1);
        heads[di_0] = f_0 + I(1);
        
        tails[di_1] = f_0 + I(1);
        heads[di_1] = f_1 + I(1);
    }

    auto costs      = Bends_ObjectiveVector<R,I>(pd);
    auto capacities = Bends_UpperBoundsOnVariables<R,I>(pd);
    auto demands    = Bends_EqualityConstraintVector<R,I>(pd,ext_region_);
    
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

    Tensor1<R,Int> s ( Int(2) * a_count );

    mcf.MCFGetX(s.data());

    Tensor1<Turn_T,Int> bends ( pd.Arcs().Dim(0) );

    a_counter = 0;
    
    for( Int a = 0; a < a_count; ++a )
    {
        if( pd.ArcActiveQ(a) )
        {
            const Int tail = PD_T::ToDarc(a_counter,Tail);
            const Int head = PD_T::ToDarc(a_counter,Head);
            ++a_counter;
            
            const Turn_T bend = static_cast<Turn_T>(std::round(s[head] - s[tail]));
                
            bends[a] = bend;
        }
        else
        {
            const Turn_T bend = Turn_T(0);
            
            bends[a] = bend;
        }
    }

    return bends;
}
