cmake_minimum_required(VERSION 3.16)
project(psteroid5_linux LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

option(PSTEROID5_BUILD_TESTS "Build the portable host test suite from ps5/" ON)
option(PSTEROID5_STATIC_STDLIB "Link libstdc++ and libgcc statically for portability" OFF)

get_filename_component(REPO_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/.." ABSOLUTE)
set(PS5_DIR "${REPO_ROOT}/ps5")
set(MBEDTLS_DIR "${REPO_ROOT}/third_party/mbedtls")

find_package(Threads REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(SDL2 REQUIRED IMPORTED_TARGET sdl2)
pkg_check_modules(FREETYPE REQUIRED IMPORTED_TARGET freetype2)
find_package(Python3 REQUIRED COMPONENTS Interpreter)

# Vendored mbedTLS 3.6.2 (Apache-2.0 OR GPL-2.0-or-later) + Linux getrandom() entropy.
file(GLOB MBEDTLS_SOURCES "${MBEDTLS_DIR}/library/*.c")
add_library(mbedtls_psteroid5 STATIC
    ${MBEDTLS_SOURCES}
    "${PS5_DIR}/tls_entropy.c"
)
target_include_directories(mbedtls_psteroid5
    PUBLIC
        "${MBEDTLS_DIR}/include"
        "${PS5_DIR}"
    PRIVATE
        "${MBEDTLS_DIR}/library"
)
target_compile_definitions(mbedtls_psteroid5
    PUBLIC
        MBEDTLS_USER_CONFIG_FILE="tls_config.h"
)
target_compile_options(mbedtls_psteroid5 PRIVATE -O2 -w)
target_link_libraries(mbedtls_psteroid5 PUBLIC Threads::Threads)

# Embed ps5/sounds/thrust_loop.wav (Kenney Sci-Fi Sounds, CC0) as 48 kHz mono PCM.
set(GEN_DIR "${CMAKE_CURRENT_BINARY_DIR}/generated")
set(THRUST_HEADER "${GEN_DIR}/thrust_loop_pcm.hpp")
add_custom_command(
    OUTPUT "${THRUST_HEADER}"
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/gen_thrust_pcm.py"
            "${PS5_DIR}/sounds/thrust_loop.wav" "${THRUST_HEADER}"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/gen_thrust_pcm.py" "${PS5_DIR}/sounds/thrust_loop.wav"
    COMMENT "Generating thrust_loop_pcm.hpp from ps5/sounds/thrust_loop.wav"
)
add_custom_target(generate_thrust_pcm DEPENDS "${THRUST_HEADER}")

add_executable(psteroid5
    src/main.cpp
    src/platform.cpp
    src/renderer.cpp
    src/app.cpp
    "${THRUST_HEADER}"
)
add_dependencies(psteroid5 generate_thrust_pcm)
target_include_directories(psteroid5 PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
    "${GEN_DIR}"
    "${PS5_DIR}"
)
target_compile_options(psteroid5 PRIVATE -O2 -Wall -Wextra)
target_link_libraries(psteroid5 PRIVATE
    mbedtls_psteroid5
    PkgConfig::SDL2
    PkgConfig::FREETYPE
    Threads::Threads
    ${CMAKE_DL_LIBS}
    m
)
if(PSTEROID5_STATIC_STDLIB)
    target_link_options(psteroid5 PRIVATE -static-libstdc++ -static-libgcc)
endif()

# Ship default server.txt (same production server as PS5) beside the build binary.
configure_file("${PS5_DIR}/server.txt.example" "${CMAKE_CURRENT_BINARY_DIR}/server.txt" COPYONLY)
configure_file("${PS5_DIR}/server.txt.example" "${CMAKE_CURRENT_BINARY_DIR}/server.txt.example" COPYONLY)

if(PSTEROID5_BUILD_TESTS)
    function(add_ps5_test name source)
        add_executable(${name} "${PS5_DIR}/${source}")
        target_include_directories(${name} PRIVATE "${PS5_DIR}")
        # Keep assert() active in Release builds (test_space and test_patterns rely on assert).
        target_compile_options(${name} PRIVATE -O2 -UNDEBUG -Wall -Wextra -pedantic)
        target_link_libraries(${name} PRIVATE Threads::Threads m)
    endfunction()

    add_ps5_test(test_core test_core.cpp)
    add_ps5_test(test_space test_space.cpp)
    add_ps5_test(test_powerups test_powerups.cpp)
    add_ps5_test(test_sound test_sound.cpp)
    add_ps5_test(test_editor test_editor.cpp)
    add_ps5_test(test_patterns test_patterns.cpp)

    add_ps5_test(test_net test_net.cpp)
    target_link_libraries(test_net PRIVATE mbedtls_psteroid5)

    add_ps5_test(test_sio test_sio.cpp)
    target_link_libraries(test_sio PRIVATE mbedtls_psteroid5)

    add_ps5_test(test_mmo test_mmo.cpp)
    target_link_libraries(test_mmo PRIVATE mbedtls_psteroid5)
endif()
