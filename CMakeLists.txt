cmake_minimum_required(VERSION 3.12)
project(fraCtal C)

# Without a build type CMake compiles with no optimizations at all.
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

find_package(PkgConfig REQUIRED)
pkg_check_modules(SDL2 REQUIRED IMPORTED_TARGET sdl2)
find_package(Threads REQUIRED)
find_package(OpenCL QUIET)

find_path(NUKLEAR_INCLUDE_DIR nuklear.h PATH_SUFFIXES nuklear)
find_path(NUKLEAR_SDL_RENDERER_INCLUDE_DIR nuklear_sdl_renderer.h
    HINTS ${NUKLEAR_INCLUDE_DIR}
    PATH_SUFFIXES nuklear demo/sdl_renderer)
if(NOT NUKLEAR_INCLUDE_DIR OR NOT NUKLEAR_SDL_RENDERER_INCLUDE_DIR)
    message(FATAL_ERROR
        "Nuklear headers not found. Install nuklear.h and nuklear_sdl_renderer.h, "
        "or set NUKLEAR_INCLUDE_DIR and NUKLEAR_SDL_RENDERER_INCLUDE_DIR.")
endif()

add_executable(fraCtal
    src/main.c
    src/gui.c
    src/gui_backend.c
    src/gui_panel.c
    src/gui_preview.c
    src/gui_widgets.c
    src/render_task.c
    src/mandelbrot.c
    src/cpu_renderer.c
    src/escape_time.c
    src/opencl_renderer.c
    src/lib/lodepng/lodepng.c)

target_include_directories(fraCtal PRIVATE
    src
    ${NUKLEAR_INCLUDE_DIR}
    ${NUKLEAR_SDL_RENDERER_INCLUDE_DIR})
target_compile_definitions(fraCtal PRIVATE
    NK_INCLUDE_FIXED_TYPES
    NK_INCLUDE_STANDARD_BOOL
    NK_INCLUDE_STANDARD_IO
    NK_INCLUDE_STANDARD_VARARGS
    NK_INCLUDE_DEFAULT_ALLOCATOR
    NK_INCLUDE_VERTEX_BUFFER_OUTPUT
    NK_INCLUDE_FONT_BAKING
    NK_INCLUDE_DEFAULT_FONT)
target_link_libraries(fraCtal PRIVATE PkgConfig::SDL2 Threads::Threads m)
if(OpenCL_FOUND)
    set(KERNEL_SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/src/render_fractal.cl)
    set(KERNEL_HEADER ${CMAKE_CURRENT_BINARY_DIR}/generated/render_fractal_cl.h)
    set(EMBED_SCRIPT ${CMAKE_CURRENT_SOURCE_DIR}/cmake/EmbedText.cmake)
    add_custom_command(
        OUTPUT ${KERNEL_HEADER}
        COMMAND ${CMAKE_COMMAND} -DINPUT=${KERNEL_SOURCE} -DOUTPUT=${KERNEL_HEADER}
                -DSYMBOL=render_fractal_cl -P ${EMBED_SCRIPT}
        DEPENDS ${KERNEL_SOURCE} ${EMBED_SCRIPT}
        VERBATIM)
    target_sources(fraCtal PRIVATE ${KERNEL_HEADER})
    target_include_directories(fraCtal PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/generated)
    target_compile_definitions(fraCtal PRIVATE FRACTAL_HAVE_OPENCL)
    target_link_libraries(fraCtal PRIVATE OpenCL::OpenCL)
    message(STATUS "OpenCL support enabled (runtime GPU detection is performed at launch)")
else()
    message(STATUS "OpenCL development files not found; CPU rendering remains available")
endif()
target_compile_options(fraCtal PRIVATE -Wall -Wextra -Wpedantic)

# Let every SIMD variant of the CPU renderer produce the same image.
set_source_files_properties(src/escape_time.c PROPERTIES COMPILE_OPTIONS -ffp-contract=off)
include(CheckCSourceCompiles)
check_c_source_compiles("
    __attribute__((target_clones(\"avx512f\", \"avx2\", \"default\")))
    int twice(int x) { return 2 * x; }
    int main(void) { return twice(0); }" FRACTAL_HAVE_TARGET_CLONES)
if(FRACTAL_HAVE_TARGET_CLONES)
    target_compile_definitions(fraCtal PRIVATE FRACTAL_HAVE_TARGET_CLONES)
endif()
