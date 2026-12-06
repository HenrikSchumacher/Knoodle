class KnotDeterminant
{
public:
    
    using Result_T = Size_T;
    
    // If the invariant is invariant under chirality transforms, we can sometimes spare some evaluations.
    static constexpr bool chirality_agnosticQ = true;
    
private:
    
    using Scal = Complex64;
    using Real = Real64;
    
    // TODO: Shouldn't we use a real scalar in Alexander_UMFPACK?
    Alexander_UMFPACK<Scal,Int> alex;
    
    Scal m;
    Int  e;
    
public:
    
    KnotDeterminant()
    :   alex( Int(max_crossing_count + Int{1}) ) // Don't use sparse arithmetic
    {}
    
    Result_T operator()( cref<PD_T> pd )
    {
        (void)alex.KnotDeterminant(pd, m, e);
        
        return Round<Size_T>(Abs(m) * Tools::Power(Real{10},e));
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
        return ct_string("KnotDeterminant");
    }
};
