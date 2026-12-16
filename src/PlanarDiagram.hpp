#pragma  once

// Undecided on whether the scratch buffers help or not.
#define PD_ALLOCATE_SCRATCH

#ifdef KNOODLE_USE_BOOST_PLANARITY
#include <boost/graph/adjacency_list.hpp>
#include <boost/graph/boyer_myrvold_planar_test.hpp>
#endif

namespace Knoodle
{
    /*!@brief A class for storing and manipulating planar diagrams
     *
     * This class stores a conventional planar diagram with additional _color_ information for each arc. This color information is irrelevent for knots, but for links it is crucial for correctly tracing _disconnect_ operations, i.e., splitting connected sums. This color information persists through all safe operations (i.e., not marked as UNSAFE). Thus, to undo such a disconnect, one simply has to connect-sum all link components of the same color. Such decompositions are handled by `PlanarDiagramComplex`, which is an aggregate of one or more `PlanarDiagram`s.
     *
     * The diagram stored in an instance of `PlanarDiagram` can be connected or disconnected.
     * An unlink in form of a loop with zero crossings can be representet by a special state of `PlanarDiagram`, which we call an _anello_.
     *
     * If no color information is submitted, the constructors will color the arcs automatically in a consistent way: each arc gets the color of its link component, and each link components gets its own color that is different from all others'.
     *
     * Some public class methods are marked as **UNSAFE** because they may alter the topological class of the represented link. For users who want to use modify a `PlanarDiagram` nonetheless, we provide a locking mechanism: Per default every new created diagram is _locked_. The state of the lock can be queried with `LockedQ()`. The user may use `Unlock()` to unlock and `Lock()` to lock again. Alternatively, a RAII-style scoped lock can be obtained by initializing a `ScopedUnlock` object:
     *
     *     ScopedUnlock unlocker (pd);
     *
     * The lock will remain active for the life time of `unlocker` (unless it is altered by `Lock`/`Unlock` or by another instance `ScopedUnlock`. When destructed, `unlocker` resets the lock state of `pd` to the state it had when `unlocker` was created.
     *
     * @tparam Int_ Integral type used for all sorts of indices. Needs to be big enough to store the number of arcs and then some. Best to give it 3-4 extra bits.
     */
    
    template<IntQ Int_ = Int64>
    class PlanarDiagram final : public CachedObject<1,0,0,0>
    {
        
    public:
        
        static constexpr bool countQ = false;
        static constexpr bool debugQ = false;
        
#ifdef PD_ALLOCATE_SCRATCH
        static constexpr bool scratchQ = true;
#else
        static constexpr bool scratchQ = false;
#endif
        
        /*!@brief Type used for indices of crossings and arcs.*/
        using Int                       = Int_;
        /*!@brief The unsigned type corresponding to `Int`.*/
        using UInt                      = ToUnsigned<Int>;
        
        using Base_T                    = CachedObject<1,0,0,0>;
        using Class_T                   = PlanarDiagram;
        
        /*!@brief Alias for `PlanarDiagram`.*/
        using PD_T                      = PlanarDiagram;
        using PD_List_T                 = std::vector<PD_T>;
        
        /*!@brief Container to store crossings. It essentially behaves like a tensor of dimensions `{CrossingCount(),2,2}`.*/
        using CrossingContainer_T       = Tiny::MatrixList_AoS<2,2,Int,Int>;
        /*!@brief Container to store arcs. It essentially behaves like a matrix of dimensions `{ArcCount(),2}`.*/
        using ArcContainer_T            = Tiny::VectorList_AoS<2,  Int,Int>;
        
        using ColorCounts_T             = AssociativeContainer<Int,Int>;
        using C_Arcs_T                  = Tiny::Matrix<2,2,Int,Int>;
        using A_Cross_T                 = Tiny::Vector<2,Int,Int>;
        
