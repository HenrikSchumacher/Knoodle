#pragma once

#include "../src/KnotInvariants/Alexander_UMFPACK.hpp"

namespace Knoodle
{
    /*! The purpose of this class is to generate the data underlying Klut. */
    
    template<typename Klut_T_>
    class Klutter2 final
    {
    public:
        
        using Klut_T          = Klut_T_;
        using Class_T         = Klutter2;
        using Int             = Klut_T::Int;
        using KnotSymbol_T    = Klut_T::KnotSymbol_T;
        using PDC_T           = Klut_T::PDC_T;
        using PD_T            = PDC_T::PD_T;
        using Reapr_T         = PDC_T::Reapr_T;
        using LinkEmbedding_T = Reapr_T::LinkEmbedding_T;
        using Energy_T        = Reapr_T::Energy_T;
        using Compaction_T    = PDC_T::OrthoDraw_T::CompactionMethod_T;
        using BendMethod_T    = PDC_T::OrthoDraw_T::BendMethod_T;
        
        static constexpr bool import_KnotInfoQ         = 1;
        static constexpr bool export_KnotInfo_verboseQ = 1;
        
        static constexpr bool import_PlantriQ          = 1;
        static constexpr bool export_PlantriKeysQ      = 1;
        
        static constexpr bool sieveQ                   = 1;
        static constexpr bool refineQ                  = 1;
        static constexpr bool export_VerboseTableQ     = 1;
        static constexpr bool export_TableQ            = 1;
        
        // The type `Int` is used only in `PlanarDiagramComplex` and related things. Since we only generate diagrams with very few crossings, a rather small type will suffice here. But in the end, this type does not matter much.
        

        
        static constexpr Size_T max_crossing_count   = Klut_T::max_crossing_count;
        static constexpr bool   chirality_compressQ  = Klut_T::chirality_compressQ;
        static constexpr bool   use_chiral_siblingsQ = Klut_T::use_chiral_siblingsQ;
        
        using CodeInt = Klut_T::CodeInt;
        using Id_T    = Klut_T::Id_T;
                
        static constexpr bool debugQ = false;
//        static constexpr bool debugQ = true;
        
        using Key_T            = Klut_T::Key_T;
        using Hash_T           = Tools::Hash<Key_T>;
        using KeySet_T         = SetContainer<Key_T,Hash_T>;
        using Lut_T            = AssociativeContainer<Key_T,Id_T,Hash_T>;
        using Path_T           = Klut_T::Path_T;
        
        using KnotSymbolList_T = Klut_T::KnotSymbolList_T;
        using KnotSymbolLut_T  = Klut_T::KnotSymbolLut_T;

        
//        using NameList_T  = Klut_T::NameList_T;
        
        static constexpr Size_T KeyLength  = Key_T::ByteCount();
        static constexpr Key_T  InvalidKey = Klut_T::InvalidKey;
        static constexpr std::endian external_endian = Klut_T::external_endian;
        
        
        enum class Flag_T : int
        {
            NoChange               =  0,
            Changed                =  1,
            Identified             =  2,
            SimplerDiagramDetected =  3,
            Failure                = -1
        };
        
        struct KlutterSettings_T
        {
            Size_T c_min            = 3;
            Size_T c_max            = 13;
            Size_T thread_count     = 1;
            Size_T embedding_trials = 2;
            Size_T rotation_trials  = 2;
            Size_T max_iter         = 20;
        };
        
        // We use the classifier for parallelization.
        // Diagrams with the same value under Classifier land in the same Subklutter, and distinct Subklutters can be run in parallel.
        
//#include "Klutter2/DummyClassifier.hpp"
//#include "Klutter2/Alexander2.hpp"
#include "Klutter2/KnotDeterminant.hpp"
        
    public:
        
//        using Classifier_T = DummyClassifier;
//        using Classifier_T = Alexander2;
        using Classifier_T = KnotDeterminant;

        using Inv_T = Classifier_T::Result_T;
        
        // TODO: Fuse them to one integer.
        using SubbucketIdx_T = std::pair<Id_T,Chiral::Group>;

#include "Klutter2/Bucket.hpp"
#include "Klutter2/Subklutter.hpp"
        
