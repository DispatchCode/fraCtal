# Defines the header-only target "nuklear", with the options fraCtal needs.
# Looks in src/lib/nuklear, then in the system; otherwise downloads the headers.

set(BUNDLED_NUKLEAR ${CMAKE_CURRENT_SOURCE_DIR}/src/lib/nuklear)
find_path(NUKLEAR_INCLUDE_DIR nuklear.h
    HINTS ${BUNDLED_NUKLEAR}
    PATH_SUFFIXES nuklear)
find_path(NUKLEAR_SDL_RENDERER_INCLUDE_DIR nuklear_sdl_renderer.h
    HINTS ${BUNDLED_NUKLEAR} ${NUKLEAR_INCLUDE_DIR}
    PATH_SUFFIXES nuklear demo/sdl_renderer)

if(NUKLEAR_INCLUDE_DIR AND NUKLEAR_SDL_RENDERER_INCLUDE_DIR)
    set(NUKLEAR_INCLUDE_DIRS ${NUKLEAR_INCLUDE_DIR} ${NUKLEAR_SDL_RENDERER_INCLUDE_DIR})
    message(STATUS "Nuklear: ${NUKLEAR_INCLUDE_DIR}")
else()
    message(STATUS "Nuklear: not found, downloading it")
    include(FetchContent)
    FetchContent_Declare(nuklear_source
        GIT_REPOSITORY https://github.com/Immediate-Mode-UI/Nuklear.git
        GIT_TAG b61721ef8eb4ea3991100a4b48a5fc1399931eae)
    FetchContent_MakeAvailable(nuklear_source)
    set(NUKLEAR_INCLUDE_DIRS
        ${nuklear_source_SOURCE_DIR}
        ${nuklear_source_SOURCE_DIR}/demo/sdl_renderer)
endif()

add_library(nuklear INTERFACE)
target_include_directories(nuklear SYSTEM INTERFACE ${NUKLEAR_INCLUDE_DIRS})
target_compile_definitions(nuklear INTERFACE
    NK_INCLUDE_FIXED_TYPES
    NK_INCLUDE_STANDARD_BOOL
    NK_INCLUDE_STANDARD_IO
    NK_INCLUDE_STANDARD_VARARGS
    NK_INCLUDE_DEFAULT_ALLOCATOR
    NK_INCLUDE_VERTEX_BUFFER_OUTPUT
    NK_INCLUDE_FONT_BAKING
    NK_INCLUDE_DEFAULT_FONT)
