public:

static Size_T MacLeodCodeLength( cref<Key_T> key )
{
    return SignificantByteCount(key);
}

static Size_T CrossingCount( cref<Key_T> key )
{
    return MacLeodCodeLength(key);
}

template<IntQ T>
static void KeyToMacLeodCode( cref<Key_T> key, mptr<T> s_mac_leod )
{
    key.template WriteBytes<external_endian>(s_mac_leod,SignificantByteCount(key));
}

template<IntQ T, IntQ ExtInt>
static Key_T MacLeodCodeToKey( cptr<T> s_mac_leod, ExtInt n )
{
    Key_T key = {};
    key.template ReadBytes<external_endian>(s_mac_leod,n);
    return key;
}

// Needs to be reworked or be avoided.
template<typename T, IntQ Int>
static Key_T MacLeodCodeToKey( cref<Tensor1<T,Int>> s_mac_leod )
{
    return MacLeodCodeToKey( &s_mac_leod[0], s_mac_leod.Size() );
}

// Needs to be reworked or be avoided.
template<typename T>
static Key_T MacLeodCodeToKey( cref<std::vector<T>> s_mac_leod )
{
    return MacLeodCodeToKey( &s_mac_leod[0], s_mac_leod.size() );
}
