cmake_minimum_required(VERSION 3.24)

function(deimos_find_headers output)
    set(found "")
    foreach(group Engine Packages Generated RapidJson)
        file(GLOB_RECURSE headers RELATIVE ${DEIMOS_HEADER_ROOT_${group}} ${DEIMOS_HEADER_ROOT_${group}}/*.h)
        list(TRANSFORM headers PREPEND ${group}/)
        list(APPEND found ${headers})
    endforeach()
    set(${output} ${found} PARENT_SCOPE)
endfunction()

function(deimos_engine_fingerprint output headers)
    set(entries "BuildType:${DEIMOS_ENGINE_BUILD_TYPE}")
    foreach(header ${headers})
        string(REGEX MATCH "^([^/]+)/(.+)$" matched ${header})
        set(file ${DEIMOS_HEADER_ROOT_${CMAKE_MATCH_1}}/${CMAKE_MATCH_2})
        set(hash "missing")
        if(EXISTS ${file})
            file(SHA256 ${file} hash)
        endif()
        list(APPEND entries "${header}:${hash}")
    endforeach()
    foreach(script DeimosGame.cmake DeimosReflection.cmake)
        file(SHA256 ${DEIMOS_ENGINE_SOURCE_DIR}/cmake/${script} hash)
        list(APPEND entries "cmake/${script}:${hash}")
    endforeach()
    list(SORT entries)
    string(SHA256 fingerprint "${entries}")
    set(${output} ${fingerprint} PARENT_SCOPE)
endfunction()

include(${DEIMOS_SDK})
set(DEIMOS_HEADER_ROOT_Engine ${DEIMOS_ENGINE_SOURCE_DIR}/Engine/Source)
set(DEIMOS_HEADER_ROOT_Packages ${DEIMOS_ENGINE_SOURCE_DIR}/Packages)
set(DEIMOS_HEADER_ROOT_Generated ${DEIMOS_ENGINE_GENERATED_INCLUDE})
set(DEIMOS_HEADER_ROOT_RapidJson ${DEIMOS_RAPIDJSON_INCLUDE})

if(DEFINED DEIMOS_ENGINE_HEADER_LIST)
    file(STRINGS ${DEIMOS_ENGINE_HEADER_LIST} headers)
else()
    deimos_find_headers(headers)
endif()
deimos_engine_fingerprint(fingerprint "${headers}")

if(DEFINED EXPECTED)
    if(NOT fingerprint STREQUAL EXPECTED)
        message(NOTICE "${MISMATCH_MARKER}")
        message(FATAL_ERROR "The engine headers do not match the running engine")
    endif()
    return()
endif()

list(JOIN headers "\n" header_lines)
file(WRITE ${OUTPUT_HEADERS} "${header_lines}\n")
file(WRITE ${OUTPUT_TEXT} "${fingerprint}")
file(WRITE ${OUTPUT_SOURCE} "#include \"Core/EngineFingerprint.h\"

namespace DeimosForge::Core
{
    const char* EngineFingerprint()
    {
        return \"${fingerprint}\";
    }
}
")