        /*!@brief Container to store states of all crossings. It essentially behaves like a vector of length `CrossingCount()`.*/
        using CrossingStateContainer_T  = Tensor1<CrossingState_T,Int>;
        /*!@brief Container to store states of all arcs. It essentially behaves like a vector of length `ArcCount()`.*/
        using ArcStateContainer_T       = Tensor1<ArcState_T,Int>;
        /*!@brief Container to store colors of all arcs. It essentially behaves like a vector of length `ArcCount()`.*/
        using ArcColorContainer_T       = Tensor1<Int,Int>;
        
        using MultiGraph_T              = MultiGraph<Int,Int,Int8,Sequential>;
        using ComponentMatrix_T         = MultiGraph_T::ComponentMatrix_T;
        
        friend class PlanarDiagramComplex<Int>;
        
        /*!@brief Alias for `PlanarDiagramComplex`.*/
        using PDC_T = PlanarDiagramComplex<Int>;
        
        friend class LoopRemover<Int>;
//        friend class ArcCrawler<Int>;
        friend class ArcSimplifier<Int,0,true >;
        friend class ArcSimplifier<Int,1,true >;
        friend class ArcSimplifier<Int,2,true >;
        friend class ArcSimplifier<Int,3,true >;
        friend class ArcSimplifier<Int,4,true >;

        friend class PassSimplifier<Int>;

        // Downstream middle-strand rerouting pass; see
        // handoff/middle-strand-simplifier-friend-access/.
        friend class MiddleStrandSimplifier<Int>;

        using HeadTail_T = bool;
        
        static constexpr HeadTail_T Tail  = 0;
        static constexpr HeadTail_T Head  = 1;
        
        static constexpr bool Left  = 0;
        static constexpr bool Right = 1;
        static constexpr bool Out   = 0;
        static constexpr bool In    = 1;
        
        static constexpr Int Uninitialized = SignedIntQ<Int> ? Int(-1): std::numeric_limits<Int>::max();
        
        static constexpr Int DoNotVisit = Uninitialized - Int(1);
        
        // For the faces I need at least one invalid value that is different from `Uninitialized`. So we consider `(Uninitialized - 1)` as another invalid index. If `Int` is unsigned, some special precaution has to be taken.
        
        static constexpr Int MaxValidIndex = SignedIntQ<Int> ? std::numeric_limits<Int>::max() : std::numeric_limits<Int>::max() - Int(2);
        
        /*!@brief Check whether an index is valid.
         */
        static constexpr bool ValidIndexQ( const Int i )
        {
//            logprint("ValidIndexQ(" + ToString(i) + ")");
            if constexpr ( SignedIntQ<Int> )
            {
                return (i >= Int(0));
            }
            else
            {
                return (i <= MaxValidIndex);
            }
        }
        
        /*!@brief Return the value that signals an uninitialized index.*/
        static constexpr Int UninitializedIndex()
        {
            return Uninitialized;
        }
        
        
        static constexpr Int InvalidColor = Uninitialized;
        
    protected:
        
        // Class data members
        
        Int crossing_count      = 0;
        Int arc_count           = 0;
        Int max_crossing_count  = 0;
        Int max_arc_count       = 0;
        
        // Exposed to user via Crossings().
        CrossingContainer_T      C_arcs;
        // Exposed to user via CrossingStates().
        CrossingStateContainer_T C_state;
#ifdef PD_ALLOCATE_SCRATCH
        // Some multi-purpose scratch buffers.
        mutable Tensor1<Int,Int> C_scratch;
#endif
        // Exposed to user via Arcs().
        ArcContainer_T           A_cross;
        // Exposed to user via ArcStates().
        ArcStateContainer_T      A_state;
        // Exposed to user via ArcColors().
        ArcColorContainer_T      A_color;
#ifdef PD_ALLOCATE_SCRATCH
        // Some multi-purpose scratch buffers.
        mutable Tensor1<Int,Int> A_scratch;
#endif
        
