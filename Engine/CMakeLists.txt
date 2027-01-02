file(GLOB_RECURSE DEIMOS_ENGINE_SOURCES CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/*.h)

file(GLOB_RECURSE DEIMOS_ENGINE_APPLE_SOURCES CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/*.mm)

if(APPLE)
    list(FILTER DEIMOS_ENGINE_SOURCES EXCLUDE REGEX ".*Windows\\.cpp$")
    list(FILTER DEIMOS_ENGINE_SOURCES EXCLUDE REGEX ".*/DX11/.*")
    list(APPEND DEIMOS_ENGINE_SOURCES ${DEIMOS_ENGINE_APPLE_SOURCES})
elseif(WIN32)
    list(FILTER DEIMOS_ENGINE_SOURCES EXCLUDE REGEX ".*Apple\\.cpp$")
    list(FILTER DEIMOS_ENGINE_SOURCES EXCLUDE REGEX ".*/Metal/.*")
endif()

include(${CMAKE_SOURCE_DIR}/cmake/ModuleDependencies.cmake)

set(DEIMOS_ENGINE_SOURCE_ROOT ${CMAKE_CURRENT_SOURCE_DIR}/Source)

set(DEIMOS_MODULE_LIBRARIES_Platform glfw)
set(DEIMOS_MODULE_LIBRARIES_Geometry DeimosUfbx)
set(DEIMOS_MODULE_LIBRARIES_Rendering DeimosStb DeimosSmaaTextures)
set(DEIMOS_MODULE_LIBRARIES_Physics Jolt)
set(DEIMOS_MODULE_LIBRARIES_UI DeimosPugiXml DeimosYoga DeimosMsdf)
if(APPLE)
    set(DEIMOS_MODULE_LIBRARIES_RHI glslang SPIRV glslang-default-resource-limits spirv-cross-msl spirv-cross-glsl spirv-cross-core)
endif()

add_custom_target(DeimosModuleCheck
    COMMAND ${CMAKE_COMMAND} -DDEIMOS_ENGINE_SOURCE=${DEIMOS_ENGINE_SOURCE_ROOT} -P ${CMAKE_SOURCE_DIR}/cmake/CheckModuleDependencies.cmake
    COMMENT "Checking engine module dependencies"
    VERBATIM)

add_library(DeimosForge SHARED)
add_dependencies(DeimosForge DeimosModuleCheck)
target_include_directories(DeimosForge PUBLIC ${DEIMOS_ENGINE_SOURCE_ROOT} ${CMAKE_CURRENT_SOURCE_DIR}/Content ${DEIMOS_GENERATED_DIR}/Engine)
target_link_libraries(DeimosForge PUBLIC DeimosRapidJson)
if(APPLE)
    target_link_libraries(DeimosForge PUBLIC "-framework Cocoa" "-framework CoreServices" "-framework IOKit" "-framework QuartzCore" "-framework Metal")
elseif(WIN32)
    target_link_libraries(DeimosForge PUBLIC d3d11 dxgi d3dcompiler dbghelp shell32)
    target_compile_definitions(DeimosForge PUBLIC NOMINMAX WIN32_LEAN_AND_MEAN)
endif()

file(GLOB_RECURSE DEIMOS_FINGERPRINT_HEADERS CONFIGURE_DEPENDS
    ${DEIMOS_ENGINE_SOURCE_ROOT}/*.h
    ${DEIMOS_GENERATED_DIR}/Engine/*.h
    ${rapidjson_SOURCE_DIR}/include/*.h)
get_filename_component(DEIMOS_FINGERPRINT_DIR ${DEIMOS_FINGERPRINT_FILE} DIRECTORY)
file(GENERATE OUTPUT ${DEIMOS_FINGERPRINT_DIR}/Headers.txt CONTENT "${DEIMOS_FINGERPRINT_HEADERS}")
add_custom_command(
    OUTPUT ${DEIMOS_FINGERPRINT_DIR}/EngineFingerprint.cpp ${DEIMOS_FINGERPRINT_FILE} ${DEIMOS_HEADER_LIST_FILE}
    COMMAND ${CMAKE_COMMAND} -DDEIMOS_SDK=${DEIMOS_BIN_DIR}/${DEIMOS_SDK_FILE_NAME} -DOUTPUT_SOURCE=${DEIMOS_FINGERPRINT_DIR}/EngineFingerprint.cpp -DOUTPUT_TEXT=${DEIMOS_FINGERPRINT_FILE} -DOUTPUT_HEADERS=${DEIMOS_HEADER_LIST_FILE} -P ${CMAKE_SOURCE_DIR}/cmake/EngineFingerprint.cmake
    DEPENDS
        ${DEIMOS_FINGERPRINT_HEADERS}
        ${DEIMOS_FINGERPRINT_DIR}/Headers.txt
        ${DEIMOS_BIN_DIR}/${DEIMOS_SDK_FILE_NAME}
        ${CMAKE_SOURCE_DIR}/cmake/DeimosGame.cmake
        ${CMAKE_SOURCE_DIR}/cmake/DeimosReflection.cmake
        ${CMAKE_SOURCE_DIR}/cmake/EngineFingerprint.cmake
    COMMENT "Computing the engine fingerprint"
    VERBATIM)
target_sources(DeimosForge PRIVATE ${DEIMOS_FINGERPRINT_DIR}/EngineFingerprint.cpp)
add_custom_command(TARGET DeimosForge POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${DEIMOS_FINGERPRINT_FILE} $<TARGET_FILE_DIR:DeimosForge>
    VERBATIM)

foreach(module ${DEIMOS_MODULES})
    set(module_sources "")
    foreach(source ${DEIMOS_ENGINE_SOURCES})
        if(source MATCHES "^${DEIMOS_ENGINE_SOURCE_ROOT}/${module}/")
            list(APPEND module_sources ${source})
        endif()
    endforeach()
    set(module_target DeimosModule${module})
    add_library(${module_target} OBJECT ${module_sources})
    target_include_directories(${module_target} PUBLIC ${DEIMOS_ENGINE_SOURCE_ROOT} ${CMAKE_CURRENT_SOURCE_DIR}/Content ${DEIMOS_GENERATED_DIR}/Engine)
    target_link_libraries(${module_target} PUBLIC DeimosRapidJson ${DEIMOS_MODULE_LIBRARIES_${module}})
    target_compile_definitions(${module_target} PRIVATE DEIMOS_MODULE_NAME="DeimosForge")
    if(APPLE)
        target_compile_definitions(${module_target} PRIVATE ENABLE_HLSL)
    elseif(WIN32)
        target_compile_definitions(${module_target} PUBLIC NOMINMAX WIN32_LEAN_AND_MEAN)
    endif()
    if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
        target_compile_options(${module_target} PRIVATE -Wall -Wextra -Wno-unused-parameter -Werror=reorder-init-list)
    elseif(MSVC)
        target_compile_options(${module_target} PRIVATE /W4 /wd4100 /utf-8)
    endif()
    add_dependencies(${module_target} DeimosModuleCheck)
    deimos_generate_reflection(${module_target} ${DEIMOS_ENGINE_SOURCE_ROOT}/${module} ${DEIMOS_ENGINE_SOURCE_ROOT})
    target_link_libraries(DeimosForge PRIVATE ${module_target})
endforeach()

target_compile_definitions(DeimosModuleRuntime PRIVATE DEIMOS_BUILD_TYPE="$<CONFIG>")

if(APPLE)
    set_source_files_properties(${DEIMOS_ENGINE_APPLE_SOURCES} PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
endif()

set_source_files_properties(${CMAKE_CURRENT_SOURCE_DIR}/Source/Rendering/StbImplementation.cpp PROPERTIES COMPILE_OPTIONS "-w")
