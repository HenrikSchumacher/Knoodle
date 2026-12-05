public:

Path_T PlantriPDCodeFile() const
{
    return working_directory / ("PlantriPDCodes_" + StringWithLeadingZeroes(crossing_count,Size_T(2)) + ".txt");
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
    
    Tensor3<Int,Int> input;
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
        input = Tensor3<Int,Int>( s.LineCount() / static_cast<Size_T>(crossing_count), crossing_count, Int{4} );

        Tensor2<Int,Int> pd_code ( crossing_count, Int{4} );
        
        logprint("Reading inputs...");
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
            pd_code.Write(input.data(input_count));
            ++input_count;
            
            if( s.EmptyQ() ) { break; }
            
            s.SkipChar('\n');
        }
        input_timer.Toc();
        
        logprint("Reading inputs done. Time elapsed = ", input_timer.Duration() ,".");
        
        if( s.FailedQ() )
        {
            Msgr::eprint("LoadPlantriPDCodes", "Reading inputs failed.");
            failedQ = true;
            return;
        }
    }
    
    using SurvivorKey_T  = std::pair<Key_T,Invariant_T>;
    using SurvivorHash_T = Tools::Hash<SurvivorKey_T>;
    using SurvivorSet_T  = SetContainer<SurvivorKey_T,SurvivorHash_T>;
    
    std::vector<SurvivorSet_T> thread_survivors (thread_count);
    
    // The plantri codes are sorted in a way that many simple diagrams come first and many difficult come last.
    // For the sake of load balancing, we randomly permute the inputs during reading.
    
    auto perm = Permutation<Size_T,Sequential>::RandomPermutation(
        input_count, Size_T(1), reaprs.front().RandomEngine()
    );
    
    // We run through all plantri pd codes and assign all possible combinations of handednesses to the crossings. Then we run a mild simplifier (without Reapr) to sieve out some diagrams that are certainly not pass reduced.
    // We have to do a compromise here because this is the most expensive part of Klutter: We want few survivors, but we canno
    
    logprint("Coarse sieving...");
    TimeInterval sieving_timer;
    sieving_timer.Tic();
    ParallelDo(
        [&thread_survivors, &perm, &input, input_count, this]( Size_T thread )
        {
            TimeInterval thread_timer;
            thread_timer.Tic();
            
            Reapr_T reapr = reaprs[thread];
            Classifier_T classifier;
            SurvivorSet_T survivors;
            
            Size_T job_begin = JobPointer(input_count, thread_count, thread    );
            Size_T job_end   = JobPointer(input_count, thread_count, thread + 1);
            
            const UInt64 i_max = (UInt64{1} << crossing_count );
            typename PD_T::CrossingStateContainer_T C_state (crossing_count);
            
            for( Size_T job = job_begin; job < job_end; ++job )
            {
                Size_T p = perm.GetPermutation()[job];
                
                PD_T pd_0 = PD_T::template FromPDCode<{.signQ = false,.colorQ = false}>(
                    input.data(p), crossing_count, false, false
                );
                
                if( pd_0.LinkComponentCount() > Int{1}) { continue; }
                
                for( UInt64 i = 0; i < i_max; ++i )
                {
                    for( Int j = 0; j < crossing_count; ++j )
                    {
                        C_state [j] = BooleanToCrossingState(get_bit(i,j));
                    }

                    PD_T pd (
                        crossing_count,
                        pd_0.Crossings().data(),
                        C_state.data(),
                        pd_0.Arcs().data(),
                        pd_0.ArcStates().data()
                    );
                    
                    PDC_T pdc( pd.CachelessCopy() );
                    
                    // We only accept pass-reduced diagrams. But we don't run Reapr.
                    pdc.Simplify(reapr, {.embedding_trials = 0});
                    
                    // TODO: Make sure that pdc does not contain any spurious invalid diagrams.

                    // We only collect diagrams that can be prime knots with crossing_count crossings.
                    if( (pdc.DiagramCount() > Int{1}) || (pdc[0].CrossingCount() != crossing_count) )
                    {
                        continue;
                    }
                    
                    for( bool mirrorQ : {false,true} )
                    {
                        for( bool reverseQ : {false,true} )
                        {
                            // We collect the chirality transforms of the _original_ diagram, not the simplified one.
            
                            PD_T pd_1 = pdc[0].CachelessCopy();
                            pd_1.ChiralityTransform(mirrorQ,reverseQ);
            
                            const Invariant_T invariant = classifier(pd_1);

                            survivors.insert({ToKey(pd_1),invariant});
                        }
                    }
                }
                
            } // for( Size_T job = job_begin; job < job_end; ++job )
            
            thread_survivors[thread] = std::move(survivors);
            
            thread_timer.Toc();
            Msgr::logprint("LoadPlantriPDCodes", "thread ", thread, " time = ", thread_timer.Duration(), "; job_count = ", job_end - job_begin,  "." );
        },
        thread_count
    );
    sieving_timer.Toc();
        
    logprint("Coarse sieving done. Time elapsed: ", sieving_timer.Duration(), " s .");

    logprint("Filling subklutters...");
    TimeInterval filling_timer;
    filling_timer.Tic();
    
    // Now the survivors are distributed to the `Subklutter`.
    for( Size_T thread = 0; thread < thread_count; ++thread )
    {
        for( auto & [key,invariant] : thread_survivors[thread] )
        {
            if( I_S.contains(invariant) )
            {
                subklutters[I_S[invariant]].InsertUnidentifiedKey(key);
            }
        }
    }
    
    thread_survivors = std::vector<SurvivorSet_T>();
    
    filling_timer.Toc();
    logprint("Filling subklutters done. Time elapsed: ", filling_timer.Duration(), " s .");
    
    plantri_loadedQ = true;
    
} // LoadPlantriPDCodes