        mutable Int last_color_deactivated = Uninitialized;
        mutable Int c_search_ptr = 0;
        mutable Int a_search_ptr = 0;
        bool proven_minimalQ     = false;
        
        // No unsafe operations can be performed while this flag is set to `true`.
        bool lockedQ             = true;
        
    public:
  
        // Default constructor
        PlanarDiagram() = default;
        // Destructor (virtual because of inheritance)
        virtual ~PlanarDiagram() override = default;
        // Copy constructor
        PlanarDiagram( const PlanarDiagram & other ) = default;
        // Copy assignment operator
        PlanarDiagram & operator=( const PlanarDiagram & other ) = default;
        // Move constructor
        PlanarDiagram( PlanarDiagram && other ) noexcept = default;
        // Move assignment operator
        PlanarDiagram & operator=( PlanarDiagram && other ) noexcept  = default;
 
    public:
        /*!@brief This constructor is supposed to only allocate and initialize as invalid diagram */
        
        template<IntQ ExtInt>
        PlanarDiagram( const ExtInt max_crossing_count_ )
        : crossing_count     { Int(0)                                          }
        , arc_count          { Int(0)                                          }
        , max_crossing_count { int_cast<Int>(max_crossing_count_)              }
        , max_arc_count      { Int(Int(2) * max_crossing_count)                }
        , C_arcs             { max_crossing_count, Uninitialized               }
        , C_state            { max_crossing_count, CrossingState_T::Inactive   }
#ifdef PD_ALLOCATE_SCRATCH
        , C_scratch          { max_crossing_count                              }
#endif
        , A_cross            { max_arc_count,      Uninitialized               }
        , A_state            { max_arc_count,      ArcState_T::Inactive        }
        , A_color            { max_arc_count,      Uninitialized               }
#ifdef PD_ALLOCATE_SCRATCH
        , A_scratch          { max_arc_count                                   }
#endif
        {
            // needs to know all member variables
        }
        
    private:
        
        /*!@brief This constructor is supposed to only allocate all relevant buffers.
         *  Data has to be filled in manually. Only for internal use.
         */
        
        template<IntQ ExtInt>
        PlanarDiagram( const ExtInt max_crossing_count_, bool dummy )
        : crossing_count     { Int(0)                                          }
        , arc_count          { Int(0)                                          }
        , max_crossing_count { int_cast<Int>(max_crossing_count_)              }
        , max_arc_count      { Int(Int(2) * max_crossing_count)                }
        , C_arcs             { max_crossing_count                              }
        , C_state            { max_crossing_count                              }
#ifdef PD_ALLOCATE_SCRATCH
        , C_scratch          { max_crossing_count                              }
#endif
        , A_cross            { max_arc_count                                   }
        , A_state            { max_arc_count                                   }
        , A_color            { max_arc_count                                   }
#ifdef PD_ALLOCATE_SCRATCH
        , A_scratch          { max_arc_count                                   }
#endif
        {
            // needs to know all member variables
            (void)dummy;
        }

    public:
        
        /*!@brief Construct PlanarDiagram from internal data.
         */
        
