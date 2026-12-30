cmake_minimum_required(VERSION 3.14)

# Keep generated files out of the source tree.
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_BINARY_DIR)
    message(FATAL_ERROR
        "Do not build in the source directory. Clean it and use the build folder:\n"
        "  rm -rf CMakeCache.txt CMakeFiles\n"
        "  cmake --workflow --preset default")
endif()

project(fraCtal C)

# Without a build type CMake compiles with no optimizations at all.
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

# ---- Dependencies ----

find_package(PkgConfig REQUIRED)
pkg_check_modules(SDL2 REQUIRED IMPORTED_TARGET sdl2)
find_package(Threads REQUIRED)
find_package(OpenCL QUIET)
include(cmake/Nuklear.cmake)

# ---- Executable ----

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
target_include_directories(fraCtal PRIVATE src)
target_compile_options(fraCtal PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(fraCtal PRIVATE nuklear PkgConfig::SDL2 Threads::Threads m)

# ---- CPU renderer ----

# Compile the hot loop for several instruction sets, if the compiler can.
include(CheckCSourceCompiles)
check_c_source_compiles("
    __attribute__((target_clones(\"avx512f\", \"avx2\", \"default\")))
    int twice(int x) { return 2 * x; }
    int main(void) { return twice(0); }" FRACTAL_HAVE_TARGET_CLONES)
if(FRACTAL_HAVE_TARGET_CLONES)
    target_compile_definitions(fraCtal PRIVATE FRACTAL_HAVE_TARGET_CLONES)
endif()

# Every variant must produce the same image.
set_source_files_properties(src/escape_time.c PROPERTIES COMPILE_OPTIONS -ffp-contract=off)

# ---- GPU renderer (optional) ----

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
    message(STATUS "GPU rendering: enabled")
else()
    message(STATUS "GPU rendering: disabled (OpenCL development files not found)")
endif()
