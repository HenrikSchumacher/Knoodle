#pragma once

namespace Knoodle
{
    /*!@brief An pointer-free implementation of a perfect binary tree.
     
     * The nodes are indexed by _depth-first order_. Children and parents are computed arithmetically.
     
     * Beware, levels are counted from the bottom. This way, functions like LeadNodeQ() can be made static.
     */
    
    template<IntQ Int_>
    class PerfectBinaryTree
    {
        
    public:
        
        using Int     = Int_;
        using Level_T = UInt8;

        using Class_T = PerfectBinaryTree;
        
        static_assert( std::numeric_limits<Int>::digits > 2, "");
        
        static constexpr Level_T digits    = static_cast<Level_T>(std::numeric_limits<Int>::digits);
        static constexpr Level_T max_depth = static_cast<Level_T>(digits - Level_T{2});
        // We don't want `Int{2} << depth` to overflow, so `depth+1` must be smaller than digits.
        // Also, we want to use 2^digits - 1 as `Uninitialized`.
        
        static constexpr Int Uninitialized = []()
        {
            if constexpr ( SignedIntQ<Int> )
            {
                return Int{-1};
            }
            else
            {
                return std::numeric_limits<Int>::max();
            }
        }();
        
        static constexpr Level_T InvalidLevel = []()
        {
            if constexpr ( SignedIntQ<Level_T> )
            {
                return Int{-1};
            }
            else
            {
                return std::numeric_limits<Level_T>::max();
            }
        }();
        
        
        // Default constructor
        PerfectBinaryTree() = default;
        // Destructor
        ~PerfectBinaryTree() = default;
        
        
        template<IntQ I>
        constexpr PerfectBinaryTree( const I depth_  )
        :   depth             { static_cast<Level_T>(Ramp(depth_)) }
//        ,   leaf_node_count { Int{1} << depth }
//        ,   int_node_count  { leaf_node_count - Int{1} }
//        ,   node_count      { leaf_node_count + int_node_count }
        {
            if( std::cmp_greater(depth_, max_depth) )
            {
                Msgr::eprint("PerfectBinaryTree", "Requested depth ", depth_, " is greater than the maximal depth ", max_depth, " for the requested integer type ", TypeName<Int>, ".  Returning trivial tree.");
                depth = Level_T{0};
            }
        }
        
    private:

        Level_T depth = 0;
        
        
    public:
        
#include "PerfectBinaryTree/Node.hpp"
        
        Level_T Depth()
        {
            return depth;
        }
        
        static constexpr Level_T MaxDepth()
        {
            return max_depth;
        }
        
    public:

        constexpr Node_T Root() const
        {
            return Node_T( Int{0}, Int{0}, depth, 'P' );
        }
        
        inline static constexpr Node_T Nil()
        {
            return { Uninitialized, Uninitialized, Level_T{255}, 'N' };
        }

        
//#########################################################################
//##        Get functions
//#########################################################################

    public:

        constexpr Int NodeCount() const
        {
            // We intentionall do not use (Int{2} << depth) - Int{1} here.
            return static_cast<Int>(InteriorNodeCount() + LeafNodeCount());
        }
        
        constexpr Int InternalNodeCount() const
        {
            return static_cast<Int>(LeafNodeCount() - Int{1});
        }
        
        constexpr Int InteriorNodeCount() const
        {
            return static_cast<Int>(LeafNodeCount() - Int{1});
        }
        
        constexpr Int LeafNodeCount() const
        {
            return static_cast<Int>(Int{1} << depth);
        }
        
    public:
        
