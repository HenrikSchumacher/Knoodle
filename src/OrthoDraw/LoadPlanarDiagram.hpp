private:


template<bool debugQ = false, bool verboseQ = false>
int LoadPlanarDiagram(
    cref<PD_T> pd,
    const Int exterior_face_
)
{
    constexpr auto tag = ct_string("LoadPlanarDiagram") + "<" + to_ct_string(debugQ) + "," + to_ct_string(verboseQ) + ">";
    
    TOOLS_PTIMER(timer,MethodName(tag));
    
    if( pd.DiagramComponentCount() > Int(1) )
    {
        Msgr::eprint(tag, "Input planar diagram has more than one diagram components. Aborting.");
        return 1;
    }
    
    C_A  = pd.Crossings(); // copy data
    A_C  = pd.Arcs();      // copy data
    
    F_dA = pd.FaceDarcs();
    
    crossing_count = pd.CrossingCount();
    arc_count      = pd.ArcCount();
    
    const Int C_count = pd.MaxCrossingCount();
    const Int A_count = pd.MaxArcCount();
    
    if constexpr ( verboseQ )
    {
        TOOLS_LOGDUMP(C_count);
        TOOLS_LOGDUMP(A_count);
        
        TOOLS_LOGDUMP(crossing_count);
        TOOLS_LOGDUMP(arc_count);
    }
    
    // TODO: Allow more general bend sequences.
    
    exterior_face = int_cast<Int>(exterior_face_);
    
    const Int maximum_face = int_cast<Int>(pd.MaximumFace());
    
    exterior_face = ((exterior_face < Int(0)) || (exterior_face >= F_dA.SublistCount()))
    ? maximum_face
    : exterior_face;
    
    ComputeBends(pd);
    
    if( A_bends.Size() <= Int{0} )
    {
        Msgr::eprint(tag, "Bend optimization failed. Aborting.");
        return 2;
    }
    
    // This counts all vertices and edges, not only the active ones.
    // Beware, this values may be changed later.
    Int V_count = C_count + bend_count;
    Int E_count = A_count + bend_count + (turn_regularizeQ ? bend_count/Int(2) : Int(0) );
    
    // General purpose buffers. May be used in all routines as temporary space.
    V_scratch    = Tensor1<Int,Int> ( Int(2) * V_count );
    E_scratch    = Tensor1<Int,Int> ( Int(2) * E_count );
    
    ComputeCossingOrientation(pd,reinterpret_cast<Dir_T *>(V_scratch.data()),A_bends.data());
    
    switch( settings.layout )
    {
        case Layout_T::Orthogonal: break;
        case Layout_T::Rectangular:
        {
            // We must not switch off turn-regularization; topological ordering cannot mend this.
            // But with turn-regularization on, this is not really going to be a reactangular diagram: some line segments are glued together by virtual edges; and in then these segments cannot be on distinct x- or y-coordinates.
//            turn_regularizeQ = false;
            settings.compaction_method = CompactionMethod_T::TopologicalOrdering;
            MakeRectangular(pd,reinterpret_cast<Dir_T *>(V_scratch.data()),A_bends.data());
            break;
        }
        case Layout_T::NorthEast:
        {
            MakeNorthEast(pd,reinterpret_cast<Dir_T *>(V_scratch.data()),A_bends.data());
            break;
        }
        default: break;
    }
    
    // Compute maximum face size as that will be useful for later allocations.
    // This also gives us the opportunity to recompute the total number of bends; it might have been changed by `MakeRectangular` or `MakeNorthEast` above.
    
    const Int f_count = F_dA.SublistCount();
    
    max_face_size = 0;
    bend_count    = 0;
    
    for( Int f = 0; f < f_count; ++f )
    {
        Int f_size = F_dA.SublistSize(f);
        
        for( auto da : F_dA.Sublist(f) )
        {
            auto [a,d]  = FromDarc(da);
            
            const Int b = int_cast<Int>(Abs(A_bends[a]));
            bend_count += b;
            f_size     += b;
        }
        
        max_face_size = Max(max_face_size, f_size);
    }
    // We counted each bend twice.
    bend_count = bend_count / Turn_T{2};
    
    // This counts all vertices and edges, not only the active ones.
    V_count = C_count + bend_count;
    E_count = A_count + bend_count + (turn_regularizeQ ? bend_count/Int(2) : Int(0) );
    
    // General purpose buffers. May be used in all routines as temporary space.
    // We need reserve some extra space.

    // CAUTION: V_scratch holds C_dir, so we must not erase the data here.
    V_scratch.template RequireSize<true>(Int{2} * V_count);
    E_scratch.template RequireSize<true>(Int{2} * E_count);
    
    vertex_count    = crossing_count + bend_count;
    edge_count      = arc_count      + bend_count;
    
        if constexpr ( verboseQ )
    {
        TOOLS_LOGDUMP(V_count);
        TOOLS_LOGDUMP(E_count);
        TOOLS_LOGDUMP(vertex_count);
        TOOLS_LOGDUMP(edge_count);
        TOOLS_LOGDUMP(bend_count);
    }
    
    V_dE   = VertexContainer_T      ( V_count, Uninitialized );
    E_V    = EdgeContainer_T        ( E_count, Uninitialized );
    
    V_flag = VertexFlagContainer_T  ( V_count, VertexFlag_T::Inactive );
    E_flag = EdgeFlagContainer_T    ( E_count, EdgeFlag_T{0} );
    
    // Needed for turn regularity and for building E_left_dE.
    E_turn = EdgeTurnContainer_T    ( E_count, Turn_T{0} );
    // E_turn(a,Head) = turn between a and E_left_dE(a,Head);
    // E_turn(a,Tail) = turn between a and E_left_dE(a,Tail);
    
    E_dir  = Tensor1<Dir_T,Int>     ( E_count, NoDir );
    E_A    = Tensor1<Int,Int>       ( E_count, Uninitialized );
    
    A_V    = RaggedList<Int,Int>(A_count + Int{1}, E_count + arc_count);
    A_E    = RaggedList<Int,Int>(A_count + Int{1}, E_count );

    cptr<CrossingState_T> C_state = pd.CrossingStates().data();
    
    A_overQ = Tiny::VectorList_AoS<2,bool,Int>(A_count);

    if constexpr ( verboseQ )
    {
        logprint("Assigning vertex flags to crossings.");
    }
    
    // Cycle only over the crossings.
    for( Int c = 0; c < C_count; ++c )
    {
        switch(C_state[c])
        {
            case CrossingState_T::Inactive:
            {
                V_flag[c] = VertexFlag_T::Inactive;
                break;
            }
            case CrossingState_T::LeftHanded:
            {
                V_flag[c] = VertexFlag_T::LeftHanded;
                break;
            }
            case CrossingState_T::RightHanded:
            {
                V_flag[c] = VertexFlag_T::RightHanded;
                break;
            }
            default:
            {
                Msgr::eprint(tag, "Invalid crossing state " + ToString(C_state[c]) +".");
                break;
            }
        }
    }

    if constexpr ( verboseQ ) { logprint("Loading edge flags for arcs."); }
    
    for( Int a = 0; a < A_count; ++a )
    {
        if( !pd.ArcActiveQ(a) ) { continue; }
        
        E_flag (a,Tail) = EdgeActiveMask;
        E_flag (a,Head) = EdgeActiveMask;
        
        A_overQ(a,Tail) = pd.ArcOverQ(a,Tail); // pd needed
        A_overQ(a,Head) = pd.ArcOverQ(a,Head); // pd needed
    }
    
    // From here on we do not need pd itself anymore. But we need the temporarily created C_dir buffer whose initialization requires a pd object (because of DepthFirstSearch).
    
    // Vertices, 0,...,C_count-1 correspond to crossings 0,...,C_count-1. The rest is newly inserted vertices.
    
    V_end = C_count;
    E_end = A_count;
    
    if constexpr ( verboseQ ) { logprint("Subdividing arcs."); }

    cptr<Dir_T> C_dir = reinterpret_cast<Dir_T *>(V_scratch.data());

    for( Int a = 0; a < A_count; ++a )
    {
        if( !EdgeActiveQ(a) )
        {
            A_V.FinishSublist();
            A_E.FinishSublist();
            continue;
        }
        
        const Turn_T b       = A_bends(a);
        const Int    abs_b   = static_cast<Int>(Abs(b));
        const Turn_T sign_b  = Sign<Turn_T>(b);     // bend per turn.
        const Int    c_0     = A_C(a,Tail);
        const Int    c_1     = A_C(a,Head);
        
//        TOOLS_LOGDUMP(a);
//        TOOLS_LOGDUMP(c_0);
//        TOOLS_LOGDUMP(c_1);
        
        // We have to subdivde the arc a into abs_b + 1 edges.

//         |                arc a                  |
//      c_0|        v_1       v_2       v_3        |
//         X-------->+-------->+-------->+-------->X
//         |    a        e_1       e_2       e_3   |c_1
//         |                                       |
        
        Dir_T e_dir = static_cast<Dir_T>(dir_lut[Out][C_A(c_0,Out,Right) == a] + C_dir[c_0]) % Dir_T(4);
        TOOLS_LOGDUMP(e_dir);
        
        A_V.Push(c_0);
        A_E.Push(a);
        
        V_dE(c_0,e_dir) = ToDedge<Head>(a);
        E_dir(a) = e_dir;
        E_A(a) = a;
        
        E_V   (a,Tail) = c_0;
        E_turn(a,Tail) = Turn_T(1);
        
//               |
//            c_0|   e     ?
//               X-------->+--
//               |(*)
//               | +----------------------+
//                                        v
        // We use f for storing the "previous edge".
        Int f = a;
        // We use e for storing the "current edge".
        Int e = a;
        // We use v for storing the tail of the "current edge" e.
        Int v = c_0;
        
        // Inserting additional corners and edges
        for( Int k = 1; k <= abs_b; ++k )
        {
            v = V_end++;
            e = E_end++;
            V_flag[v] = VertexFlag_T::Corner;
            E_flag(e,Tail) = EdgeActiveMask;
            E_flag(e,Head) = EdgeActiveMask;
//                                 + ??
//  sign_b > 0  mean turn left     ^
//                                 |
//                                 | e
//                    ???     f    |
//                     --+-------->+ v
            
            V_dE(v,(e_dir + Dir_T(2)) % Dir_T(4)) = ToDedge<Tail>(f);
            
            e_dir = static_cast<Dir_T>(e_dir + sign_b) % Dir_T(4);
            E_dir(e) = e_dir;
            
            V_dE(v,e_dir) = ToDedge<Head>(e);
            E_A(e) = a;
            A_V.Push(v);
            A_E.Push(e);
            
            E_V   (f,Head) = v;
            E_turn(f,Head) = sign_b;
            
            E_V   (e,Tail) = v;
            E_turn(e,Tail) = -sign_b;

            f = e;
        }
        
        A_V.Push(c_1);
        
//                               | A_left_A(a,Head);
//                     v      (*)|
//                   --+-------->X
//                          e    |c_1
//                               |
        
        V_dE(c_1,(e_dir + UInt(2)) % 4) = ToDedge<Tail>(e);
        
        E_V   (e,Head) = c_1;
        E_turn(e,Head) = Turn_T(1);
        
        A_V.FinishSublist();
        A_E.FinishSublist();
    };
    
    if constexpr ( verboseQ )
    {
        TOOLS_LOGDUMP(V_end);
        TOOLS_LOGDUMP(V_count);
        
        TOOLS_LOGDUMP(A_count);
        TOOLS_LOGDUMP(E_end);
        TOOLS_LOGDUMP(E_count);
        
        TOOLS_LOGDUMP(A_V.SublistCount());
        TOOLS_LOGDUMP(A_E.SublistCount());
    }
    
    if( V_end != V_count )
    {
        Msgr::eprint(tag, "V_end != V_count.");
        TOOLS_LOGDUMP(V_count);
        TOOLS_LOGDUMP(V_end);
    }
    
    if( E_end > E_count )
    {
        Msgr::eprint(tag, "E_end > E_count.");
        TOOLS_LOGDUMP(E_count);
        TOOLS_LOGDUMP(E_end);
    }
    
    if( A_V.SublistCount() != A_count )
    {
        Msgr::eprint(tag, "A_V.SublistCount() != A_count.");
        TOOLS_LOGDUMP(E_count);
        TOOLS_LOGDUMP(A_V.SublistCount());
    }
    
    if( A_E.SublistCount() != A_count )
    {
        Msgr::eprint(tag, "A_E.SublistCount() != A_count.");
        TOOLS_LOGDUMP(E_count);
        TOOLS_LOGDUMP(A_E.SublistCount());
    }
    
    if constexpr ( debugQ )
    {
        logprint("Checking all edges.");
        
        for( Int e = 0; e < E_end; ++e )
        {
            if( EdgeActiveQ(e) )
            {
                this->template CheckEdge<1,true>(e);
            }
            else
            {
                this->template CheckEdge<0,true>(e);
            }
        }
        
        logprint("Checking all vertices.");
        
        for( Int v = 0; v < V_end; ++v )
        {
            if( VertexActiveQ(v) )
            {
                this->template CheckVertex<1,true>(v);
            }
            else
            {
                this->template CheckVertex<0,true>(v);
            }
        }

        if( !this->template CheckEdgeDirections<verboseQ>() )
        {
            Msgr::eprint(tag, "CheckEdgeDirections() failed.");
        }
    }

    // We can compute this only after E_V and V_dE have been computed completed.
    ComputeEdgeLeftDedges();

    {
        const Int da = F_dA.Elements()[ F_dA.Pointers()[exterior_face] ];
        MarkRegionAsExterior( da );
    }
    logprint("J");
    return 0;
}