    public:

        using Msgr = Tools::Messenger<Class_T>;

        template<typename A>
        static consteval auto MethodName( const A & tag )
        {
            return Msgr::MethodName(tag);
        }
        
        static consteval auto ClassName()
        {
            return ct_string("Klutter2<") + Klut_T::ClassName() + ">";
        }
        
    private:
        
        Path_T working_directory;
        Path_T target_directory;
        Int    crossing_count = 0;
        Size_T thread_count = 1;
        
        static constexpr Reapr_T::Settings_T reapr_settings {
            .permute_randomQ     = true,
            .energy              = Energy_T::TV_MCF_Simplex,
            .ortho_draw_settings = {
                .bend_method              = BendMethod_T::Bends_MCF_Simplex,
                .randomize_bends          = 2,
                .randomize_virtual_edgesQ = true,
                .compaction_method        = Compaction_T::TopologicalNumbering,
    //        .compaction_method        = Compaction_T::Length_MCF_Simplex,
            },
            .scaling             = 3.
        };
        
        
        // A list of _all_ knot symbols for this number of crossings. The position of a KnotSymbol in this list is referred to as the `internal knot_id`.
        KnotSymbolList_T symbols;
        // We can look up the internal knot_id of each KnotSymbol_T here.
        // TODO: If the KnotSymbols_T in `symbols` are sorted, this might be obsolete. On the other hand, it is by far not the biggest data structure here.
        KnotSymbolLut_T  symbol_lut;
        

        // A Reapr_T for every thread.
        std::vector<Reapr_T> reaprs;
                
        // This maps values computed by `Classifier_T` to the the `Subklutter` that is responsible for all diagrams with that value.
        // For each invariant, we look up the according `Subklutter` in `subklutter`.
        AssociativeContainer<Inv_T,Size_T> I_S;

        // A subklutter for each attained value of the the invariant. We like this to be a simple array (not an associative container) so that we can simply use `ParallelDo_Dynamic` for parallelization. This is also why `I_S` is needed.
        std::vector<Subklutter> subklutters;
        
        bool failedQ = false;
        bool knot_info_loadedQ = false;
        bool plantri_loadedQ = false;
        
    public:
        
        Klutter2() = default;
        
        template<IntQ ExtInt, IntQ ExtInt2>
        Klutter2(
            cref<Path_T> working_directory_,
            cref<Path_T> target_directory_,
            const ExtInt crossing_count_,
            const ExtInt2 thread_count_
        )
        :   working_directory { working_directory_                     }
        ,   target_directory  { target_directory_                      }
        ,   crossing_count    { int_cast<Int>(crossing_count_)         }
        ,   thread_count      { Max(Size_T(1),ToSize_T(thread_count_)) }
        ,   reaprs            { thread_count, reapr_settings }
        {
            if( std::cmp_greater(crossing_count,max_crossing_count) )
            {
                Msgr::eprint("Reset", "Only works for ", max_crossing_count, " crossings or less.");
                crossing_count = 0;
            }
        }

        Int CrossingCount() const
        {
            return crossing_count;
        }
        
        Size_T ThreadCount() const
        {
            return thread_count;
        }
        
        cref<Path_T> WorkingDirectory() const
        {
            return working_directory;
        }

        Size_T KnotTypeCount() const
        {
            return symbols.size();
        }
        
        Size_T CodeSize() const
        {
            return Size_T(crossing_count);
        }

        Size_T SubklutterCount() const
        {
            return subklutters.size();
        }
        
        bool KnotInfoLoadedQ() const
        {
            return knot_info_loadedQ;
        }
        
        bool PlantriLoadedQ() const
        {
            return plantri_loadedQ;
        }
        
        std::vector<Inv_T> InvariantsToSubklutters_Keys() const
        {
            std::vector<Inv_T> a( I_S.size() );
            
            Size_T i = 0;
            
            for( auto [inv,sub] : I_S )
            {
                a[i] = inv;
                ++i;
            }
            
            return a;
        }
        
