# Turns a text file of the project into a C header, in the build folder, with a
# NUL-terminated char array called symbol.
#
# It compares the contents and not the dates: files extracted from an archive
# can be older than the previous build.
function(embed_text input output symbol)
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${input})
    file(READ ${input} bytes HEX)
    string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," bytes "${bytes}")
    set(header "static const char ${symbol}[] = {${bytes}0};\n")

    set(output ${CMAKE_CURRENT_BINARY_DIR}/${output})
    if(EXISTS ${output})
        file(READ ${output} previous)
    endif()
    if(NOT header STREQUAL "${previous}")
        file(WRITE ${output} "${header}")
    endif()
endfunction()
