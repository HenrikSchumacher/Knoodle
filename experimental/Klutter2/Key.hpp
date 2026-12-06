public:

static Key_T ToKey( cref<PD_T> pd )
{
    if( std::cmp_greater(pd.CrossingCount(),max_crossing_count) )
    {
        return InvalidKey;
    }
    
    Key_T key = {};
    CodeInt code [Klut::max_crossing_count];
    pd.WriteMacLeodCode( &code[0] );
    key.template ReadBytes<external_endian>(&code[0], pd.CrossingCount());
    return key;
}

static PD_T FromKey( cref<Key_T> key )
{
    const Size_T n = MacLeodCodeLength(key);
    
    CodeInt code [Klut::max_crossing_count];
    key.template WriteBytes<external_endian>(&code[0],n);
    
    return PD_T::FromMacLeodCode( &code[0], n, Int(0) );
}

static int ReadKey( mref<PD_T> pd, cref<Key_T> key )
{
    const Size_T n = MacLeodCodeLength(key);
    
    CodeInt code [Klut::max_crossing_count];
    key.template WriteBytes<external_endian>(&code[0],n);
    
    ScopedUnlock unlock (pd);
    
    int info = pd.ReadMacLeodCode( &code[0], n, Int(0) );
    
    return info;
}

static Size_T MacLeodCodeLength( cref<Key_T> key )
{
    return Klut_T::MacLeodCodeLength(key);
}

static Int CrossingCount( cref<Key_T> key )
{
    return int_cast<Int>(Klut_T::CrossingCount(key));
}

template<IntQ T, IntQ ExtInt>
static Key_T MacLeodCodeToKey( cptr<T> s_mac_leod, ExtInt n )
{
    return Klut_T::MacLeodCodeToKey(s_mac_leod,n);
}

// Beware: Background of s_mac_leod should be filled by 0.
template<IntQ T>
static void KeyToMacLeodCode( cref<Key_T> key, mptr<T> s_mac_leod )
{
    Klut_T::KeyToMacLeodCode(key,s_mac_leod);
}
