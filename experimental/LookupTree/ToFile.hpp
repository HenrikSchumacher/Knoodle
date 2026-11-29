public:

bool WriteToFile( cref<std::filesystem::path> file ) const
{
    std::ofstream stream;

    stream.open(file, std::ofstream::out );

    if( !stream )
    {
        
        Msgr::eprint("WriteToFile", "Could not open file ", file, ". Aborting.");
        return false;
    }

    OutString s;
    WriteToOutString(s);
    stream << s;
    
    if( !stream )
    {
        Msgr::eprint("WriteToFile", "Failed to write to file. Aborting.");
        return false;
    }
    
    return true;
}


bool WriteToOutString( mref<OutString> s ) const
{
    s << ClassName() << "\n";
    s << "key_count " << key_count << "\n";
//    s << "key_size " << key_size << "\n";

    s << "block_count " << block_count << "\n";
    s << "block_size " << block_size << "\n";
    
    s << "first_key " << first_key << "\n";
    s << "last_key " << last_key << "\n";
    s << "node_keys " << node_keys << "\n";
    s << "values " << values << "\n";
    
    s << "block_ptr " << block_ptr << "\n";
    
    s << "buffer_size " << buffer.Size() << "\n";
    s << "buffer ";
    s.PutChars(reinterpret_cast<const char *>(buffer.data()), buffer.Size());
    s << "\n";
    
    return true;
}
