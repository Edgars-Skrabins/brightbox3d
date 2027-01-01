cmake_minimum_required(VERSION 3.24)

function(bright_hash_headers output prefix root)
    set(hashes "")
    file(GLOB_RECURSE headers RELATIVE ${root} ${root}/*.h)
    foreach(header ${headers})
        file(SHA256 ${root}/${header} hash)
        list(APPEND hashes "${prefix}/${header}:${hash}")
    endforeach()
    set(${output} ${hashes} PARENT_SCOPE)
endfunction()

function(bright_engine_fingerprint output)
    set(entries "BuildType:${BRIGHT_ENGINE_BUILD_TYPE}")
    bright_hash_headers(engine Engine ${BRIGHT_ENGINE_SOURCE_DIR}/Engine/Source)
    bright_hash_headers(generated Generated ${BRIGHT_ENGINE_GENERATED_INCLUDE})
    bright_hash_headers(rapidjson RapidJson ${BRIGHT_RAPIDJSON_INCLUDE})
    list(APPEND entries ${engine} ${generated} ${rapidjson})
    foreach(script BrightGame.cmake BrightReflection.cmake)
        file(SHA256 ${BRIGHT_ENGINE_SOURCE_DIR}/cmake/${script} hash)
        list(APPEND entries "cmake/${script}:${hash}")
    endforeach()
    list(SORT entries)
    string(SHA256 fingerprint "${entries}")
    set(${output} ${fingerprint} PARENT_SCOPE)
endfunction()

include(${BRIGHT_SDK})
bright_engine_fingerprint(fingerprint)

if(DEFINED EXPECTED)
    if(NOT fingerprint STREQUAL EXPECTED)
        message(NOTICE "${MISMATCH_MARKER}")
        message(FATAL_ERROR "The engine headers do not match the running engine")
    endif()
    return()
endif()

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
