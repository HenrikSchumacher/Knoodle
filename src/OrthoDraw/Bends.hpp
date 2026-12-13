private:

/*!@brief This computes `A_bends`, a vector that holds the number of bends for each arc (positive for turns to the left, negative for turns to the right).*/
void ComputeBends( cref<PD_T> pd )
{
    // TODO: I have to filter out inactive crossings and inactive arcs!
    switch( settings.bend_method )
    {
        case BendMethod_T::Bends_MCF:
        {
            A_bends = this->Bends_MCF_Default(pd,exterior_face);
            break;
        }
        case BendMethod_T::Bends_MCF_Simplex:
        {
            A_bends = this->Bends_MCF<MCF::MCFSimplex>(pd,exterior_face);
            break;
        }
        case BendMethod_T::Bends_MCF_RelaxIV:
        {
            A_bends = this->Bends_MCF<MCF::RelaxIV>(pd,exterior_face);
            break;
        }
#ifdef KNOODLE_USE_CLP
        case BendMethod_T::Bends_CLP:
        {
            A_bends = Bends_CLP(pd,exterior_face);
            break;
        }
#endif // KNOODLE_USE_CLP
        default:
        {
            Msgr::wprint("ComputeBends", "Unknown bend minimization method ", ToString(settings.bend_method), ". Using default (BendMethod_T::Bends_MCF_Simplex).");
            
            A_bends = Bends_MCF_Default(pd,exterior_face);
            break;
        }
    }
    
    if( A_bends.Size() <= Int{0} )
    {
        Msgr::eprint("ComputeBends", "Bend optimization failed. Aborting.");
        return;
    }
    
    if( settings.randomize_bends > 0 )
    {
        RandomizeBends(pd,A_bends.data(),settings.randomize_bends);
    }
    else
    {
        if ( settings.redistribute_bendsQ )
        {
            RedistributeBends(pd,A_bends.data());
        }
    }
    
    bend_count = 0;
    // Prepare vertices and edges.
    for( Int a = 0; a < pd.ArcCount(); ++a )
    {
        if( !pd.ArcActiveQ(a) ) { continue; }
        
        bend_count += Abs(A_bends[a]);
    }
}


