public:

Path_T PlantriPDCodeFile() const
{
    return working_directory / ("PlantriPDCodes_" + StringWithLeadingZeroes(crossing_count,Size_T(2)) + ".txt");
}

Path_T PlantriKeyFile() const
{
    return target_directory / ("PlantriKeys_" + StringWithLeadingZeroes(crossing_count,Size_T(2)) + ".txt");
}

//template<IntQ ExtInt>
void LoadPlantriPDCodes()
{
    TOOLS_PTIMER(timer,MethodName("LoadPlantriPDCodes"));
    
    if( !knot_info_loadedQ )
    {
        Msgr::eprint("LoadPlantriPDCodes", "KnotInfo data not loaded, yet. Please load that first. Aborting.");
        return;
    }
    
    if( plantri_loadedQ )
    {
        Msgr::eprint("LoadPlantriPDCodes", "Plantri data has already been loaded. Aborting.");
        return;
    }
    
    if( failedQ )
    {
        Msgr::eprint("LoadPlantriPDCodes", "Flag failedQ is set to true. Aborting.");
        return;
    }
    
    Tensor1<Key_T,Size_T> input;
    Size_T input_count = 0;
    
    {
        Path_T pd_code_file = PlantriPDCodeFile();
        Msgr::logprint("LoadPlantriPDCodes", "Loading plantri's pd codes from file \"", pd_code_file, "\"." );
        
        Tools::InString s (pd_code_file);

        if( s.FailedQ() )
        {
            Msgr::eprint("LoadPlantriPDCodes", "Failed to open file \"", pd_code_file, "\".");
            failedQ = true;
            return;
        }

        if( s.EmptyQ() )
        {
            Msgr::eprint("LoadPlantriPDCodes", "File \"", pd_code_file, "\" is empty.");
            failedQ = true;
            return;
        }
        
        // s.LineCount() upper bound on (number of inputs) * crossing_count;
//        input = Tensor3<Int,Int>( s.LineCount() / static_cast<Size_T>(crossing_count), crossing_count, Int{4} );
        
        input = Tensor1<Key_T,Size_T>( s.LineCount() / static_cast<Size_T>(crossing_count) );

        Tensor2<Int,Int> pd_code ( crossing_count, Int{4} );
        
        Msgr::logprint("LoadPlantriPDCodes", "Reading inputs...");
        TimeInterval input_timer;
        
        input_timer.Tic();
        while( !s.EmptyQ() && !s.FailedQ() )
        {
            s.TakeArray(pd_code.WriteAccess(),crossing_count, "","\n","\n", Int{4}, ""," ","");
            if( s.FailedQ() )
            {
                Msgr::eprint("LoadPlantriPDCodes", "Reading pd code no. ", input_count, " from file \"", pd_code_file, "\" failed. Current position = ", s.Position(), "; current character code = ", static_cast<int>(s.CurrentChar()),  "."
                );
                return;
            }
            
            input[input_count] = Klut_T::SplitKey(
                PD_T::template FromPDCode<{.signQ = false,.colorQ = false}>(
                    pd_code.data(), crossing_count, false, false
                )
            ).first;
            
            ++input_count;
            
            if( s.EmptyQ() ) { break; }
            
            s.SkipChar('\n');
        }
        input_timer.Toc();
        
        Msgr::logprint("LoadPlantriPDCodes", "Reading inputs done. Number of input diagrams = ", input_count, ". Time elapsed = ", std::format("{:.2f}", input_timer.Duration()), ".");
        
        
        if constexpr ( export_PlantriKeysQ )
        {
            Klut_T::KeysToFile(
                PlantriKeyFile(), input.data(), input_count, static_cast<Size_T>(crossing_count)
            );
        }
        
        if( s.FailedQ() )
        {
            Msgr::eprint("LoadPlantriPDCodes", "Reading inputs failed.");
            failedQ = true;
            return;
        }
    }
    
    if constexpr ( !sieveQ )
    {
        Msgr::wprint("LoadPlantriPDCodes", "Aborting before sieving because `sieveQ` was set to `0`.");
        return;
    }
    
    Msgr::logprint("LoadPlantriPDCodes", "Coarse sieving...");
    print("  Coarse sieving...");
    TimeInterval sieving_timer;
    sieving_timer.Tic();
    
    using SurvivorKey_T  = std::pair<Key_T,Inv_T>;
    using SurvivorHash_T = Tools::Hash<SurvivorKey_T>;
    using SurvivorSet_T  = SetContainer<SurvivorKey_T,SurvivorHash_T>;
    
    std::vector<SurvivorSet_T> thread_survivors (thread_count);
    std::mutex survivor_mutex;
    
    ThreadTensor2<Size_T,Size_T> thread_job_counters (thread_count,Size_T{1},Size_T{0});
    
    // The plantri codes are sorted in a way that many simple diagrams come first and many difficult come last.
    // For the sake of load balancing, we randomly permute the inputs during reading.
    
    auto perm = Permutation<Size_T,Sequential>::RandomPermutation(
        input_count, Size_T(1), reaprs.front().RandomEngine()
    );
    
    // We run through all plantri pd codes and assign all possible combinations of handednesses to the crossings. Then we run a mild simplifier (without Reapr) to sieve out some diagrams that are certainly not pass reduced.
    // We have to do a compromise here because this is the most expensive part of Klutter: We want few survivors, but we cannot afford running Reapr.
    
    print("    progress = ",
        std::format("{:6.2f}",double(0)),
        " %; time elapsed = ",
        std::format("{:.2f}",double(0)), " s."
    );
    
    try
    {
        ParallelDo(
            [&survivor_mutex, &thread_survivors, &thread_job_counters, &perm, &input, &sieving_timer, input_count, this]( Size_T thread )
            {
                TimeInterval thread_timer;
                thread_timer.Tic();
                
                Reapr_T reapr = reaprs[thread];
                Classifier_T classifier;
                SurvivorSet_T survivors;
                
//                SurvivorSet_T & survivors = thread_survivors[thread];
                
                Size_T job_begin = JobPointer(input_count, thread_count, thread    );
                Size_T job_end   = JobPointer(input_count, thread_count, thread + 1);
                
                const UInt64 i_max = (UInt64{1} << crossing_count );
                
                typename PD_T::CrossingStateContainer_T C_state ( crossing_count );
                
                Size_T job_counter = 0;
                
                PD_T pd_0 ( crossing_count ) ;
                pd_0.Unlock();
                
//                 DEBUGGING
//                for( Size_T job = job_begin; job < job_begin + 2; ++job )
                for( Size_T job = job_begin; job < job_end; ++job )
                {
                    Size_T p = perm.GetPermutation()[job];
                    
                    Klut_T::ReadKey(pd_0,input[p]);
                    
                    if( pd_0.LinkComponentCount() > Int{1}) { continue; }
                    
                    for( UInt64 i = 0; i < i_max; ++i )
                    {
                        for( Int j = 0; j < crossing_count; ++j )
                        {
                            C_state [j] = BooleanToCrossingState(get_bit(i,j));
                        }

                        // Since we chirality-transform `pd` later on, we make a copy here.
                        // TODO: It might be a bit easier on the allocator to _read_ into an existing instance of `PD_T`.
                        PD_T pd (
                            crossing_count,
                            pd_0.Crossings().data(),
                            C_state.data(),
                            pd_0.Arcs().data(),
                            pd_0.ArcStates().data()
                        );
                        pd.Unlock();
                        
                        {
                            PDC_T pdc( pd.CachelessCopy() );
                            
                            // TODO: We could speed this up by stopping the simplification as soon as one crossing is removed or a disconnected or split is found. Is it worth the effort?
                            
                            // We only accept pass-reduced diagrams. But we don't run Reapr.
                            // An instance of Reapr is sent only to prevent Simplify from creating its own instance (which will otherwise happen even if it the instance is not employed).
                            pdc.Simplify(reapr,
                                {
                                    .compress_initialQ = false,
                                    .local_opt_level   = 0,
                                    .compressQ         = false,
                                    .embedding_trials  = 0
                                }
                            );
                            
                            // TODO: Make sure that pdc does not contain any spurious invalid diagrams.
                            
                            // We only collect diagrams that can be prime knots with crossing_count crossings.
                            if( (pdc.DiagramCount() > Int{1}) || (pdc[0].CrossingCount() != crossing_count) )
                            {
                                continue;
                            }
                        }
                        
                        // We collect the chirality transforms of the _original_ diagram, not the simplified one. (They should be the same, anyway.) So we don't need pdc anymore.
                        
                        Inv_T inv;
                        
                        if constexpr ( Classifier_T::chirality_agnosticQ )
                        {
                            inv = classifier(pd);
                        }
                        
                        auto record_survivor = [&inv,&classifier,&survivors]( cref<PD_T> pd_ )
                        {
                            if constexpr ( Classifier_T::chirality_agnosticQ )
                            {
                                (void)classifier;
                            }
                            else
                            {
                                inv = classifier(pd_);
                            }
                            survivors.insert({Klut_T::ToKey(pd_),inv});
                        };
                        
                        // TODO: How often do we find a key here that we already know?
                        // TODO: If it happens sufficiently often, it might be worthwhile to push all the 4 diagrams below to a list of identified survivors.
                        
                        // TODO: Record only the minimum of the four keys. This shoudl reduce peek memory.
                        
                        // Handle transform {0,0} of original diagram.
                        record_survivor(pd);
                        
                        // Handle transform {1,0} of original diagram.
                        pd.ChiralityTransform(1,0);
                        record_survivor(pd);
                        
                        // Handle transform {0,1} of original diagram.
                        pd.ChiralityTransform(0,1);
                        record_survivor(pd);
                        
                        // Handle transform {0,1} of original diagram.
                        pd.ChiralityTransform(1,0);
                        record_survivor(pd);
                    }
                    
                    ++job_counter;
                    
                    if( job_counter >= Size_T(100) )
                    {
                        thread_job_counters(thread,Size_T{0}) += job_counter;
                        job_counter = 0;
                        
                        if( thread == Size_T{0} )
                        {
                            Size_T job_count = 0;
                            
                            for( Size_T t = 0; t < thread_count; ++t )
                            {
                                job_count += thread_job_counters(t,Size_T{0});
                            }
                            
                            sieving_timer.Toc();
                            
                            print("    progress = ",
                                std::format("{:6.2f}", Percentage<double>(job_count,input_count)),
                                " %; time elapsed = ",
                                std::format("{:.2f}", sieving_timer.Duration()),
                                " s."
                            );
                        }
                    }
                    
                } // for( Size_T job = job_begin; job < job_end; ++job )
                
                thread_job_counters(thread,Size_T{0}) += job_counter;
                job_counter = 0;
                
                thread_timer.Toc();
                
                Msgr::logprint("LoadPlantriPDCodes", "thread ", thread, " time = ", std::format("{:.2f}", thread_timer.Duration()), "; job_count = ", job_end - job_begin, "." );
                
                {
                    const std::lock_guard<std::mutex> guard (survivor_mutex);
                    
                    Msgr::logprint("LoadPlantriPDCodes", "thread ", thread, " moves survivors to global storage.");
                    
                    thread_survivors[thread] = std::move(survivors);
                    
                    Msgr::logprint("LoadPlantriPDCodes", "thread ", thread, " completed move of survivors.");
                }

            },
            thread_count
                   
        ); // ParallelDo(
    }
    catch ( const std::exception & e )
    {
        Msgr::eprint("LoadPlantriPDCodes", "Caught an exception thrown by ParallelDo: ", std::string_view(e.what()) );
    }
    catch (...)
    {
        Msgr::eprint("LoadPlantriPDCodes", "Caught an unknown exception thrown by ParallelDo.");
    }
    
    sieving_timer.Toc();
    
    print("    progress = ",
        std::format("{:6.2f}", double(100)),
        " %; time elapsed = ",
        std::format("{:.2f}", sieving_timer.Duration()),
        " s."
    );
        
    Msgr::logprint("LoadPlantriPDCodes", "Coarse sieving done. Time elapsed: ", std::format("{:.2f}", sieving_timer.Duration()), " s .");
    
    logprint("Filling subklutters...");
    TimeInterval filling_timer;
    filling_timer.Tic();
    
    // Now the survivors are distributed to the `Subklutter`s.
    for( Size_T thread = 0; thread < thread_count; ++thread )
    {
        for( auto & [key,inv] : thread_survivors[thread] )
        {
            if( I_S.contains(inv) )
            {
                subklutters[I_S[inv]].InsertUnidentifiedKey(key);
            }
        }
    }
    
    thread_survivors = std::vector<SurvivorSet_T>();
    
    filling_timer.Toc();
    logprint("Filling subklutters done. Time elapsed: ", std::format("{:.2f}", filling_timer.Duration()), " s .");
    
    plantri_loadedQ = true;
    
} // LoadPlantriPDCodes
