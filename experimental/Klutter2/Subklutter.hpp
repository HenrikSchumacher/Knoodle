// TODO: Make Subklutter private.

struct Subklutter
{
    using Class_T = Subklutter;
    
    Lut_T identified_lut;
    Lut_T unidentified_lut;
//    AssociativeContainer<Id_T,KeySet_T> identified_buckets;
    std::vector<KeySet_T> unidentified_buckets;
    std::vector<Key_T> stack;
    
    // I am not so happy having pointer here that is not hidden; preferably, this would be a reference to be set by the constructor. Alas, at the time the constructor is called, the list of knot symbols is not yet loaded and the final pointer is unknown.
    // So, this is brittle, but Subklutter is not supposed to be used outside Klutter, so it might be okay.
    const KnotSymbol_T * symbols = nullptr;
    
    Int  crossing_count = 0;
    Id_T unidentified_id  = 0;
    
public:
    
    using Msgr = Tools::Messenger<Class_T>;

    template<typename A>
    static consteval auto MethodName( const A & tag )
    {
        return Msgr::MethodName(tag);
    }
    
    static consteval auto ClassName()
    {
        return ct_string("Subklutter<") + TypeName<Int> + ">";
    }
    
    
public:
    
    Subklutter() = delete;
    
    Subklutter( const Int crossing_count_ )
    :   crossing_count { crossing_count_ }
    {}
    
    ~Subklutter() = default;
    
    
    Size_T IdentifiedKeyCount() const
    {
        return identified_lut.size();
    }
    
    Size_T UnidentifiedKeyCount() const
    {
        return unidentified_lut.size();
    }
    
//    Size_T IdentifiedBucketCount() const
//    {
//        return identified_buckets.size();
//    }
    
    Size_T UnidentifiedBucketCount() const
    {
        Size_T count = 0;
        
        for( const auto & bucket : unidentified_buckets )
        {
            count += !bucket.empty();
        }
        return count;
    }
    
    /*!@brief Insert a key `key` as number `id` into `identified_lut`. This should be called only by LoadKnotInfo.*/
    int InsertIdentifiedKey( cref<Key_T> key, Id_T id )
    {
        // This is called only by LoadKnotInfo.
        if constexpr ( debugQ )
        {
            Msgr::logprint("InsertIdentifiedKey", ToString(key), ",", id, ")");
        }

        if( Klut_T::CrossingCount(key) != crossing_count )
        {
            if constexpr ( debugQ )
            {
                Msgr::logprint("InsertIdentifiedKey", "CrossingCount(key) does not coincide with crossing_count. Key ignored.");
            }
            return 2;
        }
        
        auto [iter,insertedQ] = identified_lut.insert({key,id});
        
        // If we did not insert, then communicate this upstream.
        return insertedQ ? 0 : 1;
    }
    
    bool InsertUnidentifiedKey( cref<Key_T> key )
    {
        // This is called only by LoadPlantriPDCodes, which makes sure that with each key also its chiral siblings will be inserts at some point.
        
        [[maybe_unused]] auto tag = [](){ return MethodName("InsertUnidentifiedKey"); };
        
        if constexpr ( debugQ )
        {
            Msgr::logprint("InsertUnidentifiedKey", "(", ToString(key), ")");
        }

        if( Klut_T::CrossingCount(key) > crossing_count )
        {
            Msgr::eprint("InsertUnidentifiedKey", "Diagram with too many crossings detected. Something must be wrong. Aborting.");
            TOOLS_DUMP(crossing_count);
            TOOLS_DUMP(Klut_T::CrossingCount(key));
            return true;
        }
        
        if( identified_lut.contains(key) )
        {
            // Nothing to be done here.
            return false;
        }
        
        if( unidentified_lut.contains(key) )
        {
            // Nothing to be done here.
            return false;
        }
        
        unidentified_lut[key] = unidentified_buckets.size();
        unidentified_buckets.push_back(KeySet_T());
        unidentified_buckets.back().insert(key);
        
        return false;
    }
    
    
    template<bool cleanse_lutQ>
    void DeleteUnidentifiedBucket( Size_T uid )
    {
        if constexpr ( debugQ )
        {
            Msgr::logprint("DeleteUnidentifiedBucket", "<", to_ct_string(cleanse_lutQ), ">(", uid, ")");
        }
        
        if constexpr ( cleanse_lutQ )
        {
            for( const Key_T & key : unidentified_buckets[uid] )
            {
                unidentified_lut.erase(key);
            }
        }
        
        const Size_T p = uid + Id_T(1);
        
        if( p == unidentified_buckets.size() )
        {
            unidentified_buckets.pop_back();
            while( !unidentified_buckets.empty() && unidentified_buckets.back().empty() )
            {
                unidentified_buckets.pop_back();
            }
        }
        else if( p < unidentified_buckets.size() )
        {
            unidentified_buckets[uid] = KeySet_T();
        }
    }
    
