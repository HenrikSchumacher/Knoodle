#pragma once

#include "../../submodules/Tensors/UMFPACK.hpp"
// This requires linking against libumfpack

#include "../../submodules/Tensors/src/BLAS_Wrappers.hpp"
#include "../../submodules/Tensors/src/LAPACK_Wrappers.hpp"


namespace Knoodle
{
    
    /*!@brief A class to numerically evaluate the Alexander polynomial using sparse matrix arithmetic. Our Alexander polynomial is normalized so that `A(1/t) = A(t)` and `A(1) = 1`.
     *
     * @tparam Scal_ The scalar type to use for matrices. The supported type is `std::complex<double>`. (The normalization evaluates at points on the unit circle, so a real type does not compile.)
     *
     * @tparam Int_ The index type to use for matrices. Supported types are `std::int64_t` and `std::int32_t`.
     */
    template<typename Scal_, IntQ Int_>
    class Alexander_UMFPACK final
    {
    public:
        
        using Scal    = Scal_;
        using Real    = Scalar::Real<Scal>;
        using Int     = Int_;
        using LInt    = Int_;
        
        using Int_UMF = ToSigned<Int>;
        
        using Complex = Scalar::Complex<Real>;

        using Class_T = Alexander_UMFPACK;
        
        using Exponent_T   = Int64; // Integer for storing exponents.
        
        using Multiplier_T = ProductAccumulator<Scal,Exponent_T>;
        
        using SparseMatrix_T    = Sparse::MatrixCSR<Scal,Int,LInt,Sequential>;
        using Pattern_T         = Sparse::MatrixCSR<Complex,Int,LInt,Sequential>;
        using BinaryMatrix_T    = Sparse::BinaryMatrixCSR<Int,LInt,Sequential>;

        using PD_T              = PlanarDiagram<Int>;
        using A_Cross_T         = typename PD_T::A_Cross_T;
        using C_Arcs_T          = typename PD_T::C_Arcs_T;
        
        using UMFPACK_T         = UMFPACK<Scal,Int_UMF>;
        using UMFPACK_Ptr       = std::shared_ptr<UMFPACK_T>;
        using Control_T         = UMFPACK_T::Control_T;
        
        static constexpr bool Tail  = PD_T::Tail;
        static constexpr bool Head  = PD_T::Head;
        static constexpr bool Left  = PD_T::Left;
        static constexpr bool Right = PD_T::Right;
        static constexpr bool Out   = PD_T::Out;
        static constexpr bool In    = PD_T::In;
        
        
        /*!@brief Constructor.
         *
         * @param sparsity_threshold_ Internall, dense LAPACK routines are used for diagrams with up to `sparsity_threshold_ + 1` crossings. UMFPACK is employed only for bigger diagrams.
         *
         * @param control_ A contol array for UMFPACK that allows you modify it working. Only people who are familiar with the internals of UMFPACK should use this. Everybody else is advised to stick to the defaults.
         */
        Alexander_UMFPACK(
            const Int sparsity_threshold_,
            cref<Control_T> control_ = DefaultControl()
        )
        :   sparsity_threshold (
                std::min(
                    sparsity_threshold_,
                    static_cast<Int>(std::floor(std::sqrt(std::abs(std::numeric_limits<Int>::max()))))
                )
            )
        ,   control   { control_ }
        ,   LU_buffer { sparsity_threshold * sparsity_threshold }
        ,   LU_ipiv   { sparsity_threshold }
        {}
        
        // Default constructor
        Alexander_UMFPACK()
        :   sparsity_threshold { 256 }
        ,   control   { DefaultControl() }
        ,   LU_buffer { sparsity_threshold * sparsity_threshold }
        ,   LU_ipiv   { sparsity_threshold }
        {}
        
    private:
        
        Int sparsity_threshold;
        
        Control_T control {};
        
        mutable Tensor1<Scal,Int> LU_buffer;
        
        mutable Tensor1<LAPACK::Int,Int> LU_ipiv;
        
        AlexanderStrandMatrix<Scal,Int,LInt> A;

    public:
        
        
        LInt SparsityThreshold() const
        {
            return sparsity_threshold;
        }
        
        static Control_T DefaultControl()
        {
            Control_T control {};
            
            // Jason reports that this is more robust than UMFPACK's default.
            control[UMFPACK_PIVOT_TOLERANCE] = 1.;
            
            return control;
        }
        
        cref<Control_T> Control() const
        {
            return control;
        }
        
#include "Alexander_UMFPACK/Alexander_Strands_Dense.hpp"
#include "Alexander_UMFPACK/Alexander_Strands_Sparse.hpp"
#include "Alexander_UMFPACK/Alexander_Strands.hpp"
        
    public:

