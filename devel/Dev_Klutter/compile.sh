 clang++                                                                            \
    -Wall                                                                           \
    -Wextra                                                                         \
    -std=c++20                                                                      \
    -O3                                                                             \
    -march=native                                                                   \
    -mtune=native                                                                   \
    -fenable-matrix                                                                 \
    -flto                                                                           \
    -pthread                                                                        \
    -I./../../submodules/Min-Cost-Flow-Class/OPTUtils                               \
    -I./../../submodules/Min-Cost-Flow-Class/MCFClass                               \
    -I./../../submodules/Min-Cost-Flow-Class/MCFSimplex                             \
    -I./../../submodules/Min-Cost-Flow-Class/RelaxIV                                \
    -I/opt/homebrew/include                                                         \
    -I/opt/homebrew/include/suitesparse                                             \
    -L/opt/homebrew/lib                                                             \
    -framework Accelerate                                                           \
    -lamd -lumfpack                                                                 \
    -o Klutter                                                                      \
    main.cpp                                                                        \
#    -lboost_program_options                                                         \
#    -Wshadow                                            \
#    -fsanitize=address                                  \
#    -fsanitize-address-use-after-scope                  \
#    -fverbose-asm                               \
 
#objdump --reloc --line-numbers --demangle --non-verbose --syms PolyFold > PolyFold.asm
    

    
#
#                                                \
#    -Weverything                                \
#    -Wno-c++98-compat                           \
#    -Wno-c++98-compat-local-type-template-args  \
#    -Wno-c++98-compat-pedantic                  \
#    -Wno-covered-switch-default                 \
#    -Wno-global-constructors                    \
#    -Wno-exit-time-destructors                  \
#    -Wno-padded                                 \
#                                                \
#    -Wno-suggest-override                       \
#    -Wno-zero-as-null-pointer-constant          \
#                                                \