void RedistributeBends(
    cref<PD_T> pd,
//    mref<Tensor1<Turn_T,Int>> bends,
    mptr<Turn_T> bends,
    Int iter = Int(0)
)
{
    TOOLS_PTIMER(timer,MethodName("RedistributeBends"));
    
    constexpr Turn_T one = Turn_T(1);
    
    using CrossingMatrix_T = PD_T::C_Arcs_T;
    using TurnMatrix_T     = Tiny::Matrix<2,2,Turn_T,Int>;
    
    Int counter = 0;
    
    const Int c_count = pd.MaxCrossingCount();
    
    for( Int c = 0; c < c_count; ++c )
    {
        if( !pd.CrossingActiveQ(c) ) { continue; }

        CrossingMatrix_T C = pd.CopyCrossing(c);
        
        // We better do not touch Reidemeiter I loops as we would count the bends in a redundant way.
        if( (C(Out,Left ) == C(In,Left )) || (C(Out,Right) == C(In,Right)) )
        {
            continue;
        }
    
        TurnMatrix_T B = {
            { bends[C(Out,Left)], bends[C(Out,Right)] },
            { bends[C(In ,Left)], bends[C(In ,Right)] },
        };
        
        const Turn_T total_bends_before = B.AbsTotal();
        
        Turn_T in_score    = B(In ,Left ) + B(In ,Right) ;
        Turn_T out_score   = B(Out,Left ) + B(Out,Right);
        
        if( in_score >= out_score + Turn_T(3) )
        {
            const Turn_T total_bends_after =
              Abs(B(Out,Left )+one) + Abs(B(Out,Right)+one)
            + Abs(B(In ,Left )-one) + Abs(B(In ,Right)-one);

            if( total_bends_after == total_bends_before)
            {
//                ++bends[C(Out,Left )]; ++bends[C(Out,Right)];
//                --bends[C(In ,Left )]; --bends[C(In ,Right)];
                RotateCrossing(C,Turn_T{-1},bends);
                ++counter;
                continue;
            }
        }
        
        if( in_score + Turn_T(3) <= out_score )
        {
            const Turn_T total_bends_after =
              Abs(B(Out,Left )-one) + Abs(B(Out,Right)-one)
            + Abs(B(In ,Left )+one) + Abs(B(In ,Right)+one);
            
            if( total_bends_after == total_bends_before)
            {
//                --bends[C(Out,Left )]; --bends[C(Out,Right)];
//                ++bends[C(In ,Left )]; ++bends[C(In ,Right)];
                RotateCrossing(C,Turn_T{1},bends);
                ++counter;
                continue;
            }
        }
        
        Turn_T left_score  = B(Out,Left ) - B(In ,Left ) ;
        Turn_T right_score = B(In ,Right) - B(Out,Right);
        
        if( left_score >= right_score + Turn_T(3) )
        {
            const Turn_T total_bends_after =
              Abs(B(Out,Left )-one) + Abs(B(Out,Right)-one)
            + Abs(B(In ,Left )+one) + Abs(B(In ,Right)+one);
            
            if( total_bends_after == total_bends_before)
            {
//                --bends[C(Out,Left )]; --bends[C(Out,Right)];
//                ++bends[C(In ,Left )]; ++bends[C(In ,Right)];
                RotateCrossing(C,Turn_T{1},bends);
                ++counter;
                continue;
            }
        }
        
        if( left_score + Turn_T(3) <= right_score  )
        {
            const Turn_T total_bends_after =
              Abs(B(Out,Left )+one) + Abs(B(Out,Right)+one)
            + Abs(B(In ,Left )-one) + Abs(B(In ,Right)-one);
            
            if( total_bends_after == total_bends_before)
            {
//                ++bends[C(Out,Left )]; ++bends[C(Out,Right)];
//                --bends[C(In ,Left )]; --bends[C(In ,Right)];
                RotateCrossing(C,Turn_T{-1},bends);
                ++counter;
                continue;
            }
        }
    }
    
    if( (iter < 6) && (counter > Int(0)) )
    {
        RedistributeBends(pd,bends,iter+Int(1));
    }
}

void RandomizeBends(
    cref<PD_T> pd,
    mptr<Turn_T> bends,
    int iter_count
)
{
    TOOLS_PTIMER(timer,MethodName("RandomizeBends"));
    
    // We use an `int` here and not Turn_T because has some specific requirements on the type. E.g., Int8 is not allowed. (But Turn_T will typically be a 32- or 64-bit integer.
//    std::uniform_int_distribution<int> dice( -1, 1 );
    
    std::bernoulli_distribution dice;
    
    const Int c_count = pd.MaxCrossingCount();
    
    for( Int c = 0; c < c_count; ++c )
    {
        if( !pd.CrossingActiveQ(c) ) { continue; }

        int x = 0;
        // Quite a waste of random bits...
        for( int iter = 0; iter < iter_count; ++iter )
        {
            x += static_cast<Turn_T>(dice(random_engine));
        }
        
        Turn_T y = static_cast<Turn_T>(x);
        
        RotateCrossing(pd.CopyCrossing(c),y,bends);
//        bends[C(Out,Left )] -= y;
//        bends[C(Out,Right)] -= y;
//        bends[C(In ,Left )] += y;
//        bends[C(In ,Right)] += y;
    }
}


/*!@brief Rotate crossing counter-clockwise by `k` times 90 degrees.*/
static void RotateCrossing( cref<typename PD_T::C_Arcs_T> C, Turn_T k, mptr<Turn_T> bends )
{
    bends[C(Out,Left )] -= k; bends[C(Out,Right)] -= k;
    bends[C(In ,Left )] += k; bends[C(In ,Right)] += k;
}

