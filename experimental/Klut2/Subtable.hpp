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
            
            if( s.FailedQ() )
            {
                Msgr::eprint("Subtable", "Could not read the first header line of symbol file \"", symbol_file,"\"", msg);
                failedQ = true;
                return;
            }
        
            if( cc_count != crossing_count )
            {
                Msgr::eprint("Subtable", "Crossing count in symbol file \"", symbol_file, "\" is ", cc_count, " but it should be ", crossing_count, msg);
                failedQ = true;
                return;
            }
            
             
            s.SkipChars("knot_count ");
            s.Take(knot_count);
//            s.SkipChar('\n');
            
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
            
            for( Id_T i = 0; i < symbols.Size(); ++i )
            {
//                s.Take(K);
                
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
            
            if( s.FailedQ() || std::cmp_equal(symbols.Size(), 0) )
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
        return ToSize_T(symbols.Size());
    }
    
    Size_T AllocatedByteCount() const
    {
        Size_T byte_count = 0;
        
        byte_count += lut.AllocatedByteCount();
        byte_count += symbols.AllocatedByteCount();
                
        return byte_count;
    }
    
    Lut_T::FindResult_T FindId( cref<Key_T> key ) const
    {
        return lut.Find(key);
    }
    
    KnotSymbol_T Symbol( Id_T id ) const
    {
        // TODO: Bound checks.
        return symbols[id];
    }
    
    /*!@brief Lookup the `key_count` keys in `keys` and write the resulting knot classes to `knot_symbols`.*/
    void Find( cptr<Key_T> keys, mptr<KnotSymbol_T> knot_symbols, Size_T key_count )
    {
        PD_T pd (crossing_count);
        pd.Unlock();
        
        // Create a lambda that allows us to reuse pd.
        auto find = [&pd,this]( cref<Key_T> key ) -> KnotSymbol_T
        {
            Lut_T::FindResult_T r = lut.Find(key);
            
            // TODO: Compressed storage.
            
            switch( r.err )
            {
                case Flag_T::Success      : return symbols[r.val];
                case Flag_T::NotLoaded    : return KnotSymbol_T::Invalid();
                case Flag_T::Failed       : return KnotSymbol_T::Invalid();
                case Flag_T::NotFound     : break;
                case Flag_T::InvalidQuery : return KnotSymbol_T::Invalid();
                default                   : return KnotSymbol_T::Invalid();
            }
            
            ReadKey(pd,key);
            
            // g == Chiral::Group::m;
            pd.ChiralityTransform(1,0);
            
            r = lut.Find(ToKey(pd));
            
            switch( r.err )
            {
                case Flag_T::Success      : return symbols[r.val] * Chiral::Group::m;
                case Flag_T::NotFound     : break;
                default                   : return KnotSymbol_T::Invalid();
            }
            
            // g == Chiral::Group::mr;
            pd.ChiralityTransform(0,1);
            
            r = lut.Find(ToKey(pd));
            
            switch( r.err )
            {
                case Flag_T::Success      : return symbols[r.val] * Chiral::Group::mr;
                case Flag_T::NotFound     : break;
                default                   : return KnotSymbol_T::Invalid();
            }
            
            // g == Chiral::Group::r;
            pd.ChiralityTransform(1,0);
            
            r = lut.Find(ToKey(pd));
            
            switch( r.err )
            {
                case Flag_T::Success      : return symbols[r.val] * Chiral::Group::r;
                case Flag_T::NotFound     : break;
                default                   : return KnotSymbol_T::Invalid();
            }
            
            return KnotSymbol_T::Unknown();
        };
        
        for( Size_T k = 0; k < key_count; ++k )
        {
            knot_symbols[k] = find(keys[k]);
        }
    }
    
    KnotSymbol_T Find( cref<Key_T> key )
    {
        KnotSymbol_T r;
        
        Find( &key, &r, Size_T{1} );
        
        return r;
//
//        Lut_T::FindResult_T r = lut.Find(key);
//                
//        // TODO: Compressed storage.
//        
//        switch( r.err )
//        {
//            case Flag_T::Success      : return symbols[r.val];
//            case Flag_T::NotLoaded    : return KnotSymbol_T::Invalid();
//            case Flag_T::Failed       : return KnotSymbol_T::Invalid();
//            case Flag_T::NotFound     : break;
//            case Flag_T::InvalidQuery : return KnotSymbol_T::Invalid();
//            default                   : return KnotSymbol_T::Invalid();
//        }
//        
//        // TODO: This allocation is a bit nasty when we want to look up many keys at once.
//        PD_T pd = FromKey(key);
//        pd.Unlock();
//        
//        // g == Chiral::Group::m;
//        pd.ChiralityTransform(1,0);
//        
//        r = lut.Find(ToKey(pd));
//        
//        switch( r.err )
//        {
//            case Flag_T::Success      : return symbols[r.val] * Chiral::Group::m;
//            case Flag_T::NotFound     : break;
//            default                   : return KnotSymbol_T::Invalid();
//        }
//        
//        // g == Chiral::Group::mr;
//        pd.ChiralityTransform(0,1);
//        
//        r = lut.Find(ToKey(pd));
//        
//        switch( r.err )
//        {
//            case Flag_T::Success      : return symbols[r.val] * Chiral::Group::mr;
//            case Flag_T::NotFound     : break;
//            default                   : return KnotSymbol_T::Invalid();
//        }
//        
//        // g == Chiral::Group::r;
//        pd.ChiralityTransform(1,0);
//        
//        r = lut.Find(ToKey(pd));
//        
//        switch( r.err )
//        {
//            case Flag_T::Success      : return symbols[r.val] * Chiral::Group::r;
//            case Flag_T::NotFound     : break;
//            default                   : return KnotSymbol_T::Invalid();
//        }
//        
//        return KnotSymbol_T::Unknown();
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
                   
//    const StringList<NameList_T::Int> & KnotNames() const
//    {
//        return knot_names;
//    }
    
    const KnotSymbolList_T & KnotSymbols() const
    {
        return symbols;
    }
    
}; // class Subtable
