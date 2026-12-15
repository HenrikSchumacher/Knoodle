private:

template<Op op = Op::Id, FloatQ R = Real, IntQ I = Int, IntQ J = Int>
void LevelsConstraintMatrix_CollectTriples(
    cref<PD_T> pd,
    mref<TripleAggregator<I,I,R,J>> agg,
    const I row_offset,
    const I col_offset
) const
{
    [[maybe_unused]] auto tag = [](){ return MethodName("LevelsConstraintMatrix_CollectTriples")
        + "<" + ToString(op)
        + "," + TypeName<R>
        + "," + TypeName<I>
        + "," + TypeName<J>
        + ">"; };
    
    TOOLS_PTIMER(timer,tag());
    
    const Int n = pd.CrossingCount();
    const Int m = pd.ArcCount();
    
    Size_T max_index = ToSize_T(Max(m,n)) + ToSize_T(Max(row_offset,col_offset));
    
    if( !std::in_range<I>(max_index) )
    {
        Msgr::eprint("LevelsConstraintMatrix_CollectTriples", "Type ", TypeName<I>, " is too small to store maximum index = ", max_index, ". Aborting.");
        return;
    }
    
    Size_T nnz = ToSize_T(2 * agg.Size()) + ToSize_T(m);
    
    if( !std::in_range<J>(nnz) )
    {
        Msgr::eprint("LevelsConstraintMatrix_CollectTriples", "Type ", TypeName<J>, " is too small to store number of nonzero elements = ", nnz, ". Aborting.");
        return;
    }
    
    cptr<Int>             C_arcs  = pd.Crossings().data();
    cptr<CrossingState_T> C_state = pd.CrossingStates().data();
    cptr<Int>             A_pos   = pd.ArcPositions().data();
    
    const Int C_count = pd.MaxCrossingCount();
    
    I c_pos = 0;
    
    for( Int c = 0; c < C_count; ++c )
    {
        if( !pd.CrossingActiveQ(c) ) { continue; }
        
        const Int a_0 = C_arcs[Int(4) * c         ];
        const Int a_1 = C_arcs[Int(4) * c + Int(1)];

        const I a_0_pos = static_cast<I>(A_pos[a_0]);
        const I a_1_pos = static_cast<I>(A_pos[a_1]);
                                  
        const R s = static_cast<R>(ToUnderlying(C_state[c]));
        
        /*  Case: right-handed.
         *
         *      a_0     a_1
         *        ^     ^
         *         \   /
         *          \ /
         *           /
         *          / \
         *         /   \
         *        /     \
         *
         * If s == 1 (right-handed), then the levels `x` have to satisfy the following inequalities:
         *   x[a_1] >= x[a_0] + 1
         * - x[a_0] + x[a_1] >= 1
         *   x[a_0] - x[a_1] <= -1
         */
        
        if constexpr ( TransposedQ(op) )
        {
            const I col = int_cast<I>(c_pos + col_offset);
            
            agg.Push( a_0_pos + row_offset, col,  s );
            agg.Push( a_1_pos + row_offset, col, -s );
        }
        else
        {
            const I row = int_cast<I>(c_pos + row_offset);
            
            agg.Push( row, a_0_pos + col_offset,  s );
            agg.Push( row, a_1_pos + col_offset, -s );
        }
        
        ++c_pos;
    }
}

public:

template<FloatQ R = Real, IntQ I = Int, IntQ J = Int>
Sparse::MatrixCSR<R,I,J,Sequential> LevelsConstraintMatrix( cref<PD_T> pd ) const
{
    const I n = int_cast<I>(pd.CrossingCount());
    const I m = int_cast<I>(pd.ArcCount());
    
    TripleAggregator<I,I,R,J> agg( J(2) * n );
    
    LevelsConstraintMatrix_CollectTriples<Op::Id>( pd, agg, I(0), I(0) );
    
    return { agg, n, m, I(1), true, false };
}
