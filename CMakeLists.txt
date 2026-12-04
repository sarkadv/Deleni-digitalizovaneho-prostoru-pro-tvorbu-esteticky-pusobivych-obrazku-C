cmake_minimum_required(VERSION 3.20)
project(stylize C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
if (NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif ()

# Homebrew keeps jpeg-turbo and libpng outside the default pkg-config path
if (APPLE)
    foreach (prefix /opt/homebrew /usr/local)
        foreach (pkg jpeg-turbo libpng cairo)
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
