public:

/*!@brief Initialize with a single knot from MacLeod code `s_mac_leod` of length `crossing_count_` and color `color`.*/
template<typename T, IntQ ExtInt, IntQ ExtInt2>
static PDC_T FromMacLeodCode(
    cptr<T>       s_mac_leod,
    const ExtInt  crossing_count_,
    const ExtInt2 color = 0,
    const bool    proven_minimalQ_ = false
)
{
    return PDC_T(
        PD_T::FromMacLeodCode(s_mac_leod,crossing_count_,color,proven_minimalQ_)
    );
}

/*!@brief Initialize with a single knot from FromExtendedGaussCode code `gauss_code` of length `arc_count_` and color `color`.*/
template<typename T, IntQ ExtInt, IntQ ExtInt2>
static PDC_T FromExtendedGaussCode(
    cptr<T>       gauss_code,
    const ExtInt  arc_count_,
    const ExtInt2 color,
    const bool    proven_minimalQ_ = false
)
{
    return PDC_T(
        PD_T::FromExtendedGaussCode(gauss_code,arc_count_,color,proven_minimalQ_)
    );
}

/*!@brief Initialize with a single knot from the polygonal line with `n` edges and coordinates stored in the buffer `x` (interleaved layout).*/
template<typename Real, IntQ ExtInt> requires FloatQ<Real> || SignedIntQ<Real>
static PDC_T FromCoordinates( cptr<Real> x, const ExtInt n )
{
    return PDC_T( PD_T::FromCoordinates(x,n) );
}

/*!@brief Initialize with a simplicial complex with `n` edges stored in the buffer `edges` (interleaved layout) and vertex coordinates stored in the buffer `x` (interleaved layout).*/
template<typename Real, IntQ ExtInt> requires FloatQ<Real> || SignedIntQ<Real>
static PDC_T FromCoordinatesAndEdges( cptr<Real> x, cptr<ExtInt> edges, const ExtInt n )
{
    return PDC_T( PD_T::FromCoordinatesAndEdges(x,edges,n) );
}

/*!@brief For internal use only. Users should not call this. Testing makes it necessary to make this public. */
template<IntQ ExtInt>
static PDC_T FromLinkEmbedding_Raw(
    const ExtInt  component_count_,
    cptr<ExtInt>  component_ptr,
    cptr<ExtInt>  component_color,
    const ExtInt  crossing_count_,
    cptr<ExtInt>  edge_ptr,
    cptr<EdgeCrossing<ExtInt>> edge_cross
)
{
    return PDC_T( PD_T::FromLinkEmbedding_Raw(
        component_count_,
        component_ptr,
        component_color,
        crossing_count_,
        edge_ptr,
        edge_cross
    ) );
}