        template<IntQ ExtInt, typename ExtInt2, typename ExtInt3, IntQ ExtInt4, IntQ ExtInt5>
        PlanarDiagram(
            const ExtInt  crossing_count_,
            cptr<ExtInt>  crossings,
            cptr<ExtInt2> crossing_states,
            cptr<ExtInt>  arcs,
            cptr<ExtInt3> arc_states,
            cptr<ExtInt4> arc_colors,
            const ExtInt5 last_color_deactivated_,
            const bool proven_minimalQ_ = false,
            const bool compressQ = false
        )
        :   PlanarDiagram( crossing_count_, true ) // Allocate, but do not fill.
        {
            // needs to know all member variables
            
            static_assert(IntQ<ExtInt2>||SameQ<ExtInt2,CrossingState_T>,"");
            static_assert(IntQ<ExtInt3>||SameQ<ExtInt3,ArcState_T>,"");
            
            last_color_deactivated = int_cast<Int>(last_color_deactivated_);
            proven_minimalQ = proven_minimalQ_;
            
            if( max_crossing_count == Int(0) )
            {
                if( proven_minimalQ && (last_color_deactivated != Uninitialized) )
                {
                    *this = Unknot(last_color_deactivated);
                    return;
                }
                else
                {
                    *this = InvalidDiagram();
                    return;
                }
            }
            
            C_arcs .Read(crossings);
            C_state.Read(crossing_states);
            A_cross.Read(arcs);
            A_state.Read(arc_states);
            A_color.Read(arc_colors);
            
            crossing_count       = CountActiveCrossings();
            arc_count            = CountActiveArcs();
            
            if( (crossing_count == 0)
                && proven_minimalQ
                && (last_color_deactivated != Uninitialized)
            )
            {
                *this = Unknot(last_color_deactivated);
                return;
            }
            
            if( compressQ )
            {
                // We don't want recoloring of arcs; we want to use the input colors.
                this->template Compress_Private<false>();
            }
        }
        
        /*!@brief Construct PlanarDiagram from internal data without colors.
         */
        
        template<IntQ ExtInt, typename ExtInt2, typename ExtInt3>
        PlanarDiagram(
            const ExtInt  crossing_count_,
            cptr<ExtInt>  crossings,
            cptr<ExtInt2> crossing_states,
            cptr<ExtInt>  arcs,
            cptr<ExtInt3> arc_states,
            const bool proven_minimalQ_ = false,
            const bool compressQ = false
        )
        :   PlanarDiagram( crossing_count_, true ) // Allocate, but do not fill.
        {
            // needs to know all member variables
            
            static_assert(IntQ<ExtInt2>||SameQ<ExtInt2,CrossingState_T>,"");
            static_assert(IntQ<ExtInt3>||SameQ<ExtInt3,ArcState_T>,"");
            
            proven_minimalQ = proven_minimalQ_;
            
            if( max_crossing_count == Int(0) )
            {
                if( proven_minimalQ )
                {
                    eprint(ClassName()+"(): input identifies this as an unknot, but the color information is missing. Use a different constructor.");
                    *this = InvalidDiagram();
                    return;
                }
                else
                {
                    *this = InvalidDiagram();
                    return;
                }
            }
            
            C_arcs .Read(crossings);
            C_state.Read(crossing_states);
            A_cross.Read(arcs);
            A_state.Read(arc_states);

            crossing_count       = CountActiveCrossings();
            arc_count            = CountActiveArcs();
            
            if( (crossing_count == 0) && proven_minimalQ )
            {
                eprint(ClassName()+"(): input identifies this as an unknot, but the color information is missing. Use a different constructor.");
                *this = InvalidDiagram();
                return;
            }
            
            if( compressQ )
            {
                this->template Compress_Private<true>();
            }
            else
            {
                ComputeArcColors_Private();
            }
        }
        
        
        
        /*!@brief Create a new planar diagram with a copy of this one, but with the internal buffers large enough for at least `new_max_crossing_count` crossings. Caches will be cleared. */
        PD_T CreateEnlarged( const Int new_max_crossing_count ) const
        {
            // needs to know all member variables
            
            PD_T pd ( new_max_crossing_count, true );  // Allocate, but do not fill.
            
            pd.crossing_count = crossing_count;
            pd.arc_count      = arc_count;
            
            const Int n       = max_crossing_count;
            const Int n_new   = Max(n,pd.MaxCrossingCount());
            
            const Int m       = max_arc_count;
            const Int m_new   = Max(m,pd.MaxArcCount());
            
            C_arcs.Write( pd.C_arcs.data()   );
            fill_buffer( pd.C_arcs.data(n) , Uninitialized            , Int(4) * (n_new - n) );
            
            C_state.Write( pd.C_state.data() );
            fill_buffer( pd.C_state.data(n), CrossingState_T::Inactive, Int(1) * (n_new - n) );
            
            A_cross.Write( pd.A_cross.data() );
            fill_buffer( pd.A_cross.data(m), Uninitialized            , Int(2) * (m_new - m) );
            
            A_state.Write( pd.A_state.data() );
            fill_buffer( pd.A_state.data(m), ArcState_T::Inactive     , Int(1) * (m_new - m) );
            
            A_color.Write( pd.A_color.data() );
            fill_buffer( pd.A_color.data(m), Uninitialized            , Int(1) * (m_new - m) );
            
            pd.last_color_deactivated = last_color_deactivated;
            pd.proven_minimalQ = proven_minimalQ;
            
            // This guarantees that we will find free space very quickly.
            pd.c_search_ptr = max_crossing_count;
            pd.a_search_ptr = max_arc_count;
            
            return pd;
        }
        
