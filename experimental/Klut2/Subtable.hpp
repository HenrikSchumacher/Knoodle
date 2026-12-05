public: 


// Stores and looks up data for a fixed number of crossings.
class Subtable
{
public:
    
    friend Klut;
    
    using Class_T = Subtable;
    
    // For a weird reason, the routine `Load` will complain if this is placed at the end of the class.
    
    using Msgr = Tools::Messenger<Class_T>;
           
    template<typename A>
    static consteval auto MethodName( const A & tag )
    {
        return Msgr::MethodName(tag);
    }

    static consteval auto ClassName()
    {
        return ct_string("Klut2::Subtable");
    }
    
private:
    
    Size_T c_count = 0;
    Path_T k_file;
    Path_T v_file;
    
    Lut_T lut;
    NameList_T knot_names;
    
    bool loadedQ = false;
    bool failedQ = false;
    
public:
    
    Subtable() = default;
    
    Subtable(
        const Size_T crossing_count,
        cref<Path_T> key_file,
        cref<Path_T> value_file
    )
    :   c_count { crossing_count }
    ,   k_file  { key_file       }
    ,   v_file  { value_file     }
    {
        
        constexpr auto msg = ct_string(". Aborting with empty table.");
        
        if( crossing_count > max_crossing_count )
        {
            Msgr::eprint(MethodName("Subtable"), "Requested number of crossings ", crossing_count, "is too big", msg);
            failedQ = true;
            return;
        }

        // A missing file is not an error: the table just stops short of this
        // many crossings (see Klut's constructor). A file that cannot even be
        // checked -- e.g., under a directory without search permission -- is;
        // and the throwing overload of exists would escape this constructor.
        std::error_code k_ec;
        std::error_code v_ec;

        // exists(path, ec) returns false for a missing file too, with ec CLEAR.
        // Only a set ec means the check itself failed.
        const bool k_existsQ = std::filesystem::exists(k_file, k_ec);
        const bool v_existsQ = std::filesystem::exists(v_file, v_ec);

        if( k_ec )
        {
            Msgr::eprint("Subtable", "Could not check for \"", k_file, "\": ", k_ec.message(), msg);
        }

        if( v_ec )
        {
            Msgr::eprint("Subtable", "Could not check for \"", v_file, "\": ", v_ec.message(), msg);
        }
        
        if( !k_existsQ )
        {
            Msgr::eprint("Subtable", "Could not find file \"", k_file, "\"", msg);
            Fail();
            return;
        }
        
        if( !v_existsQ )
        {
            Msgr::eprint("Subtable", "Could not find file \"", v_file, "\"", msg);
            Fail();
            return;
        }
        
        lut = Lut_T::FromFile(k_file);
        
        if( lut.FailedQ() )
        {
            Msgr::eprint("Read", "Could not load key lookup table", msg );
            Fail();
            return;
        }

        knot_names = NameList_T::FromFile(v_file);
        
        if( std::cmp_equal(knot_names.CharCount(), 0) )
        {
            Msgr::eprint("Read", "Could not load name lookup table", msg );
            Fail();
            return;
        }
        
        loadedQ = !failedQ;
    }
    
    bool FailedQ() const
    {
        return failedQ;
    }
    
    bool LoadedQ() const
    {
        return loadedQ;
    }
    
    [[deprecated("We removed lazy loading as it was a footgun. This function is a dummy now and only there for backward compatibility.")]]
    void RequireTable() {}
        
private:
    
    
    // Fail without leaving a partial table behind: SubtableNames, SubtableIDs,
    // and SubtableCodes export whatever is loaded.
    void Fail()
    {
        // We intentionally use methods the will deallocate (and maybe reallocate) buffers.
        lut = Lut_T{};
        knot_names = NameList_T{};
        failedQ = true;
        loadedQ = false;
    }
    
public:
    
    Size_T CrossingCount() const
    {
        return c_count;
    }
    
    Size_T KeyCount() const
    {
        return ToSize_T(lut.KeyCount());
    }
    
    Size_T KnotTypeCount() const
    {
        return ToSize_T(knot_names.StringCount());
    }
    
    Size_T AllocatedByteCount() const
    {
        Size_T byte_count = 0;
        
        byte_count += lut.AllocatedByteCount();
        byte_count += knot_names.AllocatedByteCount();
                
        return byte_count;
    }
    
    Size_T MaxNameSize() const
    {
        return knot_names.MaxStringSize();
    }
    
    Lut_T::FindResult_T FindId( cref<Key_T> key ) const
    {
        return lut.Find(key);
    }
    
    std::string_view KnotName( Id_T id ) const
    {
        return knot_names[id];
    }
    
    std::string_view FindName( cref<Key_T> key )
    {
        Lut_T::FindResult_T result = lut.Find(key);
        
        switch( result.err )
        {
            case Flag_T::Success      : return KnotName(result.val);
            case Flag_T::NotLoaded    : return "NotLoaded";
            case Flag_T::Failed       : return "Failed";
            case Flag_T::NotFound     : return "NotFound";
            case Flag_T::InvalidQuery : return "InvalidQuery";
            default                   : return "Failed";
        }
    }
    
    template<IntQ T = Lut_T::Byte_T, IntQ ExtInt = Size_T>
    Tensor2<T,ExtInt> Codes() const
    {
        return lut.KeyByteSequences<T,ExtInt>();
    }

    const Tensor1<Lut_T::Value_T,Size_T> & Ids() const
    {
        return lut.Values();
    }
                   
    const StringList<NameList_T::Int> & KnotNames() const
    {
        return knot_names;
    }
    
}; // class Subtable