private:


void ComputeCossingOrientation( cref<PD_T> pd, mptr<Dir_T> C_dir, cptr<Turn_T> bends )
{
    fill_buffer( C_dir, NoDir, C_A.Dim(0));
    
    using DarcNode = PD_T::DarcNode;
    
    // Tell each crossing what its orientation is, relative to the root of the spanning tree of a connected component.
    // This would be hard to parallelize
    pd.DepthFirstSearch(
        [C_dir,bends,/*&C_A,*/this]( cref<DarcNode> A )
        {
            if( A.da == PD_T::Uninitialized )
            {
                C_dir[A.head] = Dir_T(0);
            }
            else
            {
                auto [a,d] = FromDarc(A.da);

                const Int  c_0  = A.tail;
                const Int  c_1  = A.head;
                const bool io_0 = !d;
                const bool lr_0 = (C_A(c_0,io_0,Right) == a);
                
                // Direction where a would leave the standard-oriented port.
                Dir_T dir = dir_lut[io_0][lr_0];
                // Take orientation of c_0 into account.
                dir += C_dir[c_0];
                // Take bends into account.
                dir += (d ? bends[a] : -bends[a]);

                // Arc enters through opposite direction.
                dir += Dir_T(2);
                
                // a_dir % 4 is the port to dock to.
                const bool io_1 = d;
                const bool lr_1 = (C_A(c_1,io_1,Right) == a);

                // Now we have to rotate c_1 by rot so that C_A(c_1,io_1,lr_1) equals a_dir:
                // lut[io_1][lr_1] + C_dir[c_1] == dir mod 4
                
                // The cast to the unsigned type Dir_T is crucial here as the mod-4 operation might not work correctly, otherwise.
                C_dir[c_1] = static_cast<Dir_T>(dir - dir_lut[io_1][lr_1]) % Dir_T(4);
            }
        }
    );
}

