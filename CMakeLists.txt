cmake_minimum_required(VERSION 3.22)
project(foxy_server)
cmake_policy(SET CMP0115 NEW)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
    message(FATAL_ERROR "This project requires Clang. Got: ${CMAKE_CXX_COMPILER_ID}")
endif()
if(CMAKE_CXX_COMPILER_VERSION VERSION_LESS "23")
    message(FATAL_ERROR "Clang >= 23 required. Got: ${CMAKE_CXX_COMPILER_VERSION}")
endif()

add_compile_options(-ferror-limit=1 $<$<CONFIG:Debug>:-ftemplate-backtrace-limit=0>)

set(BUILD_EXAMPLES OFF)
set(BUILD_CTL OFF)
set(BUILD_TESTING OFF)
set(BUILD_REDIS OFF CACHE BOOL "Disable Drogon Redis support (hiredis dep)" FORCE)
set(BUILD_YAML_CONFIG OFF CACHE BOOL "Disable Drogon YAML config (yaml-cpp ABI mismatch with libc++)" FORCE)
set(BUILD_MYSQL OFF CACHE BOOL "Disable Drogon MySQL backend (unused)" FORCE)
set(BUILD_SQLITE OFF CACHE BOOL "Disable Drogon SQLite backend (unused)" FORCE)
# Drogon's USE_MYSQL/USE_SQLITE3 macros are driven by system probes, not BUILD_*.
# Force them OFF to match BUILD_* and avoid undefined-reference links when the system has the libs.
set(USE_MYSQL OFF CACHE BOOL "Force-disable Drogon's USE_MYSQL macro" FORCE)
set(USE_SQLITE3 OFF CACHE BOOL "Force-disable Drogon's USE_SQLITE3 macro" FORCE)
set(BUILD_BROTLI OFF CACHE BOOL "Disable Drogon Brotli compression (unused)" FORCE)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
add_definitions(-DCMAKE_BINARY_DIR="${CMAKE_BINARY_DIR}")

# Git hooks
execute_process(
    COMMAND git config core.hooksPath .githooks
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
    ERROR_QUIET)

# Package manager & dependencies
include(cmake/cpm.cmake)
include(cmake/cmake-scripts.cmake)
include(cmake/dependencies.cmake)

# Test builds only: FOXY_TEST_TOKENINFO_HOST names a fake that replaces Google's token check (see utils/testAuth.h).
option(FOXY_TEST_AUTH "Accept tokens of a fake tokeninfo endpoint. Never for production" OFF)
if(FOXY_TEST_AUTH)
    message(STATUS "FOXY_TEST_AUTH is ON: this build must not be deployed")
    add_compile_definitions(FOXY_TEST_AUTH)
endif()

# Executable
file(GLOB_RECURSE RESOURCES src/*.*)
add_executable(foxy_server ${RESOURCES})
target_include_directories(${PROJECT_NAME} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")

include_directories(${CMAKE_SOURCE_DIR}/src/code)

# Link dependencies
# main() asks libpq for the schema before the server starts.
find_package(PostgreSQL REQUIRED)
target_link_libraries(${PROJECT_NAME} PRIVATE drogon cpr fmt::fmt PostgreSQL::PostgreSQL ${ZLIB_LIBRARY}
                                              ${UNISTRING_LIBRARY})

# Post-target: sentry (conditional), formatting, sanitizers, tests
include(cmake/sentry.cmake)
include(cmake/format.cmake)
include(cmake/sanitizers.cmake)
include(cmake/tests.cmake)