        std::vector<Size_T> InvariantsToSubklutters_Values() const
        {
            std::vector<Size_T> a( I_S.size() );
            
            Size_T i = 0;
            
            for( auto [inv,sub] : I_S )
            {
                a[i] = sub;
                ++i;
            }
            
            return a;
        }

        
        Size_T KeyCount() const
        {
            return IdentifiedKeyCount();
        }
        
        Size_T IdentifiedKeyCount() const
        {
            Size_T result = 0;
            
            for( const auto & subklutter : subklutters )
            {
                result += subklutter.IdentifiedKeyCount();
            }
            return result;
        }
        
        Size_T UnidentifiedKeyCount() const
        {
            Size_T result = 0;
            
            for( const auto & subklutter : subklutters )
            {
                result += subklutter.UnidentifiedKeyCount();
            }
            return result;
        }
        
//        Size_T IdentifiedBucketCount() const
//        {
//            Size_T result = 0;
//
//            for( const auto & subklutter : subklutters )
//            {
//                result += subklutter.IdentifiedBucketCount();
//            }
//            return result;
//        }
        
        Size_T BucketCount() const
        {
            Size_T result = 0;
            
            for( const auto & subklutter : subklutters )
            {
                result += subklutter.BucketCount();
            }
            return result;
        }
        
        
        Size_T MaxSubklutterKeyCount() const
        {
            Size_T result = 0;
            
            for( auto & subklutter : subklutters )
            {
                result = Max(result, subklutter.IdentifiedKeyCount());
            }
            
            return result;
        }
        
        Tensor1<Size_T,Size_T> SubklutterKeyCounts() const
        {
            Tensor1<Size_T,Size_T> result ( subklutters.size() );
            
            for( Size_T i = 0; i < subklutters.size(); ++i )
            {
                result[i] = subklutters[i].IdentifiedKeyCount();
            }
            
            return result;
        }
        

        bool FailedQ() const
        {
            return failedQ;
        }
        
        bool SucceededQ() const
        {
            return !failedQ && knot_info_loadedQ && plantri_loadedQ && (UnidentifiedKeyCount() == Size_T{0});
        }

        
    public:
        
#include "Klutter2/KnotInfo.hpp"
#include "Klutter2/Plantri.hpp"
#include "Klutter2/Refine.hpp"
#include "Klutter2/Export.hpp"
#include "Klutter2/CreateTables.hpp"

        Flag_T GenerateUnidentified(
            const Size_T embedding_trials,
            const Size_T rotation_trials
        )
        {
            if( !knot_info_loadedQ )
            {
                Msgr::wprint("GenerateUnidentified", "No data from KnotInfo loaded, yet. Call LoadKnotInfo first.");
                return Flag_T::NoChange;
            }
            
            if( !plantri_loadedQ )
            {
                Msgr::wprint("GenerateUnidentified", "No pd codes from plantri loaded, yet. Call LoadPlantriPDCodes first.");
                return Flag_T::NoChange;
            }
            
            Flag_T flag = Flag_T::NoChange;
            
            
            ThreadTensor2<double,Size_T> thread_time ( thread_count, 1, 0. );
            ThreadTensor2<Size_T,Size_T> thread_info ( thread_count, 1, Size_T{0} );
            
            Do<Parallel,Dynamic>(
                [this,embedding_trials,rotation_trials,&thread_time,&thread_info](
                    Size_T thread, Size_T idx
                )
                {
                    TimeInterval thread_timer;
                    thread_timer.Tic();

                    if( subklutters[idx].UnidentifiedKeyCount() > Size_T(0) )
                    {
                        // TODO: Message passing.
                        (void)subklutters[idx].GenerateUnidentified(
                            reaprs[thread], embedding_trials, rotation_trials
                        );
                        ++thread_info(thread,0);
                    }
                    
                    thread_timer.Toc();
                    thread_time(thread,0) += thread_timer.Duration();
                },
                subklutters.size(), thread_count
            );
            
            for( Size_T thread = 0; thread < thread_count; ++thread )
            {
                Msgr::logprint("GenerateUnidentified", "thread ", thread, " time = ", thread_time(thread,Size_T{0}), "; job_count = ", thread_info(thread,Size_T{0}), "." );
            }
            
            return flag;
        }
        
    
    }; // class Klutter2
    
} // namespace Knoodle

