public:


class Node_T
{
private:
    
    Int     idx   = Uninitialized;
    Int     col   = Uninitialized;
    Level_T lev   = InvalidLevel;   // level is measured from the bottom to save some compute.
    char    from = 'N';             // Came from Nil.
    
public:
    
    Node_T() = default;
    ~Node_T() = default;
    
    constexpr Node_T( Int idx_, Int col_, Level_T lev_, char from_ )
    : idx  { idx_  }
    , col  { col_  }
    , lev  { lev_  }
    , from { from_ }
    {}
    
    friend std::string ToString( cref<Node_T> node )
    {
        return OutString::FromMisc( "{", node.idx, ",", node.col, ",", node.lev, ",", std::string_view(&node.from,&node.from + 1), "}" );
    }
    
    constexpr Int Index() const
    {
        return idx;
    }
    
    constexpr Int Column() const
    {
        return col;
    }
    
    constexpr Level_T Level() const
    {
        return lev;
    }
    
    constexpr char From() const
    {
        return from;
    }
    
    constexpr Node_T Left() const
    {
        return {
            static_cast<Int>(idx + Int{1}),
            static_cast<Int>(Int{2} * col),
            static_cast<Level_T>(lev - Level_T{1}),
            'P'
        };
    }
    
    constexpr Node_T Right() const
    {
        return {
            static_cast<Int>(idx  + (Int{1} << lev)),
            static_cast<Int>(Int{2} * col + Int{1}),
            static_cast<Level_T>(lev - Level_T{1}),
            'P'
        };
    }
    
    

    constexpr Node_T Parent() const
    {
        if (idx == Int{0}) { return Nil(); }
        
        return {
            static_cast<Int>(idx - ( (col % Int{2}) ? (Int{2} << lev) : Int{1}  )),
            static_cast<Int>(col / Int{2}),
            static_cast<Level_T>(lev + Level_T{1}),
            IsRightChildQ() ? 'R' : 'L'
        };
    }
    
    constexpr Int Begin() const
    {
        return static_cast<Int>(col << lev);
    }
    constexpr Int End() const
    {
        return static_cast<Int>((col + Int{1}) << lev);
    }

    constexpr bool RootQ() const
    {
        return idx == Int{0};
    }
    
    constexpr bool NilQ() const
    {
        return idx == Uninitialized;
    }
    
    constexpr bool LeafQ() const
    {
        return lev == Level_T{0};
    }
    
    constexpr bool InternalQ() const
    {
        return lev > Level_T{0};
    }
    
    constexpr bool InteriorQ() const
    {
        return InternalQ();
    }
    
    constexpr bool IsRightChildQ() const
    {
        return col % Int{2};
    }
    
    constexpr bool IsLeftChildQ() const
    {
        return !IsRightChildQ();
    }

}; // class Node_T