public:

template<typename S, typename I, typename J>
static Sparse::MatrixCSR<S,I,J,Sequential> Bends_ConstraintMatrix(
    cref<PD_T> pd, cref<Tiny::VectorList_AoS<2,Int,Int>> A_idx
)
{
    cptr<Int> dA_F = pd.ArcFaces().data();
    
    TripleAggregator<I,I,S,J> agg ( J(4) * static_cast<J>(pd.ArcCount()) );
    
    // CAUTION:
    // We assemble the matrix transpose because CLP assumes column-major ordering!
    
    const Int a_count = pd.MaxArcCount();
    
    for( Int a = 0; a < a_count; ++a )
    {
        if( !pd.ArcActiveQ(a) ) { continue; };
        
        // right face of a
        const I f_0  = static_cast<I>( dA_F[PD_T::ToDarc(a,Tail)] );
        // left  face of a
        const I f_1  = static_cast<I>( dA_F[PD_T::ToDarc(a,Head)] );
        
        const I di_0 = static_cast<I>( A_idx(a,0) );
        const I di_1 = static_cast<I>( A_idx(a,1) );
        
        agg.Push( di_0, f_0,  S(1) );
        agg.Push( di_0, f_1, -S(1) );
        agg.Push( di_1, f_0, -S(1) );
        agg.Push( di_1, f_1,  S(1) );
    }
    
    Sparse::MatrixCSR<S,I,J,Sequential> A (
        agg, Bends_VarCount<I>(pd), Bends_ConCount<I>(pd), true, false
    );
    
    return A;
}

template<typename S, typename I>
static Tensor1<S,I> Bends_LowerBoundsOnVariables( cref<PD_T> pd )
{
    // All bends must be nonnegative.
    return Tensor1<S,I>( Bends_VarCount<I>(pd), S(0) );
}

template<typename S, typename I>
static Tensor1<S,I> Bends_UpperBoundsOnVariables( cref<PD_T> pd )
{
    TOOLS_MAKE_FP_STRICT();
    
    // TODO: I have never seen more than 6 bends in an arc. So maybe we can put here some finite value?
    return Tensor1<S,I>( Bends_VarCount<I>(pd), Scalar::Infty<S> );
}

template<typename S, typename I>
static Tensor1<S,I> Bends_EqualityConstraintVector(
    cref<PD_T> pd,
    const Int ext_region = PD_T::Uninitialized
)
{
    Tensor1<S,I> v ( Bends_ConCount<I>(pd) );
    mptr<S> v_ptr = v.data();
    
    auto & F_dA = pd.FaceDarcs();
    
    Int max_f_size = 0;
    Int max_f      = 0;
    
    const Int f_count = F_dA.SublistCount();
    
    for( Int f = 0; f < f_count; ++f )
    {
        const Int f_size = F_dA.SublistSize(f);
        
        if( f_size > max_f_size )
        {
            max_f_size = f_size;
            max_f      = f;
        }
        
        v_ptr[f] = S(4) - S(f_size);
    }
    
    if(
        (ext_region != PD_T::Uninitialized)
        &&
        InIntervalQ(ext_region,Int(0),F_dA.SublistCount())
    )
    {
        v_ptr[ext_region] -= S(8);
    }
    else
    {
        v_ptr[max_f] -= S(8);
    }
    
    return v;
}

template<typename S, typename I>
static Tensor1<S,I> Bends_ObjectiveVector( cref<PD_T> pd )
{
    return Tensor1<S,I>( Bends_VarCount<I>(pd), S(1) );
}


private:

template<typename I>
static I Bends_VarCount( cref<PD_T> pd )
{
    return I(2) * static_cast<I>(pd.ArcCount());
}

template<typename I>
static I Bends_ConCount( cref<PD_T> pd )
{
    return static_cast<I>(pd.FaceCount());
}
