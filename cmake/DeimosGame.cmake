set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

if(NOT DEIMOS_SDK)
    message(FATAL_ERROR "DEIMOS_SDK must point to DeimosForgeSDK.cmake")
endif()
include(${DEIMOS_SDK})
include(${DEIMOS_ENGINE_SOURCE_DIR}/cmake/DeimosReflection.cmake)

if(NOT TARGET DeimosForge)
    add_library(DeimosForge SHARED IMPORTED)
    set_target_properties(DeimosForge PROPERTIES
        IMPORTED_LOCATION "${DEIMOS_ENGINE_LIBRARY}"
        IMPORTED_IMPLIB "${DEIMOS_ENGINE_LINKER_FILE}"
        INTERFACE_INCLUDE_DIRECTORIES "${DEIMOS_ENGINE_SOURCE_DIR}/Engine/Source;${DEIMOS_ENGINE_GENERATED_INCLUDE};${DEIMOS_RAPIDJSON_INCLUDE}"
        INTERFACE_COMPILE_DEFINITIONS "RAPIDJSON_HAS_STDSTRING=1;RAPIDJSON_NOMEMBERITERATORCLASS")
    if(WIN32)
        set_property(TARGET DeimosForge APPEND PROPERTY INTERFACE_COMPILE_DEFINITIONS "NOMINMAX;WIN32_LEAN_AND_MEAN")
    endif()
endif()

foreach(package ${DEIMOS_ENGINE_PACKAGES})
    if(NOT TARGET Deimos${package})
        add_library(Deimos${package} SHARED IMPORTED)
        set_target_properties(Deimos${package} PROPERTIES
            IMPORTED_LOCATION "${DEIMOS_ENGINE_LIBRARY_${package}}"
            IMPORTED_IMPLIB "${DEIMOS_ENGINE_LINKER_FILE_${package}}"
            INTERFACE_INCLUDE_DIRECTORIES "${DEIMOS_ENGINE_INCLUDE_${package}}")
    endif()
endforeach()

if(NOT TARGET DeimosHeaderTool)
    add_executable(DeimosHeaderTool IMPORTED)
    set_target_properties(DeimosHeaderTool PROPERTIES IMPORTED_LOCATION "${DEIMOS_HEADER_TOOL}")
endif()

function(deimos_add_game_module name output_dir)
    cmake_parse_arguments(GAME "" "" "PACKAGES;SOURCES" ${ARGN})
    add_library(${name} SHARED)
    target_link_libraries(${name} PRIVATE DeimosForge ${GAME_PACKAGES})
    target_include_directories(${name} PRIVATE ${GAME_SOURCES})
    target_compile_definitions(${name} PRIVATE DEIMOS_MODULE_NAME="${name}")
    foreach(source_dir ${GAME_SOURCES})
        file(GLOB_RECURSE sources CONFIGURE_DEPENDS "${source_dir}/*.cpp" "${source_dir}/*.h")
        target_sources(${name} PRIVATE ${sources})
        deimos_generate_reflection(${name} "${source_dir}")
    endforeach()
    set_target_properties(${name} PROPERTIES
        LIBRARY_OUTPUT_DIRECTORY ${output_dir}
        RUNTIME_OUTPUT_DIRECTORY ${output_dir}
        BUILD_RPATH "${DEIMOS_ENGINE_BINARY_DIR}")
    foreach(config DEBUG RELEASE RELWITHDEBINFO MINSIZEREL)
        set_target_properties(${name} PROPERTIES LIBRARY_OUTPUT_DIRECTORY_${config} ${output_dir} RUNTIME_OUTPUT_DIRECTORY_${config} ${output_dir})
    endforeach()
    if(MSVC AND DEIMOS_ENGINE_BUILD_TYPE STREQUAL "Debug")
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
