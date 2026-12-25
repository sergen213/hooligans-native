cmake_minimum_required(VERSION 3.30)
project(hooligans_native VERSION 0.1.0
    DESCRIPTION "Native Linux host for Hooligans: Storm Over Europe (bring your own disc)"
    LANGUAGES C CXX ASM)

set(CMAKE_CXX_STANDARD 26)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF) # no modules here, and Ninja 1.13.2 can abort while scanning
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
# The guest image is mapped at its fixed base 0x400000, so the host must never live there.
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
include(CheckPIESupported)
check_pie_supported()

if(NOT (CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_SYSTEM_PROCESSOR MATCHES "x86_64|AMD64"))
    message(FATAL_ERROR "hooligans-native targets Linux x86-64")
endif()

option(HGN_BUILD_TESTS "Build automated tests" ON)
option(HGN_BUILD_LAUNCHER "Build the Qt 6 launcher" ON)
option(HGN_WERROR "Treat warnings as errors" OFF)

add_compile_options(-Wall -Wextra)
if(HGN_WERROR)
    add_compile_options(-Werror)
endif()
include_directories(${CMAKE_SOURCE_DIR}/src ${CMAKE_BINARY_DIR}/generated)
configure_file(cmake/version.h.in generated/version.h @ONLY)

find_package(SDL3 REQUIRED CONFIG)
find_package(Threads REQUIRED)

if(HGN_BUILD_TESTS)
    enable_testing()
endif()
foreach(module core formats installer runtime port platform base ui screens logic triggers opponents net match play renderer audio video win32 game app)
    if(EXISTS ${CMAKE_SOURCE_DIR}/src/${module}/CMakeLists.txt)
        add_subdirectory(src/${module})
    endif()
endforeach()
if(HGN_BUILD_LAUNCHER AND EXISTS ${CMAKE_SOURCE_DIR}/src/launcher/CMakeLists.txt)
    add_subdirectory(src/launcher)
endif()
foreach(extra tools packaging)
    if(EXISTS ${CMAKE_SOURCE_DIR}/${extra}/CMakeLists.txt)
        add_subdirectory(${extra})
    endif()
endforeach()
if(HGN_BUILD_TESTS)
    add_subdirectory(tests)
endif()