void MakeRectangular( cref<PD_T> pd, mptr<Dir_T> C_dir, mptr<Turn_T> bends )
{
    using CrossingMatrix_T = PD_T::C_Arcs_T;
    
    for( Int c = 0; c < pd.MaxCrossingCount(); ++c )
    {
        if( !pd.CrossingActiveQ(c) ) { continue; }
        
        CrossingMatrix_T C = pd.CopyCrossing(c);
        
        const Int   a     = C[Out][Left];
        const bool  overQ = pd.ArcOverQ(a,Tail);
        // To be on the safe side, we mod out 4.
        const Dir_T dir   = static_cast<Dir_T>(C_dir[c] % Dir_T{4});
        
        if( overQ )
        {
            if( (dir != West) && (dir != East) )
            {
                RotateCrossing(C,Turn_T{1},bends);
                C_dir[c] = static_cast<Dir_T>(C_dir[c] + Turn_T{1}) % Dir_T{4};
            }
        }
        else // if( pd.ArcUnderQ<Tail>(a) )
        {
            if( (dir != North) && (dir != South) )
            {
                RotateCrossing(C,Turn_T{1},bends);
                C_dir[c] = static_cast<Dir_T>(C_dir[c] + Turn_T{1}) % Dir_T{4};
            }
        }
        
    }
}

