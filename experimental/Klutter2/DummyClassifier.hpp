class DummyClassifier
{
public:
    
    using Result_T = UInt8;

    // If the invariant is invariant under chirality transforms, we can sometimes spare some evaluations.
    constexpr bool chirality_agnosticQ = true;
    
public:
    
    DummyClassifier() = default;
    
    Result_T operator()( cref<PD_T> pd )
    {
        (void)pd;
        return 0;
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
        return ct_string("DummyClassifier");
    }
};
