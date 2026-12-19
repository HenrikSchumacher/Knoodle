public:


/*!@brief A bucket contains keys of a knot class mod chiral transforms.
 *
 * The class consists of a reference key called `reference` and an array `subbuckets` of four `KeySet_T`. For each instance `g` of `Chiral::Group`, all keys in `subbuckets[ToUnderlying(g)]` need to be of the knot class `K * g`, where `K` is the (still unknown) knot class as `reference` (without modding out chirality).
 */
struct Bucket
{
    using Class_T = Bucket;
    
    Key_T reference;
    
    // One bucket for each group element e, r, m, mr (in that order).
    std::array<KeySet_T,4> subbuckets;
    
//    /*@brief Create an empty bucket. */
//    Bucket() = default;
    
    /*@brief Create a bucket from a key. This key is declared the reference key of this bucket. All newly inserted keys are inserted into the subbucket that corresponds to that key.*/
    Bucket( cref<Key_T> key )
    :   reference { key   }
    {
        subbuckets[0].insert(key);
    }
    
    KeySet_T & operator[]( Chiral::Group g )
    {
        return subbuckets[ToUnderlying(g)];
    }
    
    const KeySet_T & operator[]( Chiral::Group g ) const
    {
        return subbuckets[ToUnderlying(g)];
    }
    
    Size_T Size() const
    {
        return subbuckets[0].size() + subbuckets[1].size() + subbuckets[2].size() + subbuckets[3].size();
    }
    
    bool EmptyQ() const
    {
        return subbuckets[0].empty();
    }
    
    void Clear()
    {
        reference = Key_T();
        subbuckets[0].clear();
        subbuckets[1].clear();
        subbuckets[2].clear();
        subbuckets[3].clear();
    }
    
}; // struct Bucket
