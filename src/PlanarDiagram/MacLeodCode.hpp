public:


template<typename T>
void CheckMacLeodReturnType() const
{
    if( std::cmp_greater( Size_T(crossing_count) * Size_T(4) + Size_T(3) , std::numeric_limits<T>::max() ) )
    {
        Msgr::error("CheckMacLeodReturnType<" + TypeName<T> + ">", "Requested type " , TypeName<T>, " cannot store MacLeod code for this diagram.");
    }
}


/*!@brief Write MacLeod code to buffer. */
template<IntQ T>
void WriteMacLeodCode( mptr<T> s_mac_leod ) const
{
    [[maybe_unused]] constexpr auto tag = ct_string("WriteMacLeodCode<") + TypeName<T> + ">";
    
    TOOLS_PTIMER(timer,MethodName(tag));
    
    if( LinkComponentCount() > Int{1} )
    {
        Msgr::eprint(tag, "Not defined for links with multiple components. Aborting.");
        return;
    }

    if( !ValidQ() )
    {
        Msgr::wprint(tag, "Trying to compute MacLeod code of invalid planar diagram. Returning empty vector.");
        return;
    }

    this-> template CheckMacLeodReturnType<T>();
    
    auto l_mac_leod = LongMacLeodCode();
    
    LongMacLeodCode_to_MacLeodCode( l_mac_leod.data(), s_mac_leod, crossing_count );
}

/*!@brief Return MacLeod code. */
template<IntQ T = UInt>
Tensor1<T,Int> MacLeodCode() const
{
    [[maybe_unused]] constexpr auto tag = ct_string("MacLeodCode<") + TypeName<T> + ">";
    
    if( LinkComponentCount() > Int(1) )
    {
        Msgr::eprint(tag, "This diagram has several link components. And, you know, there can be only one.");
        return Tensor1<T,Int>();
    }
    
    if( !ValidQ() )
    {
        Msgr::wprint(tag, "Trying to compute MacLeod code of invalid planar diagram. Returning empty vector.");
        return Tensor1<T,Int>();
    }
    
    Tensor1<T,Int> s_mac_leod ( crossing_count );
    WriteMacLeodCode( s_mac_leod.data() );
    
    return s_mac_leod;
}

private:

/*!@brief Read a MacLeod code into the current diagram. The diagram will be reallocated only, if the previously allocated memory is too small. Use `l_mac_leod` as scratch space to prevent allocation of a temporary buffer.
 *
 * @return Integer error code: `0` on success and other values so that downstream routines can generated appropriate error message.
 */
template<bool silentQ = false, IntQ T, IntQ ExtInt, IntQ ExtInt2>
int ReadMacLeodCode_Private(
    cptr<T>       s_mac_leod,
    mptr<T>       l_mac_leod,
    const ExtInt  crossing_count_,
    const ExtInt2 color,
    const bool    proven_minimalQ_ = false
)
{
//    constexpr auto tag = ct_string("ReadMacLeodCode_Private")
//    + "<" + TypeName<T>
//    + "," + TypeName<ExtInt>
//    + "," + TypeName<ExtInt2>
//    + ">";
    
    // TODO: Can we leave out this step and reimplement FromMacLeodCode directly?
    
    Int c_count = int_cast<Int>(crossing_count_);
    Int a_count = Int(2) * c_count;

    // TODO: Can we leave out this step and reimplement FromMacLeodCode directly?
    MacLeodCode_to_LongMacLeodCode(s_mac_leod, l_mac_leod, c_count);

    return ReadLongMacLeodCode_Private(l_mac_leod, a_count, color, proven_minimalQ_);
}

/*!@brief Read a MacLeod code into the current diagram. The diagram will be reallocated only, if the previously allocated memory is too small.
 *
 * Warning: some intermediate buffers might need to be allocated. If you need to do this often, then you might want to create a persistent buffer and use `MacLeodCode_to_LongMacLeodCode` and `ReadLongMacLeodCode_Private`.
 *
 * @return Integer error code: `0` on success and other values so that downstream routines can generated appropriate error message.
 */
template<bool silentQ = false, IntQ T, IntQ ExtInt, IntQ ExtInt2>
int ReadMacLeodCode_Private(
    cptr<T>       s_mac_leod,
    const ExtInt  crossing_count_,
    const ExtInt2 color,
    const bool    proven_minimalQ_ = false
)
{
//    constexpr auto tag = ct_string("ReadMacLeodCode_Private")
//    + "<" + TypeName<T>
//    + "," + TypeName<ExtInt>
//    + "," + TypeName<ExtInt2>
//    + ">";
    
    // TODO: Can we leave out this step and reimplement FromMacLeodCode directly?
    
    Tensor1<T,Int> l_mac_leod ( Int(2) * int_cast<Int>(crossing_count_) );

    return ReadMacLeodCode_Private(s_mac_leod, l_mac_leod.data(), crossing_count_, color, proven_minimalQ_);
}

