file(GLOB_RECURSE DEIMOS_TEST_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/*.cpp ${CMAKE_CURRENT_SOURCE_DIR}/*.h)

add_executable(DeimosTests ${DEIMOS_TEST_SOURCES})
deimos_use_utf8_code_page(DeimosTests)
target_link_libraries(DeimosTests PRIVATE DeimosForge DeimosEditorCore GTest::gtest_main DeimosStb)
target_compile_definitions(DeimosTests PRIVATE DEIMOS_UFBX_DATA_DIR="${ufbx_SOURCE_DIR}/data" DEIMOS_ENGINE_CONTENT_DIR="${CMAKE_SOURCE_DIR}/Engine/Content" DEIMOS_SAMPLES_DIR="${CMAKE_SOURCE_DIR}/Samples" DEIMOS_LUCIDE_INFO="${lucide_SOURCE_DIR}/font/info.json")
target_include_directories(DeimosTests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/Player/Source)
target_compile_definitions(DeimosTests PRIVATE DEIMOS_MODULE_NAME="DeimosTests")
target_compile_definitions(DeimosTests PRIVATE
    DEIMOS_CXX_COMPILER="${CMAKE_CXX_COMPILER}"
    DEIMOS_OSX_SYSROOT="${CMAKE_OSX_SYSROOT}"
    DEIMOS_ENGINE_SOURCE_DIR="${CMAKE_SOURCE_DIR}/Engine/Source"
    DEIMOS_ENGINE_GENERATED_DIR="${DEIMOS_GENERATED_DIR}/Engine"
    DEIMOS_COMPILE_ERROR_SNIPPETS="${CMAKE_CURRENT_SOURCE_DIR}/Reflection/CompileErrors"
    DEIMOS_CMAKE_COMMAND="${CMAKE_COMMAND}"
    DEIMOS_BUILD_DIR="${CMAKE_BINARY_DIR}"
    DEIMOS_BUILD_CONFIGURATION="$<CONFIG>"
    DEIMOS_REPOSITORY_DIR="${CMAKE_SOURCE_DIR}"
    DEIMOS_PACKAGE_COMPONENT="${DEIMOS_PACKAGE_COMPONENT}"
    DEIMOS_HEADER_TOOL="$<TARGET_FILE:DeimosHeaderTool>")
deimos_generate_reflection(DeimosTests ${CMAKE_CURRENT_SOURCE_DIR})

include(GoogleTest)
gtest_discover_tests(DeimosTests DISCOVERY_MODE PRE_TEST)
if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    target_compile_options(DeimosTests PRIVATE -Werror=reorder-init-list)
endif()
