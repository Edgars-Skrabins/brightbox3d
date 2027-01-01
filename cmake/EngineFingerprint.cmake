cmake_minimum_required(VERSION 3.24)

function(bright_find_headers output)
    set(found "")
    foreach(group Engine Generated RapidJson)
        file(GLOB_RECURSE headers RELATIVE ${BRIGHT_HEADER_ROOT_${group}} ${BRIGHT_HEADER_ROOT_${group}}/*.h)
        list(TRANSFORM headers PREPEND ${group}/)
        list(APPEND found ${headers})
    endforeach()
    set(${output} ${found} PARENT_SCOPE)
endfunction()

function(bright_engine_fingerprint output headers)
    set(entries "BuildType:${BRIGHT_ENGINE_BUILD_TYPE}")
    foreach(header ${headers})
        string(REGEX MATCH "^([^/]+)/(.+)$" matched ${header})
        set(file ${BRIGHT_HEADER_ROOT_${CMAKE_MATCH_1}}/${CMAKE_MATCH_2})
        set(hash "missing")
        if(EXISTS ${file})
            file(SHA256 ${file} hash)
        endif()
        list(APPEND entries "${header}:${hash}")
    endforeach()
    foreach(script BrightGame.cmake BrightReflection.cmake)
        file(SHA256 ${BRIGHT_ENGINE_SOURCE_DIR}/cmake/${script} hash)
        list(APPEND entries "cmake/${script}:${hash}")
    endforeach()
    list(SORT entries)
    string(SHA256 fingerprint "${entries}")
    set(${output} ${fingerprint} PARENT_SCOPE)
endfunction()

include(${BRIGHT_SDK})
set(BRIGHT_HEADER_ROOT_Engine ${BRIGHT_ENGINE_SOURCE_DIR}/Engine/Source)
set(BRIGHT_HEADER_ROOT_Generated ${BRIGHT_ENGINE_GENERATED_INCLUDE})
set(BRIGHT_HEADER_ROOT_RapidJson ${BRIGHT_RAPIDJSON_INCLUDE})

if(DEFINED BRIGHT_ENGINE_HEADER_LIST)
    file(STRINGS ${BRIGHT_ENGINE_HEADER_LIST} headers)
else()
    bright_find_headers(headers)
endif()
bright_engine_fingerprint(fingerprint "${headers}")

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

namespace BrightBox3D::Core
{
    const char* EngineFingerprint()
    {
        return \"${fingerprint}\";
    }
}
")
