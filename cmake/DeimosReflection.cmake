function(deimos_generate_reflection target source_root)
    set(include_root ${source_root})
    if(ARGC GREATER 2)
        set(include_root ${ARGV2})
    endif()
    string(SHA1 folder "${source_root}")
    string(SUBSTRING ${folder} 0 8 folder)
    file(GLOB_RECURSE headers CONFIGURE_DEPENDS "${source_root}/*.h")
    set(generated_files "")
    foreach(header ${headers})
        file(RELATIVE_PATH relative ${include_root} ${header})
        string(REGEX REPLACE "\\.h$" ".gen.cpp" generated_relative ${relative})
        set(generated ${CMAKE_CURRENT_BINARY_DIR}/Generated/${folder}/${generated_relative})
        add_custom_command(
            OUTPUT ${generated}
            COMMAND $<TARGET_FILE:DeimosHeaderTool> --header ${header} --include ${relative} --output ${generated}
            DEPENDS ${header} DeimosHeaderTool
            COMMENT "DeimosHeaderTool ${relative}"
            VERBATIM)
        list(APPEND generated_files ${generated})
    endforeach()
    target_sources(${target} PRIVATE ${generated_files})
endfunction()
