protected:

template<InOut inout = InOut::Undirected>
EV_Vector_T VertexDegrees_impl() const
{
    // Degrees count edges; the vector is indexed by vertices.
    EV_Vector_T degree (vertex_count,EInt(0));

    const EInt e_count = EdgeCount();
    
    for( EInt e = 0; e < e_count; ++e )
    {
        switch( inout )
        {
            case InOut::Undirected:
            {
                ++degree[edges(e,Tail)];
                ++degree[edges(e,Head)];
                break;
            }
            case InOut::Out:
            {
                ++degree[edges(e,Tail)];
                break;
            }
            case InOut::In:
            {
                ++degree[edges(e,Head)];
                break;
            }
        }
    }
    
    return degree;
}

public:

EInt VertexDegree( const VInt v ) const
{
    // Count loop edges twice, consistently with VertexDegrees(). The signed
    // incidence matrix combines a loop's two entries into a single zero.
    return VertexInDegree(v) + VertexOutDegree(v);
}

EInt VertexInDegree( const VInt v ) const
{
    auto & A = InIncidenceMatrix();
    
    return A.Outer(v+VInt(1)) - A.Outer(v);
}

EInt VertexOutDegree( const VInt v ) const
{
    auto & A = OutIncidenceMatrix();
    
    return A.Outer(v+VInt(1)) - A.Outer(v);
}


EV_Vector_T VertexDegrees() const
{
    TOOLS_PTIMER(timer,MethodName("VertexDegrees"));
    return this->template VertexDegrees_impl<InOut::Undirected>();
}

EV_Vector_T VertexInDegrees() const
{
    TOOLS_PTIMER(timer,MethodName("VertexInDegrees"));
    return this->template VertexDegrees_impl<InOut::In>();
}

EV_Vector_T VertexOutDegrees() const
{
    TOOLS_PTIMER(timer,MethodName("VertexOutDegrees"));
    return this->template VertexDegrees_impl<InOut::Out>();
}
