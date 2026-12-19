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
        s.TakeArray(pd_code.WriteAccess(), crossing_count, "","\n","\n", Int{4}, ""," ","");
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
    
    if constexpr ( !sieveQ )
    {
        Msgr::wprint("LoadPlantriPDCodes", "Aborting before sieving because `sieveQ` was set to `0`.");
        return;
    }
    
    Msgr::logprint("LoadPlantriPDCodes", "Coarse sieving...");
    print("  Coarse sieving...");
    TimeInterval sieving_timer;
    sieving_timer.Tic();
    
//    using SurvivorKey_T  = std::pair<Key_T,Inv_T>;
//    using SurvivorHash_T = Tools::Hash<SurvivorKey_T>;
//    using SurvivorSet_T  = SetContainer<SurvivorKey_T,SurvivorHash_T>;
    
//    std::vector<SurvivorSet_T> thread_survivors (thread_count);
//    std::mutex survivor_mutex;
    
    std::vector<std::mutex> subklutter_mutexes ( I_S.size() );
    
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
            [&subklutter_mutexes, &thread_job_counters, &perm, &input, &sieving_timer, input_count, this]( Size_T thread )
            {
                TimeInterval thread_timer;
                thread_timer.Tic();
                
                Reapr_T reapr = reaprs[thread];
                Classifier_T classifier;
                
                Size_T job_begin = JobPointer(input_count, thread_count, thread    );
                Size_T job_end   = JobPointer(input_count, thread_count, thread + 1);
                

                // TODO: Can we reduce the number of diagrams we have to generate. We mod out reflections after all?
                const UInt64 i_max = (UInt64{1} << (crossing_count - 1) );
                
                Size_T job_counter = 0;
                
                PD_T pd ( crossing_count ) ;
                pd.Unlock();

                for( Size_T job = job_begin; job < job_end; ++job )
                {
                    Size_T p = perm.GetPermutation()[job];
                    
                    Klut_T::ReadKey(pd,input[p]);
                    
                    if( pd.LinkComponentCount() > Int{1}) { continue; }
                    
                    for( UInt64 i = 0; i < i_max; ++i )
                    {
                        // Here we require the guarantee that the crossings in `pd` are ordered exactly as in the key `input[p]`.
                        for( Int c = 0; c < crossing_count; ++c )
                        {
                            if( pd.CrossingRightHandedQ(c) != get_bit(i,c) )
                            {
                                pd.SwitchCrossing(c);
                            }
                        }
                        
                        static_assert(Classifier_T::chirality_agnosticQ,"");
                        
                        {
                            PDC_T pdc( pd.CachelessCopy() );
                            
                            // TODO: We could speed this up by stopping the simplification as soon as one crossing is removed or a disconnected or a split is found. Is it worth the effort?
                            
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
                            
                            // We only collect diagrams that can be prime knots with crossing_count crossings.
                            if( (pdc.DiagramCount() > Int{1}) || (pdc[0].CrossingCount() != crossing_count) )
                            {
                                continue;
                            }
                        }
                        
                        
                        // TODO: Check what is faster to do first: culling by invariant or culling by simplification.
                        
                        Inv_T inv = classifier(pd);
                        
                        auto subklutter_iter = I_S.find(inv);
                        
                        if( subklutter_iter== I_S.end() ) { continue; }
                        
                        Size_T subklutter_idx = subklutter_iter->second;
                        
                        // We collect the maximal chiral sibling of the _original_ diagram, not the simplified one. (They should be the same, anyway.) So we don't need pdc anymore.

                        auto [key,g] = Klut_T::ToMaximalKey(pd);
                        
                        {
                            // Since we insert quite seldomly and because the invariant we uses spreads quite well, there should be only little locking.
                            std::lock_guard guard ( subklutter_mutexes[subklutter_idx] );
                            
                            this->subklutters[subklutter_idx].InsertUnidentifiedKey(key);
                        }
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

            },
            thread_count
                   
        ); // ParallelDo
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
    
    plantri_loadedQ = true;
    
} // LoadPlantriPDCodes
