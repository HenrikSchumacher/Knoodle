public:

/*!@brief Compute and return a pseudorandom, orientation-preserving rotation sampled from the Haar measure on SO(3). */
template<FloatQ R = Real, IntQ I = Int>
Tiny::Matrix<3,3,R,I> RandomRotation()
{
    TOOLS_MAKE_FP_FAST();
    
    using L_Vector_T = Tiny::Vector<4,R,I>;
    using L_Matrix_T = Tiny::Matrix<3,3,R,I>;
    
    std::normal_distribution<R> gaussian {R(0),R(1)};
    
    L_Vector_T q;
    R q_squared;
    do
    {
        q[0] = gaussian(random_engine);
        q[1] = gaussian(random_engine);
        q[2] = gaussian(random_engine);
        q[3] = gaussian(random_engine);
        q_squared = q.NormSquared();
    }
    while( q_squared <= R(0) );
        
    q /= Sqrt(q_squared);
    
    return L_Matrix_T{
        {R{1} - R{2}*(q[2]*q[2] + q[3]*q[3]),        R{2}*(q[1]*q[2] - q[3]*q[0]),        R{2}*(q[1]*q[3] + q[2]*q[0])},
        {       R{2}*(q[1]*q[2] + q[3]*q[0]), R{1} - R{2}*(q[1]*q[1] + q[3]*q[3]),        R{2}*(q[2]*q[3] - q[1]*q[0])},
        {       R{2}*(q[1]*q[3] - q[2]*q[0]),        R{2}*(q[2]*q[3] + q[1]*q[0]), R{1} - R{2}*(q[1]*q[1] + q[2]*q[2])}
    };
}
