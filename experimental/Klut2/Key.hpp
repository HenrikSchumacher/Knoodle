public:

static Size_T MacLeodCodeLength( cref<Key_T> key )
{
    return SignificantByteCount(key);
}

static Int CrossingCount( cref<Key_T> key )
{
    return static_cast<Int>(MacLeodCodeLength(key));
}

template<IntQ T, IntQ S>
static void KeyToMacLeodCode( cref<Key_T> key, mptr<T> s_mac_leod, S n)
{
    key.template WriteBytes<external_endian>(s_mac_leod,static_cast<Size_T>(n));
}

template<IntQ T>
static void KeyToMacLeodCode( cref<Key_T> key, mptr<T> s_mac_leod )
{
    KeyToMacLeodCode(key,s_mac_leod,SignificantByteCount(key));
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

static std::string KeyString( cref<Key_T> key )
{
    std::array<CodeInt,max_crossing_count> a;
    
    const Size_T n = SignificantByteCount(key);
    
    KeyToMacLeodCode(key,&a[0],n);
    
    return OutString::FromVector(&a[0],n);
}

template<IntQ ExtInt>
static Key_T ToKey( cref<PlanarDiagram<ExtInt>> pd )
{
    if( std::cmp_greater(pd.CrossingCount(),max_crossing_count) )
    {
        return InvalidKey;
    }
    
    const Int n = pd.CrossingCount();
    
    std::array<CodeInt,2 * max_crossing_count> L;
    std::array<CodeInt,    max_crossing_count> S;
    std::array<Int    ,    max_crossing_count> workspace;

//    pd.LongMacLeodCode_WriteUncycled(&L[0],&workspace[0]);
//    (void)PD_T::template LongMacLeodCode_Maximize<true,false>(&L[0],pd.ArcCount());
      

    pd.WriteLongMacLeodCode(&L[0],&workspace[0]);
    PD_T::LongMacLeodCode_to_MacLeodCode(&L[0], &S[0], n);
    return MacLeodCodeToKey(&S[0], n);
}

template<IntQ ExtInt>
static int ReadKey( mref<PlanarDiagram<ExtInt>> pd, cref<Key_T> key )
{
    const Int n = CrossingCount(key);
    
    std::array<CodeInt,    max_crossing_count> S;
    std::array<CodeInt,2 * max_crossing_count> L;

    KeyToMacLeodCode(key, &S[0], n);
    PD_T::MacLeodCode_to_LongMacLeodCode(&S[0], &L[0], n);
    int info = pd.ReadLongMacLeodCode(&L[0], Int{2} * n, Int{0});
    
    return info;
}


static PD_T FromKey( cref<Key_T> key )
{
    PD_T pd;
    ScopedUnlock unlock (pd);
    ReadKey(pd,key);
    return pd;
}

// CAUTION: This alters the input diagram!
template<IntQ ExtInt>
static std::pair<Key_T,BitVec_T> SplitKey( PlanarDiagram<ExtInt> && pd )
{
    pd.Unlock();
    
    BitVec_T bit_vec = 0;
    
    for( Int c = 0; c < pd.CrossingCount(); ++c )
    {
        if( pd.CrossingRightHandedQ(c) )
        {
            bit_vec |= (BitVec_T{1} << c);
            pd.SwitchCrossing(c);
        }
    }
    
    return { ToKey(pd), static_cast<BitVec_T>(bit_vec) };
}

static std::pair<Key_T,UInt16> SplitKey( cref<Key_T> key )
{
    return SplitKey( FromKey(key));
}


static void PutKey( mref<OutString> s, cref<Key_T> key, Size_T key_size )
{
    std::array<CodeInt,max_crossing_count> a;
    
    key.template WriteBytes<external_endian>(&a[0], key_size);
    s.template PutVector<Format::Vector::TSV>(&a[0], key_size);
}

static bool KeysToFile( cref<Path_T> file, cptr<Key_T> keys, Size_T key_count, Size_T key_size )
{
    Msgr::logprint("KeysToFile", "Exporting table to file ", file, "." );
    
    std::ofstream stream;

    stream.open(file, std::ofstream::out );

    if( !stream )
    {
        Msgr::eprint("KeysToFile", "Could not open file ", file, ". Aborting.");
        return false;
    }
    
    OutString s;

    for( Size_T k = 0; k < key_count; ++k )
    {
        PutKey(s, keys[k], key_size );
        s.PutChar('\n');
    }
    
    stream << s;
    
    if( !stream )
    {
        Msgr::eprint("KeysToFile", "Failed to write to file. Aborting.");
        return false;
    }
    
    return true;
}