        /*!@brief Resize internal buffers to make room for at least `new_max_crossing_count` crossings. Caches will be cleared.
         */
        void RequireCrossingCount( const Int new_max_crossing_count, bool double_sizeQ = false )
        {
            if( max_crossing_count < new_max_crossing_count )
            {
                bool unlockedQ = !(this->LockedQ());

                (*this) = CreateEnlarged( (double_sizeQ ? Int(2) * new_max_crossing_count : new_max_crossing_count )  );
                
                if( unlockedQ ) { this->Unlock(); }
            }
        }
        
        
        /*!@brief Make a copy without copying cache. */
        PD_T CachelessCopy() const
        {
            return CreateEnlarged( max_crossing_count );
        }
        
    public:

#include "PlanarDiagram/Lock.hpp"
#include "PlanarDiagram/FromEmbeddings.hpp"
        
#include "PlanarDiagram/Crossings.hpp"
#include "PlanarDiagram/Arcs.hpp"
#include "PlanarDiagram/Darcs.hpp"
#include "PlanarDiagram/Checks.hpp"
        
#include "PlanarDiagram/Traverse.hpp"
#include "PlanarDiagram/LinkComponents.hpp"
#include "PlanarDiagram/Color.hpp"
#include "PlanarDiagram/DiagramComponents.hpp"
#include "PlanarDiagram/StandardDiagrams.hpp"

#include "PlanarDiagram/Compress.hpp"
#include "PlanarDiagram/Reconnect.hpp"
#include "PlanarDiagram/Modify.hpp"

#include "PlanarDiagram/PDCode.hpp"
#include "PlanarDiagram/GaussCode.hpp"
#include "PlanarDiagram/LongMacLeodCode.hpp"
#include "PlanarDiagram/MacLeodCode_Conversion.hpp"
#include "PlanarDiagram/MacLeodCode.hpp"
#include "PlanarDiagram/JenkinsCode.hpp"
        
#include "PlanarDiagram/Faces.hpp"
#include "PlanarDiagram/Certificates.hpp"
#include "PlanarDiagram/Strands.hpp"


#include "PlanarDiagram/ResolveCrossing.hpp"
#include "PlanarDiagram/KauffmanSplit.hpp"
//#include "PlanarDiagram/VerticalSummandQ.hpp"
        
#include "PlanarDiagram/DepthFirstSearch.hpp"
//#include "PlanarDiagram/SpanningForest.hpp"
        

#include "PlanarDiagram/Relabel.hpp"
#include "PlanarDiagram/Subdiagram.hpp"
        
#ifdef KNOODLE_USE_BOOST_PLANARITY
#include "PlanarDiagram/Planarity.hpp"
#endif
        
#include "PlanarDiagram/ToFile.hpp"
#include "PlanarDiagram/FromFile.hpp"
        
    public:
        
        /*!@brief The color of the last edge that was deactivated. For an unlink, it should return its color.*/
        Int LastColorDeactivated() const
        {
            return last_color_deactivated;
        }
        
        /*!@brief Return the internal flag that signals whether this diagram has been proven to be minimal. (Several routines terminate early if this returns true.) */
        bool ProvenMinimalQ() const
        {
            return proven_minimalQ;
        }
        
