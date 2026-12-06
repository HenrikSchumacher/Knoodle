public:

auto Bends_MCF_Default( cref<PD_T> pd, const IntQ auto ext_region)
{
    return this->Bends_MCF<MCF::MCFSimplex>(pd,ext_region);
}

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
    
//    auto A_idx = Bends_ArcIndices(pd);

    const I n = Bends_ConCount<I>(pd);
    const I m = Bends_VarCount<I>(pd);
    
    
//    TOOLS_LOGDUMP(pd.ArcCount());
//    TOOLS_LOGDUMP(pd.MaxArcCount());
//    TOOLS_LOGDUMP(n);
//    TOOLS_LOGDUMP(m);
    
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
        
//        const Int tail = PD_T::ToDarc(a_counter,Tail);
//        const Int head = PD_T::ToDarc(a_counter,Head);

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
            
//            min_bend = Min(min_bend,bend);
//            max_bend = Max(max_bend,bend);
            
            bends[a] = bend;
        }
    }
    
//    TOOLS_LOGDUMP(min_bend);
//    TOOLS_LOGDUMP(max_bend);

    return bends;
}