public:

/*!@brief **UNSAFE** Read a MacLeod code into the current diagram. The diagram will be reallocated only, if the previously allocated memory is too small.
 *
 * Warning: some intermediate buffers might need to be allocated. If you need to do this often, then you might want to create a persistent buffer and use `MacLeodCode_to_LongMacLeodCode` and `ReadLongMacLeodCode`.
 *
 * @return Integer error code: `0` on success and other values so that downstream routines can generated appropriate error message.
 */
template<bool silentQ = false, IntQ T, IntQ ExtInt, IntQ ExtInt2>
int ReadMacLeodCode(
    cptr<T>       s_mac_leod,
    const ExtInt  crossing_count_,
    const ExtInt2 color,
    const bool    proven_minimalQ_ = false
)
{
    constexpr auto tag = ct_string("ReadMacLeodCode")
    + "<" + TypeName<T>
    + "," + TypeName<ExtInt>
    + "," + TypeName<ExtInt2>
    + ">";
    
    if( LockedQ() ) { LockMessage( std::string(tag) ); return 5; }

    int info = ReadMacLeodCode_Private(s_mac_leod, crossing_count_, color, proven_minimalQ_);
    
    return info;
}

/*!@brief Create a new `PlanarDiagram` from a MacLeod code. */
template<IntQ T, IntQ ExtInt, IntQ ExtInt2>
static PD_T FromMacLeodCode(
    cptr<T>       s_mac_leod,
    const ExtInt  crossing_count_,
    const ExtInt2 color = 0,
    const bool    proven_minimalQ_ = false
)
{
    [[maybe_unused]] constexpr auto tag = ct_string("FromMacLeodCode")
        + "<" + TypeName<T>
        + "," + TypeName<ExtInt>
        + "," + TypeName<ExtInt2>
        + ">";
    
//    TOOLS_PTIMER(timer, MethodName(tag) );

    PD_T pd;
    
    const int info = pd.ReadMacLeodCode_Private(s_mac_leod, crossing_count_, color, proven_minimalQ_);
    
    if( info )
    {
        Msgr::eprint(tag, "Failed due to an error. Returning invalid diagram.");
        return PD_T::InvalidDiagram();
    }
    
    return pd;
}


/*!@brief Create a new `PlanarDiagram` from a MacLeod code. */

template<IntQ T, IntQ ExtInt, IntQ ExtInt2>
static PD_T FromMacLeodCode(
    cref<Tensor1<T,ExtInt>> s_mac_leod, const ExtInt2 color = 0, const bool proven_minimalQ_ = false
)
{
    return FromMacLeodCode( s_mac_leod.data(), s_mac_leod.Size(), color, proven_minimalQ_ );
}







//template<IntQ Int>
//static Size_T MacLeod_DigitCountFromStringLength( Int string_length )
//{
//    Size_T L   = ToSize_T(2) * ToSize_T(string_length);
//    Size_T d   = 1;
//    Size_T pow = 8;
//
//    while( L > pow )
//    {
//        ++d;
//        pow = (pow << Binarizer::digit_bit_count);
//    }
//
//    return d;
//}


std::string MacLeodString() const
{
    TOOLS_PTIMER(timer,MethodName("MacLeodString"));
    
    auto code = this->template MacLeodCode<UInt>();
    
    const UInt   n = int_cast<UInt>(CrossingCount());
    const Size_T d = Binarizer::DigitCountFromMaxNumber(UInt(8) * n);
    
    auto s = Binarizer::ToString( code.data(), n, d );
    
    return s;
}

template<IntQ ExtInt2>
static PD_T FromMacLeodString( cref<std::string> s, const ExtInt2 color )
{
    TOOLS_PTIMER(timer,MethodName("FromMacLeodString"));
    
    Size_T L = ToSize_T(s.size());
    Size_T d = 1;   // current digit count that we try
    
    // The maximal crossing count possible with current d.
    // We lose three bits:
    // One for over/under; one for handedness, one because max leap can be 2 * n.
    Size_T n = Size_T(1) << (Binarizer::digit_bit_count - Size_T(3));

    while( L > d * n )
    {
        ++d;
        n = (n << Binarizer::digit_bit_count);
    }

    auto code = Binarizer::template FromString<UInt>(s,d);
    
    return FromMacLeodCode(code,color);
}