        /*!@brief Whether this is an ring-shaped unlink. (Internally it consists of 0 arcs.) */
        bool AnelloQ() const
        {
            return (proven_minimalQ && (crossing_count <= Int(0)) && ValidIndexQ(last_color_deactivated));
        }
        
        /*!@brief Whether this is an farfalla-shaped unlink. (Internally it consists of 1 crossing and two arcs.) */
        bool FarfallaQ() const
        {
            return (crossing_count == Int(1));
        }
        
        /*!@brief Whether this is an an anello or a farfalla. */
        bool ProvenUnknotQ() const
        {
            return AnelloQ() || FarfallaQ();
        }
        
        /*!@brief Whether this is a Hopf-link with two crossings. */
        bool ProvenHopfLinkQ() const
        {
            return proven_minimalQ && (crossing_count == Int(2)) && (LinkComponentCount() == Int(2));
        }
        
        /*!@brief Whether this is a trefoil with three crossings. */
        bool ProvenTrefoilQ() const
        {
            return proven_minimalQ && (crossing_count == Int(3)) && (LinkComponentCount() == Int(1));
        }
        
        /*!@brief Whether this is a figure-eight know with 4 crossings. */
        bool ProvenFigureEightQ() const
        {
            return proven_minimalQ && (crossing_count == Int(4)) && (LinkComponentCount() == Int(1));
        }

        /*!@brief Return true if and only if the crossing count is 0 and if there is no valid color stored for the last deactivated arc.*/
        bool InvalidQ() const
        {
            return (crossing_count == Int(0)) && !ValidIndexQ(last_color_deactivated);
        }
        
        /*!@brief Return true if and only if not invalid.*/
        bool ValidQ() const
        {
            return !InvalidQ();
        }
        
    private:
        
        /*!@brief Turn the diagram that will be recognized as invalid in the sense that `InvalidQ()` returns true without deallocation. This way the memory can be used for something else.
         
           All crossings and arcs are explicitly set to inactive a search pointers are set to that modifying routines can still work with this cleared object.
         */
        void Reset_Private()
        {
            // needs to know all member variables
            
            crossing_count = Int(0);
            arc_count = Int(0);
            last_color_deactivated = InvalidColor;
            
            C_state.Fill(CrossingState_T::Inactive);
            A_state.Fill(ArcState_T::Inactive);
            
            c_search_ptr    = 0;
            a_search_ptr    = 0;
            proven_minimalQ = false;
        }
        
    public:
        
        
        /*!@brief Move the internal search pointer to the first next inactive crossing and returns its index.*/
        Int NextInactiveCrossing() const
        {
            if( crossing_count >= max_crossing_count ) { return Uninitialized; }
            
            while( CrossingActiveQ(c_search_ptr) )
            {
                ++c_search_ptr;
                
                if( c_search_ptr >= max_crossing_count ) { c_search_ptr = 0; }
            }
            
            return c_search_ptr;
        }
        
        /*!@brief Move the internal search pointer to the first next inactive arc and returns its index.*/
        Int NextInactiveArc() const
        {
            if( arc_count >= max_arc_count ) { return Uninitialized; }
            
            while( ArcActiveQ(a_search_ptr) )
            {
                ++a_search_ptr;
                
                if( a_search_ptr >= max_arc_count ) { a_search_ptr = 0; }
            }
            
            return a_search_ptr;
        }
        
    public:
        
        /*!@brief Set all entries of all deactivated crossings and arcs to `Uninitialized`.*/
        void CleanseDeactivated()
        {
            for( Int c = 0; c < max_crossing_count; ++c )
            {
                if( !CrossingActiveQ(c) )
                {
                    fill_buffer<4>(C_arcs.data(c),Uninitialized);
                }
            }
            
            for( Int a = 0; a < max_arc_count; ++a )
            {
                if( !ArcActiveQ(a) )
                {
                    fill_buffer<2>(A_cross.data(a),Uninitialized);
                }
            }
        }
        