void MakeNorthEast( cref<PD_T> pd, mptr<Dir_T> C_dir, mptr<Turn_T> bends )
{
    using CrossingMatrix_T = PD_T::C_Arcs_T;
    
    for( Int c = 0; c < pd.MaxCrossingCount(); ++c )
    {
        if( !pd.CrossingActiveQ(c) ) { continue; }
        
        CrossingMatrix_T C = pd.CopyCrossing(c);
    
        // To be on the safe side, we mod out 4.
        // This is the direction of the right outgoing arc.
        const Dir_T dir   = static_cast<Dir_T>(C_dir[c] % Dir_T{4});
        
        switch(dir)
        {
            case East:
            {
                // We are happy.
                break;
            }
            case South:
            {
                RotateCrossing(C,Turn_T{1},bends);
                C_dir[c] = static_cast<Dir_T>(C_dir[c] + Turn_T{1}) % Dir_T{4};
                break;
            }
            case West:
            {
                RotateCrossing(C,Turn_T{2},bends);
                C_dir[c] = static_cast<Dir_T>(C_dir[c] + Turn_T{2}) % Dir_T{4};
                break;
            }
            case North:
            {
                RotateCrossing(C,Turn_T{-1},bends);
                C_dir[c] = static_cast<Dir_T>(C_dir[c] + Turn_T{-1}) % Dir_T{4};
                break;
            }
            default:
            {
                Msgr::eprint("MakeNorthEast", "Crossing ", c, " has invalid direction ", C_dir[c], ".");
                break;
            }
        }
    }
}
