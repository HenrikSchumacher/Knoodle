// TODO: Implement this.

//        template<IntQ ExtInt>
//        void WriteCodes( mptr<ExtInt> output ) const
//        {
//            Size_T i = 0;
//
//            for( const auto & x : lut )
//            {
//                KeyToMacLeodCode( x.first, &output[crossing_count * i] );
//                ++i;
//            }
//        }

// TODO: Implement this.

//        template<typename ExtInt = Int>
//        Tensor2<ExtInt,Size_T> Codes() const
//        {
//            TOOLS_PTIMER(timer,MethodName("Codes"));
//
//            Tensor2<ExtInt,Size_T> output ( KeyCount(), CodeSize() );
//
//            WriteCodes(output.data());
//
//            return output;
//        }

// TODO: Implement this.

//        template<IntQ ExtInt>
//        void WriteIds( mptr<ExtInt> output ) const
//        {
//            Size_T i = 0;
//
//            for( const auto & x : lut )
//            {
//                output[i] = x.second;
//                ++i;
//            }
//        }

// TODO: Implement this.

//        template<typename ExtInt = Id_T>
//        Tensor1<ExtInt,Size_T> Ids() const
//        {
//            TOOLS_PTIMER(timer,MethodName("Ids"));
//
//            Tensor1<ExtInt,Size_T> output ( KeyCount() );
//
//            WriteIds(output.data());
//
//            return output;
//        }

// TODO: Implement this.

//        template<IntQ ExtInt>
//        void WriteIdentifiedCodes( mptr<ExtInt> output ) const
//        {
//            Size_T i = 0;
//
//            Size_T code_size = CodeSize();
//
//            for( Id_T id = 0; id < KnotTypeCount(); ++id )
//            {
//                for( const Key_T & key : buckets[id] )
//                {
//                    KeyToMacLeodCode( key, &output[code_size * i] );
//                    ++i;
//                }
//            }
//        }

// TODO: Implement this.

//        template<typename ExtInt = Int>
//        Tensor2<ExtInt,Size_T> IdentifiedCodes() const
//        {
//            TOOLS_PTIMER(timer,MethodName("IdentifiedCodes"));
//
//            Tensor2<ExtInt,Size_T> output ( IdentifiedKeyCount(), CodeSize() );
//
//            WriteIdentifiedCodes(output.data());
//
//            return output;
//        }



// TODO: Implement this.

//        template<IntQ ExtInt>
//        void WriteUnidentifiedCodes( mptr<ExtInt> output ) const
//        {
//            Size_T i = 0;
//
//            Size_T code_size = CodeSize();
//
//            for( Id_T id = KnotTypeCount(); id < buckets.size(); ++id )
//            {
//                for( const Key_T & key : buckets[id] )
//                {
//                    KeyToMacLeodCode( key, &output[code_size * i] );
//                    ++i;
//                }
//            }
//        }

// TODO: Implement this.

//        template<typename ExtInt = Int>
//        Tensor2<ExtInt,Size_T> UnidentifiedCodes() const
//        {
//            TOOLS_PTIMER(timer,MethodName("UnidentifiedCodes"));
//
//            Tensor2<ExtInt,Size_T> output ( UnidentifiedKeyCount(), CodeSize() );
//
//            WriteUnidentifiedCodes(output.data());
//
//            return output;
//        }
