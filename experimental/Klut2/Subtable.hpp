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
    
    Size_T crossing_count = 0;
    Path_T table_file;
    Path_T symbol_file;
    
    Lut_T lut;
//    NameList_T knot_names;
    
    KnotSymbolList_T symbols;
    
    bool loadedQ = false;
    bool failedQ = false;
    
public:
    
    Subtable() = default;
    
    Subtable(
        const Size_T crossing_count_,
        cref<Path_T> table_file_,
        cref<Path_T> symbol_file_
    )
    :   crossing_count { crossing_count_ }
    ,   table_file     { table_file_     }
    ,   symbol_file    { symbol_file_    }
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
        std::error_code table_ec;
        std::error_code symbol_ec;

        // exists(path, ec) returns false for a missing file too, with ec CLEAR.
        // Only a set ec means the check itself failed.
        const bool table_file_existsQ = std::filesystem::exists(table_file, table_ec);
        const bool symbol_file_existsQ = std::filesystem::exists(symbol_file, symbol_ec);

        if( table_ec )
        {
            Msgr::eprint("Subtable", "Could not check for \"", table_file, "\": ", table_ec.message(), msg);
        }

        if( symbol_ec )
        {
            Msgr::eprint("Subtable", "Could not check for \"", symbol_file, "\": ", symbol_ec.message(), msg);
        }
        
        if( !table_file_existsQ )
        {
            Msgr::eprint("Subtable", "Could not find file \"", table_file, "\"", msg);
            Fail();
            return;
        }
        
        if( !symbol_file_existsQ )
        {
            Msgr::eprint("Subtable", "Could not find file \"", symbol_file, "\"", msg);
            Fail();
            return;
        }
        
        lut = Lut_T::FromFile(table_file);
        
        if( lut.FailedQ() )
        {
            Msgr::eprint("Subtable", "Could not load key lookup table", msg );
            Fail();
            return;
        }

        // TODO: Insert some checks. Use compressed format.
        
        // Must be compatible with Klutter_T::ExportKnotSymbols.
        
        {
            Tools::InString s (symbol_file);

            if( s.FailedQ() )
            {
                Msgr::eprint("Subtable", "Could not find symbol file \"", symbol_file,"\"", msg);
                Fail();
                return;
            }
            
            Size_T cc_count = 0;
            Id_T   knot_count = 0;
            
            s.SkipChars("crossing_count ");
            s.Take(cc_count);
            s.SkipChar('\n');
            s.SkipChars("knot_count ");
            s.Take(knot_count);
            
            if( s.FailedQ() )
            {
                Msgr::eprint("Subtable", "Could not read the second header line of symbol file \"", symbol_file,"\"", msg);
                failedQ = true;
                return;
            }
            
            symbols = KnotSymbolList_T(knot_count);
        
            KnotSymbol_T K;
            K.c = static_cast<KnotSymbol_T::C_T>(crossing_count);
            
            Underlying_T<KnotSymbol_T::Coset_T> coset;
            
            for( Id_T i = 0; i < symbols.size(); ++i )
            {
                if( s.CurrentChar() == ' ' )
                {
                    s.SkipChar(' ');
                    s.Take(coset);
                    K.coset = KnotSymbol_T::Coset_T(coset);
                }
                else
                {
                    s.SkipChar('\n');
                    s.Take(K.id);
                    s.SkipChar(' ');
                    s.Take(K.altQ);
                    s.SkipChar(' ');
                    s.Take(coset);
                    K.coset = KnotSymbol_T::Coset_T(coset);
                }
                
                if( s.FailedQ() )
                {
                    Msgr::eprint("Subtable", "Reading symbol ", i, " from file \"", symbol_file, "\" failed. Current position = ", s.Position(), "; current character code = ", static_cast<int>(s.CurrentChar()), msg
                    );
                    failedQ = true;
                    return;
                }
                symbols[i] = K;
            }
            
            s.SkipChar('\n');
            
            if( s.FailedQ() || std::cmp_equal(symbols.size(), 0) )
            {
                Msgr::eprint("Read", "Could not load knot symbols", msg );
                Fail();
                return;
            }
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
        symbols = KnotSymbolList_T{};
        failedQ = true;
        loadedQ = false;
    }
    
public:
    
    Size_T CrossingCount() const
    {
        return crossing_count;
    }
    
    Size_T KeyCount() const
    {
        return ToSize_T(lut.KeyCount());
    }
    
    Size_T KnotTypeCount() const
    {
        return ToSize_T(symbols.size());
    }
    
    Size_T AllocatedByteCount() const
    {
        Size_T byte_count = 0;
        
        byte_count += lut.AllocatedByteCount();
//        byte_count += symbols.AllocatedByteCount();
        byte_count += symbols.size() * sizeof(KnotSymbol_T);
                
        return byte_count;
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
                   
    const KnotSymbolList_T & KnotSymbols() const
    {
        return symbols;
    }
    
    

private:
    
    KnotSymbol_T FindFromMaximalKey( cref<std::pair<Key_T,Chiral::Group>> p ) const
    {
        const auto [key,g] = p;
        
        const Lut_T::FindResult_T r = lut.Find(key);
        
        switch( r.err )
        {
            case Flag_T::Success      : return symbols[r.val] / g;
            case Flag_T::NotLoaded    : return KnotSymbol_T::Invalid();
            case Flag_T::Failed       : return KnotSymbol_T::Invalid();
            case Flag_T::NotFound     : return KnotSymbol_T::Unknown();
            case Flag_T::InvalidQuery : return KnotSymbol_T::Invalid();
            default                   : return KnotSymbol_T::Invalid();
        }
    }
    
public:
    
    /*!@brief Lookup from planar diagram.*/
    template<IntQ ExtInt>
    KnotSymbol_T Find( cref<PlanarDiagram<ExtInt>> pd ) const
    {
        return FindFromMaximalKey(ToMaximalKey(pd));
    }
    
    /*!@brief Lookup from MacLeod code.*/
    template<IntQ T>
    KnotSymbol_T Find( cptr<T> s_mac_leod ) const
    {
        return FindFromMaximalKey(ToMaximalKey(s_mac_leod,crossing_count));
    }
    
    /*!@brief Lookup from key.*/
    KnotSymbol_T Find( cref<Key_T> key ) const
    {
        return FindFromMaximalKey(ToMaximalKey(key));
    }
    
}; // class Subtable
