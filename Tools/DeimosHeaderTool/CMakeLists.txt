add_executable(DeimosHeaderTool Main.cpp Tokenizer.cpp Tokenizer.h Parser.cpp Parser.h Generator.cpp Generator.h MacroNames.h)
deimos_use_utf8_code_page(DeimosHeaderTool)

if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
    target_compile_options(DeimosHeaderTool PRIVATE -Wall -Wextra)
endif()
