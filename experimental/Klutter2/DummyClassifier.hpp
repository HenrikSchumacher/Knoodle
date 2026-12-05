class DummyClassifier
{
    
public:
    
    DummyClassifier() = default;
    
    Invariant_T operator()( cref<PD_T> pd )
    {
        (void)pd;
        return 0;
    }
    
};
