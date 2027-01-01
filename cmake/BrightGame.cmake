set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

if(NOT BRIGHT_SDK)
    message(FATAL_ERROR "BRIGHT_SDK must point to DeimosForgeSDK.cmake")
endif()
include(${BRIGHT_SDK})
include(${BRIGHT_ENGINE_SOURCE_DIR}/cmake/BrightReflection.cmake)

if(NOT TARGET DeimosForge)
    add_library(DeimosForge SHARED IMPORTED)
    set_target_properties(DeimosForge PROPERTIES
        IMPORTED_LOCATION "${BRIGHT_ENGINE_LIBRARY}"
        IMPORTED_IMPLIB "${BRIGHT_ENGINE_LINKER_FILE}"
        INTERFACE_INCLUDE_DIRECTORIES "${BRIGHT_ENGINE_SOURCE_DIR}/Engine/Source;${BRIGHT_ENGINE_GENERATED_INCLUDE};${BRIGHT_RAPIDJSON_INCLUDE}"
        INTERFACE_COMPILE_DEFINITIONS "RAPIDJSON_HAS_STDSTRING=1;RAPIDJSON_NOMEMBERITERATORCLASS")
    if(WIN32)
        set_property(TARGET DeimosForge APPEND PROPERTY INTERFACE_COMPILE_DEFINITIONS "NOMINMAX;WIN32_LEAN_AND_MEAN")
    endif()
endif()

if(NOT TARGET BrightHeaderTool)
    add_executable(BrightHeaderTool IMPORTED)
    set_target_properties(BrightHeaderTool PROPERTIES IMPORTED_LOCATION "${BRIGHT_HEADER_TOOL}")
endif()

function(bright_add_game_module name source_dir output_dir)
    file(GLOB_RECURSE sources CONFIGURE_DEPENDS ${source_dir}/*.cpp ${source_dir}/*.h)
    add_library(${name} SHARED ${sources})
    target_link_libraries(${name} PRIVATE DeimosForge)
    target_include_directories(${name} PRIVATE ${source_dir})
    target_compile_definitions(${name} PRIVATE BRIGHT_MODULE_NAME="${name}")
    bright_generate_reflection(${name} ${source_dir})
    set_target_properties(${name} PROPERTIES
        LIBRARY_OUTPUT_DIRECTORY ${output_dir}
        RUNTIME_OUTPUT_DIRECTORY ${output_dir}
        BUILD_RPATH "${BRIGHT_ENGINE_BINARY_DIR}")
    foreach(config DEBUG RELEASE RELWITHDEBINFO MINSIZEREL)
        set_target_properties(${name} PROPERTIES LIBRARY_OUTPUT_DIRECTORY_${config} ${output_dir} RUNTIME_OUTPUT_DIRECTORY_${config} ${output_dir})
    endforeach()
    if(MSVC AND BRIGHT_ENGINE_BUILD_TYPE STREQUAL "Debug")
        set_target_properties(${name} PROPERTIES MSVC_RUNTIME_LIBRARY MultiThreadedDebugDLL)
    elseif(MSVC)
        set_target_properties(${name} PROPERTIES MSVC_RUNTIME_LIBRARY MultiThreadedDLL)
    endif()
    if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
        target_compile_options(${name} PRIVATE -Wall -Wextra -Wno-unused-parameter -Werror=reorder-init-list)
    elseif(MSVC)
        target_compile_options(${name} PRIVATE /W4 /wd4100 /utf-8)
    endif()
endfunction()