        template<bool silentQ = false, bool verboseQ = false>
        bool CheckDFS() const
        {
            Node_T node = Root();
            Int idx = 0;
            
            logprint("CheckDFS");
            
            while( true )
            {
                if constexpr ( verboseQ )
                {
                    TOOLS_LOGDUMP(node);
//                    TOOLS_LOGDUMP(node.Begin());
//                    TOOLS_LOGDUMP(node.End());
                }
                
                if( node.LeafQ() )
                {
                    if( node.Index() != idx )
                    {
                        if constexpr ( !silentQ )
                        {
                            Msgr::eprint("CheckDFS", "Node index should be ", idx, "; node = ", ToString(node), ".");
                        }
                        return false;
                    }
                    
                    if( node.Begin() != node.Column() )
                    {
                        if constexpr ( !silentQ )
                        {
                            Msgr::eprint("CheckDFS", "node.Begin() != node.Column().");
                            TOOLS_LOGDUMP(node);
                            TOOLS_LOGDUMP(node.Column());
                            TOOLS_LOGDUMP(node.Begin());
                        }
                        return false;
                    }
                    
                    if( node.End() != node.Begin() + Int{1} )
                    {
                        if constexpr ( !silentQ )
                        {
                            Msgr::eprint("CheckDFS", "node.End() != node.Begin() + Int{1}.");
                            TOOLS_LOGDUMP(node);
                            TOOLS_LOGDUMP(node.Begin());
                            TOOLS_LOGDUMP(node.End());
                        }
                        return false;
                    }
                    
                    ++idx;
                    node = node.Parent();
                }
                else
                {
                    switch( node.From() )
                    {
                        case 'P' :
                        {
                            // Node is visited for the first time from its parent.
                            if( node.Index() != idx )
                            {
                                if constexpr ( !silentQ )
                                {
                                    Msgr::eprint("CheckDFS", "Node index should be ", idx, "; node = ", ToString(node), ".");
                                }
                                return false;
                            }
                            ++idx;
                            
                            const Node_T L = node.Left();
                            const Node_T R = node.Right();
                            
                            if( L.Begin() != node.Begin() )
                            {
                                if constexpr ( !silentQ )
                                {
                                    Msgr::eprint("CheckDFS", "node.Left().Begin() != node.Begin().");
                                    
                                    TOOLS_LOGDUMP(node);
                                    TOOLS_LOGDUMP(node.Begin());
                                    TOOLS_LOGDUMP(L);
                                    TOOLS_LOGDUMP(L.Begin());
                                }
                                return false;
                            }
                            
                            if( R.End() != node.End() )
                            {
                                if constexpr ( !silentQ )
                                {
                                    Msgr::eprint("CheckDFS", "node.Right().Ebd() != node.End().");
                                    
                                    TOOLS_LOGDUMP(node);
                                    TOOLS_LOGDUMP(node.End());
                                    TOOLS_LOGDUMP(R);
                                    TOOLS_LOGDUMP(R.End());
                                }
                                return false;
                            }
                            
                            if( L.End() != R.Begin() )
                            {
                                if constexpr ( !silentQ )
                                {
                                    Msgr::eprint("CheckDFS", "node.Left().End() != node.Right().Begin().");
                                    
                                    TOOLS_LOGDUMP(node);
                                    TOOLS_LOGDUMP(L);
                                    TOOLS_LOGDUMP(L.End());
                                    TOOLS_LOGDUMP(R);
                                    TOOLS_LOGDUMP(R.Begin());
                                }
                                return false;
                            }
                            
                            node = node.Left();
                            break;
                        }
                        case 'L' : node = node.Right(); break;
                        case 'R' : node = node.Parent(); break;
                        case 'N' :
                        {
                            if constexpr ( !silentQ )
                            {
                                Msgr::print("CheckDFS", "All checks okay.");
                                Msgr::logprint("CheckDFS", "All checks okay.");
                            }
                            return true;
                        }
                        default  :
                        {
                            if constexpr ( !silentQ )
                            {
                                Msgr::eprint("CheckDFS", "Unknow value of node.from. Aborting.");
                            }
                            return false;
                        }
                    }
                }
                
            } // while( true )
            
            if constexpr ( !silentQ )
            {
                Msgr::eprint("CheckDFS", "We should never get here.");
            }
            return false;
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
            return ct_string("PerfectBinaryTree<") + TypeName<Int> + ">";
        }

    }; // PerfectBinaryTree
    
} // namespace Knoodle