        /*!@brief Compute the writhe = number of right-handed crossings - number of left-handed crossings.*/
        ToSigned<Int> Writhe() const
        {
            ToSigned<Int> writhe = 0;
            
            for( Int c = 0; c < max_crossing_count; ++c )
            {
                if( CrossingRightHandedQ(c) )
                {
                    ++writhe;
                }
                else if ( CrossingLeftHandedQ(c) )
                {
                    --writhe;
                }
            }
            
            return writhe;
        }

        /*!@brief Compute the Euler charactersitic of the planar diagram.*/
        Int EulerCharacteristic() const
        {
            TOOLS_PTIMER(timer,MethodName("EulerCharacteristic"));
            return CrossingCount() - ArcCount() + FaceCount();
        }

//        template<bool verboseQ = true>
//        bool EulerCharacteristicValidQ() const
//        {
//            TOOLS_PTIMER(timer,MethodName("EulerCharacteristicValidQ"));
//            const Int euler_char  = EulerCharacteristic();
//            const Int euler_char0 = Int(2) * DiagramComponentCount();
//
//            const bool validQ = (euler_char == euler_char0);
//
//            if constexpr ( verboseQ )
//            {
//                if( !validQ )
//                {
//                    wprint(ClassName()+"::EulerCharacteristicValidQ: Computed Euler characteristic is " + ToString(euler_char) + " != 2 * DiagramComponentCount() = " + ToString(euler_char0) + ". The processed diagram cannot be planar.");
//                }
//            }
//
//            return validQ;
//        }
        
    private:
        
        /*!@brief Apply a reflection and/or reversal. This method works in-place.*/
        void ChiralityTransform_Private( const bool mirrorQ, const bool reverseQ )
        {
            if( !mirrorQ && !reverseQ )
            {
                return;
            }
            
            ClearCache();
            
            const bool i0 = reverseQ;
            const bool i1 = !reverseQ;
            
            const bool j0 = (mirrorQ != reverseQ);
            const bool j1 = (mirrorQ == reverseQ);
            
            for( Int c = 0; c < max_crossing_count; ++c )
            {
                const C_Arcs_T C = CopyCrossing(c); // We need a copy here.
                C_arcs(c,0,0) = C[i0][j0];
                C_arcs(c,0,1) = C[i0][j1];
                C_arcs(c,1,0) = C[i1][j0];
                C_arcs(c,1,1) = C[i1][j1];
            }
            
            if( mirrorQ )
            {
                for( Int c = 0; c < max_crossing_count; ++c )
                {
                    C_state(c) = Switch(C_state(c));
                }
            }
            
            if( reverseQ )
            {
                using std::swap;
                
                for( Int a = 0; a < max_arc_count; ++a )
                {
                    swap(A_cross(a,Tail),A_cross(a,Head));
                }
            }
        }
        
        /*!@brief Apply a reflection and/or reversal. This method works in-place.*/
        void ChiralityTransform_Private( const Chiral::Group g )
        {
            using Chiral::Group;
            
            switch( g )
            {
                case Group::e  : return;
                case Group::m  : return ChiralityTransform_Private(1, 0);
                case Group::r  : return ChiralityTransform_Private(0, 1);
                case Group::mr : return ChiralityTransform_Private(1, 1);
                default: return;
            }
        }

    public:
        
        /*!@brief **UNSAFE** Apply a reflection and/or reversal. This method works in-place.*/
        int ChiralityTransform( const bool mirrorQ, const bool reverseQ )
        {
            if( LockedQ() ) { LockMessage( "ChiralityTransform" ); return 1; }
            
            ChiralityTransform_Private( mirrorQ, reverseQ );
            
            return 0;
        }
        
