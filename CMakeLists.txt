cmake_minimum_required(VERSION 3.20)
project(stylize C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
# plain ISO C11 (-std=c11), no GNU extensions; POSIX functions are requested per file with _POSIX_C_SOURCE
set(CMAKE_C_EXTENSIONS OFF)
if (NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif ()

# Homebrew keeps jpeg-turbo and libpng outside the default pkg-config path
if (APPLE)
    foreach (prefix /opt/homebrew /usr/local)
        foreach (pkg jpeg-turbo libpng cairo tcl-tk@8)
            if (EXISTS ${prefix}/opt/${pkg}/lib/pkgconfig)
                list(APPEND CMAKE_PREFIX_PATH ${prefix}/opt/${pkg})
            endif ()
        endforeach ()
    endforeach ()
endif ()

find_package(PkgConfig REQUIRED)
pkg_check_modules(CAIRO REQUIRED IMPORTED_TARGET cairo)
pkg_check_modules(PNG REQUIRED IMPORTED_TARGET libpng)
pkg_check_modules(JPEG REQUIRED IMPORTED_TARGET libjpeg)
# the GUI uses Tcl/Tk 8.6 (the same toolkit as the Python program's tkinter)
pkg_check_modules(TK REQUIRED IMPORTED_TARGET tk>=8.6 tk<9)

# ---- core library (libstylize) ---------------------------------------------------------------------------
add_library(stylize SHARED
        src/common.c
        src/rng.c
        src/image_io.c
        src/convolution.c
        src/color_utils.c
        src/geometry_utils.c
        src/polygon_ops.c
        src/delaunay.c
        src/enums.c
        src/image_drawer.c
        src/region.c
        src/visualizer.c
        src/distributions.c
        src/tessellations.c
        src/file_writer.c
        src/stylize_api.c)

target_include_directories(stylize PUBLIC include PRIVATE src)
target_link_libraries(stylize PRIVATE PkgConfig::CAIRO PkgConfig::PNG PkgConfig::JPEG m)
target_compile_options(stylize PRIVATE -Wall -Wextra -fvisibility=hidden)
# exact floating-point semantics (results must match the Python program bit for bit)
target_compile_options(stylize PRIVATE -ffp-contract=off -fno-fast-math)

# ---- GUI program (build/stylize) --------------------------------------------------------------------------
add_executable(stylize_gui
        src/gui/main.c
        src/gui/gui_util.c
        src/gui/image_scale.c
        src/gui/controller.c
        src/gui/options_frame.c
        src/gui/generating_frame.c
        src/gui/result_window.c
        src/gui/test_driver.c)

set_target_properties(stylize_gui PROPERTIES OUTPUT_NAME stylize)
target_link_libraries(stylize_gui PRIVATE stylize PkgConfig::TK m)
target_compile_options(stylize_gui PRIVATE -Wall -Wextra)
