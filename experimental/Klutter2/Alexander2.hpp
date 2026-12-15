class Alexander2
{
public:

    using Result_T = std::array<Int64,2>;
    
    // If the invariant is invariant under chirality transforms, we can sometimes spare some evaluations.
    constexpr bool chirality_agnosticQ = true;
    
private:
    
    using Scal = Complex64;
    using Real = Real64;
    
public:
    
    static constexpr Scal T [2] = { Scal{-1,0}, Scal{0,1} };
    
    Alexander_UMFPACK<Scal,Int> alex;
    
    Scal m [2];
    Int  e [2];
    
public:
    
    Alexander2()
    :   alex( Int(max_crossing_count + Int{1}) ) // Don't use sparse arithmetic
    {}
    
    Result_T operator()( cref<PD_T> pd )
    {
        (void)alex.Alexander(pd, &T[0], 2, &m[0], &e[0], false);
        
        Result_T result;
        Scal z;
        
        z = m[0] * Tools::Power(Real{10},e[0]);
        result[0] = Round<Int64>(Re(z));
        
        z = m[1] * Tools::Power(Real{10},e[1]);        
        result[1] = Round<Int64>(Re(z));

        return result;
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
        return ct_string("Alexander2");
    }
};
