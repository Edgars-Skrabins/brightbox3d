set(BRIGHT_UTF8_MANIFEST ${CMAKE_CURRENT_LIST_DIR}/Utf8CodePage.manifest)

function(bright_use_utf8_code_page target)
    if(MSVC)
        target_sources(${target} PRIVATE ${BRIGHT_UTF8_MANIFEST})
    endif()
endfunction()
