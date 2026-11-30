#pragma once

namespace Knoodle
{
    template<IntQ Int_ = Size_T>
    class StringList final
    {
    public:
        
        using Char_T       = char;
        using Int          = Int_;
        using Class_T      = StringList;
        using RaggedList_T = RaggedList<Char_T,Int>;
        
    private:
        
        RaggedList<Char_T,Int> ragged_list;
        
    public:
        
        StringList()
        :   ragged_list{}
        {}
        
        StringList(
            const Int expected_sublist_count,
            const Int expected_element_count
        )
        :   ragged_list{ expected_sublist_count, expected_element_count}
        {}
        
        Int StringCount() const
        {
            return ragged_list.SublistCount();
        }
        
        Int CharCount() const
        {
            return ragged_list.ElementCount();
        }

        void Push( std::string_view s )
        {
            ragged_list.Push(s.begin(), int_cast<Int>(s.size()));
            ragged_list.FinishSublist();
        }
        
        void ShrinkToFit()
        {
            ragged_list.ShrinkToFit();
        }
        
        template<IntQ ExtInt>
        std::string_view operator[]( const ExtInt i ) const
        {
            auto sublist = ragged_list.Sublist(int_cast<Int>(i));
            return { sublist.begin(), sublist.end() };
        }
        
        Size_T AllocatedByteCount() const
        {
            return ragged_list.AllocatedByteCount();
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
            return ct_string("StringList<") + TypeName<Int> + ">";
        }
        
    }; // class StringList
}
