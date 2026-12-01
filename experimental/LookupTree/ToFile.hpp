public:

/*!@brief Export to file.*/
bool WriteToFile( cref<std::filesystem::path> file ) const
{
    constexpr auto msg = ct_string(" Aborting.");
    
    std::ofstream stream;

    stream.open(file, std::ofstream::out );

    if( !stream )
    {
        Msgr::eprint("WriteToFile", "Could not open file ", file, ".", msg);
        return false;
    }

    OutString s;
    WriteToOutString(s);
    stream << s;
    
    if( !stream )
    {
        Msgr::eprint("WriteToFile", "Failed to write to file ", file, ".", msg);
        return false;
    }
    
    return true;
}

/*!@brief Export to `OutString`.*/
friend OutString & operator<<( OutString & s, const Class_T & c )
{
    (void)c.WriteToOutString(s);
    return s;
}

/*!@brief Export to `std::basic_ostream`.*/
template<typename C, typename T>
friend std::basic_ostream<C,T> & operator<<(
    std::basic_ostream<C,T> & stream, const Class_T & c
)
{
    OutString s;
    s << c;
    return stream << s;
}

/*!@brief Export to `OutString`.*/
bool WriteToOutString( mref<OutString> s ) const
{
    s << ClassName();
    s.PutChars("\nbegin");
    s.PutChars("\nkey_count ").Put(key_count);
    s.PutChars("\nblock_count ").Put(block_count);
    s.PutChars("\nblock_size ").Put(block_size);
    s.PutChars("\nbuffer_size ").Put(buffer.Size());
    s.PutChars("\nfirst_key ").Put(first_key);
    s.PutChars("\nlast_key ").Put(last_key);
    
    s.PutChars("\nnode_keys\n");
    s.PutArray(node_keys.ReadAccess(), true, node_keys.Dim(0), "", " ", "");
    
    s.PutChars("\nvalues\n");
    s.PutArray(values.ReadAccess(), true, values.Dim(0), "", " ", "");
    
    s.PutChars("\nblock_ptr\n");
    s.PutArray(block_ptr.ReadAccess(), true, block_ptr.Dim(0), "", " ", "");
    
    s.PutChars("\nbuffer\n");
    s.PutChars(reinterpret_cast<const char *>(buffer.data()), buffer.Size());
    
    s.PutChars("\nend\n");
    
    return true;
}