        /*!@brief Evaluate the Alexander polynomial of the planar diagram `pd` at position `arg` and store the result's mantissa in `mantissa` and its exponent for base 10 in `exponent`.
         *
         * We normalize the Alexander polynomial \f$\Delta\f$ so that
         * \f$\Delta(1) = 1\f$ and \f$\Delta(1/t) = \Delta(t)\f$.
         *
         * @param pd Planar diagram whose invariant shall be computed.
         *
         * @param arg Position in the complex plane where to evaluate.
         *
         * @param mantissa Where to write the mantissa of the result.
         *
         * @param exponent Where to write the exponent of the result.
         *
         * @param multiply_toQ If set to `true`, the resulting value of the Alexander polynomial is multiplied into the value already stored in `mantissa` and `exponent`. The use case is to evaluate the Alexander polynomial of the connected sum as the product of the Alexander polynomials of the connected summands.
         *
         * @return `0` if no error occurred, nonzero otherwise.
         */
        template<typename ExtScal, IntQ ExtInt>
        int Alexander(
            cref<PD_T>    pd,
            ExtScal       arg,
            mref<ExtScal> mantissa,
            mref<ExtInt>  exponent,
            bool          multiply_toQ
        ) const
        {
            if( pd.LinkComponentCount() > Int{1} )
            {
                Msgr::eprint("Alexander", "Argument pd represents a multiple-component link for with the Alexander polynomial is not defined. Aborting.");
                return 1;
            }
            
            if( pd.CrossingCount() > sparsity_threshold + 1 )
            {
                // Use sparse code path.
                Alexander_Strands<true >( pd, arg, mantissa, exponent, multiply_toQ );
            }
            else
            {
                // Use dense code path.
                Alexander_Strands<false>( pd, arg, mantissa, exponent, multiply_toQ );
            }
            
            return 0;
        }
        
        /*!@brief Evaluate the Alexander polynomial of the planar diagram `pd` at the first `arg_count` positions in `args`; then store the resultss mantissas in `mantissas` and their exponents for base 10 in `exponents`.
         *
         * We normalize the Alexander polynomial \f$\Delta\f$ so that
         * \f$\Delta(1) = 1\f$ and \f$\Delta(1/t) = \Delta(t)\f$.
         *
         * @param pd Planar diagram whose invariant shall be computed.
         *
         * @param args Positions in the complex plane where to evaluate.
         *
         * @param arg_count The number of positions on which to evaluate the Alexander polynomial.
         *
         * @param mantissas Where to write the mantissas of the results.
         *
         * @param exponents Where to write the exponents of the results.
         *
         * @param multiply_toQ If set to `true`, the resulting values of the Alexander polynomial are multiplied into with the values already stored in `mantissas` and `exponents`. The use case is to evaluate the Alexander polynomial of the connected sum as the product of the Alexander polynomials of the connected summands.
         *
         * @return `0` if no error occurred, nonzero otherwise.
         */
        template<typename ExtScal, IntQ ExtInt>
        int Alexander(
            cref<PD_T>    pd,
            cptr<ExtScal> args,
            ExtInt        arg_count,
            mptr<ExtScal> mantissas,
            mptr<ExtInt>  exponents,
            bool          multiply_toQ
        ) const
        {
            if( pd.LinkComponentCount() > Int{1} )
            {
                Msgr::eprint("Alexander", "Argument pd represents a multiple-component link for with the Alexander polynomial is not defined. Aborting.");
                return 1;
            }
            
            if( pd.CrossingCount() > sparsity_threshold + Int{1} )
            {
                // Use sparse code path.
                Alexander_Strands<true >(pd, args, arg_count, mantissas, exponents, multiply_toQ);
            }
            else
            {
                // Use dense code path.
                Alexander_Strands<false>(pd, args, arg_count, mantissas, exponents, multiply_toQ);
            }
            
            return 0;
        }
        
        /*!@brief Compute knot determinant of planar diagram `pd` and store its mantissa in `mantissa` and its exponent for base 10 in `exponent`.
         *
         * This routine needs to evaluate onlu the absolute value of Alexander polynomial and only at `t = -1`. This equals the absolute value of the determinant of the Alexander strand matrix, so we can skip the normalization here.
         *
         * @param pd Planar diagram whose invariant shall be computed.
         *
         * @param mantissa Mantissa of the knot determinant.
         *
         * @param exponent Exponent of the knot determinant, base 10.
         *
         * @return `0` if no error occurred, nonzero otherwise.
         */
        template<typename ExtReal, IntQ ExtInt>
        int KnotDeterminant(
            cref<PD_T>    pd,
            mref<ExtReal> mantissa,
            mref<ExtInt>  exponent
        ) const
        {
            if( pd.LinkComponentCount() > Int{1} )
            {
                Msgr::eprint("KnotDeterminant", "Argument pd represents a multiple-component link for with the Alexander polynomial is not defined. Aborting.");
                return 1;
            }
            
            Multiplier_T multiplier;
            
            if( pd.CrossingCount() > sparsity_threshold + 1 )
            {
                // Use sparse code path.
                multiplier = Alexander_Strands_Det<true >(pd, Scal{-1});
            }
            else
            {
                // Use dense code path.
                multiplier = Alexander_Strands_Det<false>(pd, Scal{-1});
            }

            auto [m,e] = multiplier.MantissaExponent10();
            
            // Taking the absolute value is crucial here.
            mantissa = static_cast<ExtReal>(Abs(m));
            exponent = int_cast<ExtInt>(e);
            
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
            return ct_string("Alexander_UMFPACK")
                + "<" + TypeName<Scal>
                + "," + TypeName<Int>
                + "," + TypeName<LInt>
                + ">";
        }
        
    }; // class Alexander_UMFPACK
    
    
} // namespace Knoodle