        /*!@brief **UNSAFE** Apply a reflection and/or reversal. This method works in-place.*/
        int ChiralityTransform( const Chiral::Group g )
        {
            if( LockedQ() ) { LockMessage( "ChiralityTransform" ); return 1; }
            
            ChiralityTransform_Private( g );
            
            return 0;
        }

        
        /*!@brief Return the color of the active arc with lowest index. */
        Int FirstColor() const
        {
            if( InvalidQ() ) { return InvalidColor; }
            
            if( AnelloQ() ) { return last_color_deactivated; }
            
            for( Int a = 0; a < max_arc_count; ++a )
            {
                if( ArcActiveQ(a) ) { return A_color[a]; }
            }
            
            return InvalidColor;
        }
        
    public:
        
        /*!@brief Writes internal state of the diagram to log file. Meant for debugging purposes only.*/
        void PrintInfo() const
        {
            logprint(MethodName("PrintInfo"), " -- begin");
            
            TOOLS_LOGDUMP( max_crossing_count );
            TOOLS_LOGDUMP( crossing_count );
            TOOLS_LOGDUMP( max_arc_count );
            TOOLS_LOGDUMP( arc_count );
            
            TOOLS_LOGDUMP( C_arcs );
            TOOLS_LOGDUMP( C_state );
            TOOLS_LOGDUMP( A_cross );
            TOOLS_LOGDUMP( A_state );
            TOOLS_LOGDUMP( A_color );
            
            TOOLS_LOGDUMP( last_color_deactivated );
            TOOLS_LOGDUMP( proven_minimalQ );
            
            TOOLS_LOGDUMP( this->CacheKeys() );
            
            logprint(MethodName("PrintInfo"), " -- end");
        }

        /*!@brief A coarse estimator of heap-allocated memory in use for this class instance. Does not account for quantities stored in the class' cache.*/
        Size_T AllocatedByteCount() const
        {
            Size_T byte_count = C_arcs.AllocatedByteCount()
                              + C_state.AllocatedByteCount()
#ifdef PD_ALLOCATE_SCRATCH
                              + C_scratch.AllocatedByteCount()
#endif
                              + A_cross.AllocatedByteCount()
                              + A_state.AllocatedByteCount()
                              + A_color.AllocatedByteCount()
#ifdef PD_ALLOCATE_SCRATCH
                              + A_scratch.AllocatedByteCount()
#endif
                              ;
            
            // TODO: This does not account for Cache and PersistentCache.
            
            return byte_count;
        }
        
        std::string AllocatedByteCountString() const
        {
            return OutString::FromMisc( ClassName(), " allocations \n"
                , "\t" , TOOLS_MEM_DUMP_STRING(C_arcs)
                , "\t" , TOOLS_MEM_DUMP_STRING(C_state)
#ifdef PD_ALLOCATE_SCRATCH
                , "\t" , TOOLS_MEM_DUMP_STRING(C_scratch)
#endif
                , "\t" , TOOLS_MEM_DUMP_STRING(A_cross)
                , "\t" , TOOLS_MEM_DUMP_STRING(A_state)
                , "\t" , TOOLS_MEM_DUMP_STRING(A_color)
#ifdef PD_ALLOCATE_SCRATCH
                , "\t" , TOOLS_MEM_DUMP_STRING(A_scratch)
#endif
                );
        }
        
        /*!@brief A coarse estimator of memory in use for this class instance. Does not account for quantities stored in the class' cache.*/
        Size_T ByteCount() const
        {
            return sizeof(PlanarDiagram) + AllocatedByteCount();
        }
        
    public:
        
        using Msgr = Tools::Messenger<Class_T>;

//        static auto MethodName( const std::string & tag )
//        {
//            return Msgr::MethodName(tag);
//        }
        
        template<typename A>
        static consteval auto MethodName( const A & tag )
        {
            return Msgr::MethodName(tag);
        }
        
        static consteval auto ClassName()
        {
            return ct_string("PlanarDiagram<") + TypeName<Int> + ">";
        }
        
    }; // class PlanarDiagram

} // namespace Knoodle