    void IdentifyBucket( Size_T uid, Id_T id )
    {
        // TODO: Let it act on all chiral siblings: there are buckets `uid_10`, `uid_11`, `uid_01` that are also identified now.
        
        if constexpr ( debugQ )
        {
            Msgr::logprint("IdentifyBucket","(", uid, ",", id, ")");
        }

        if constexpr ( debugQ )
        {
            logvalprint("unidentified_buckets[uid].size()",unidentified_buckets[uid].size());
//            logvalprint("identified_buckets[id].size()",identified_buckets[id].size());
        }
        
//        mref<KeySet_T> bucket = identified_buckets[id];
        
        for( const Key_T & key : unidentified_buckets[uid] )
        {
            if constexpr ( debugQ )
            {
                logvalprint("key in unidentified_buckets[uid]",key);
                logvalprint("unidentified_lut[key]",unidentified_lut[key]);
            }
//            bucket.insert(key);
            identified_lut[key] = id;
        }
        
        if constexpr ( debugQ )
        {
            Msgr::logprint("DeleteUnidentifiedBucket","<true>(", uid, ");");
        }
        
        DeleteUnidentifiedBucket<true>(uid);
    }
    
    Size_T MergeIntoUnidentifiedBucket( Size_T uid_0, Size_T uid_1 )
    {
        if constexpr ( debugQ )
        {
            Msgr::logprint("MergeIntoUnidentifiedBucket", "(", uid_0, ",", uid_1, ")");
        }
        
        // We always merge into the smaller id.
        // We return the id of the persisting bucket.
        
        if( uid_0 == uid_1 ) { return uid_0; }
        
        auto [i_0,i_1] = MinMax(uid_0,uid_1);
        
        if constexpr ( debugQ )
        {
            logvalprint("i_0",i_0);
            logvalprint("i_1",i_1);
            
            // TODO: We might want to swap the buckets so that buckets[i_0] is the smaller bucket.
            // TODO: Alas, we have to be careful: just swapping the buckets is not enough; we also have to edit the lut entries. Bad idea!
        }
        
        if constexpr ( debugQ )
        {
            logvalprint("unidentified_buckets[i_0].size()",unidentified_buckets[i_0].size());
            logvalprint("unidentified_buckets[i_1].size()",unidentified_buckets[i_1].size());
        }
        
        KeySet_T & bucket = unidentified_buckets[i_0];
        
        for( const Key_T & key : unidentified_buckets[i_1] )
        {
            if constexpr ( debugQ )
            {
                logvalprint("key in bucket[i_1]",key);
                logvalprint("unidentified_lut[key]",unidentified_lut[key]);
            }
            bucket.insert(key);
            unidentified_lut[key] = i_0;
        }
        
        if constexpr ( debugQ )
        {
            logvalprint("i_0",i_0);
            logvalprint("i_1",i_1);
            logprint("DeleteUnidentifiedBucket<false>(i_1);");
        }
        
        // We do not want to erase the lut-entries that belong to this bucket because we have already set them to the correct values.
        DeleteUnidentifiedBucket<false>(i_1);
        
        return i_0;
    }
    
#include "Subklutter/GenerateUnidentified.hpp"
    
}; // struct Subklutter
