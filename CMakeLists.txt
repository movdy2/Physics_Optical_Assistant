cmake_minimum_required(VERSION 3.21)

# version.json is the single source of truth for the release version (the Nix package reads it too).
file(READ "${CMAKE_CURRENT_LIST_DIR}/version.json" PHY104_VERSION_JSON)
string(JSON PHY104_RELEASE_VERSION GET "${PHY104_VERSION_JSON}" version)
if(NOT "${PHY104_RELEASE_VERSION}" MATCHES "^[0-9]+\\.[0-9]+\\.[0-9]+$")
    message(FATAL_ERROR "version.json: \"version\" must be MAJOR.MINOR.PATCH, got \"${PHY104_RELEASE_VERSION}\"")
endif()

project(PHY104OpticalAssistant VERSION ${PHY104_RELEASE_VERSION} LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(PHY104_BUILD_GUI   "Build the Qt6 desktop application" ON)
option(PHY104_BUILD_TESTS "Build unit tests"                  ON)

# Optional asset-generation helper. Lua is only needed when regenerating diagrams;
# the application and its build do not embed or depend on a Lua runtime.
find_program(PHY104_LUA_EXECUTABLE NAMES lua lua5.4 lua5.3 lua5.2 lua5.1 luajit)
if(PHY104_LUA_EXECUTABLE)
    add_custom_target(generate_diagrams
        COMMAND "${PHY104_LUA_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/make_diagrams.lua"
        WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
        COMMENT "Generate the theme-aware SVG optics diagrams")
endif()

# ------------------------------------------------------------------
# Version / build identity: the application version and the diagnostic report read the header below.
# ------------------------------------------------------------------
set(PHY104_VERSION_MAJOR ${PROJECT_VERSION_MAJOR})
set(PHY104_VERSION_MINOR ${PROJECT_VERSION_MINOR})
set(PHY104_VERSION_PATCH ${PROJECT_VERSION_PATCH})

# Git commit the build was made from, captured when CMake configures. Trees without a checkout
# (release archives, Nix, Flatpak) keep "unknown".
set(PHY104_GIT_COMMIT "unknown")
find_program(PHY104_GIT_EXECUTABLE NAMES git)
if(PHY104_GIT_EXECUTABLE AND EXISTS "${CMAKE_SOURCE_DIR}/.git")
    file(TO_CMAKE_PATH "${CMAKE_SOURCE_DIR}" PHY104_GIT_DIRECTORY)
    execute_process(
        COMMAND "${PHY104_GIT_EXECUTABLE}" -c "safe.directory=${PHY104_GIT_DIRECTORY}" rev-parse --short=12 HEAD
        WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
        RESULT_VARIABLE PHY104_GIT_RESULT
        OUTPUT_VARIABLE PHY104_GIT_OUTPUT
        ERROR_QUIET
        OUTPUT_STRIP_TRAILING_WHITESPACE)
    if(PHY104_GIT_RESULT EQUAL 0 AND PHY104_GIT_OUTPUT MATCHES "^[0-9a-f]+$")
        set(PHY104_GIT_COMMIT "${PHY104_GIT_OUTPUT}")
    endif()
endif()

# Build date (UTC)
string(TIMESTAMP PHY104_BUILD_DATE "%Y-%m-%d %H:%M:%S UTC")

# Configure the header that carries the build identity into the application
configure_file(${CMAKE_SOURCE_DIR}/src/core/version.h.in
               ${CMAKE_BINARY_DIR}/src/core/version.h
               @ONLY)
message(STATUS "PHY104 Optical Assistant ${PROJECT_VERSION} (commit ${PHY104_GIT_COMMIT})")

# ------------------------------------------------------------------
# Version consistency: the packaging recipe and the release notes repeat the version, so refuse to
# configure when one of those copies has drifted from version.json.
# ------------------------------------------------------------------
function(phy104_require_version relative_path regex what)
    set(path "${CMAKE_SOURCE_DIR}/${relative_path}")
    if(NOT EXISTS "${path}")
        message(FATAL_ERROR "Version consistency: ${relative_path} is missing; it must declare ${what} ${PROJECT_VERSION}.")
    endif()
    file(STRINGS "${path}" found REGEX "${regex}" LIMIT_COUNT 1)
    if(NOT "${found}" MATCHES "${regex}")
        message(FATAL_ERROR "Version consistency: ${relative_path} has no ${what} line.")
    endif()
    if(NOT "${CMAKE_MATCH_1}" STREQUAL "${PROJECT_VERSION}")
        message(FATAL_ERROR "Version consistency: ${relative_path} declares ${what} ${CMAKE_MATCH_1}, version.json declares ${PROJECT_VERSION}.")
    endif()
endfunction()

phy104_require_version(packaging/aur/PKGBUILD "^pkgver=([0-9]+\\.[0-9]+\\.[0-9]+)([^0-9.]|$)" pkgver)
phy104_require_version(packaging/aur/.SRCINFO "^[^A-Za-z0-9]*pkgver = ([0-9]+\\.[0-9]+\\.[0-9]+)([^0-9.]|$)" pkgver)
phy104_require_version("docs/releases/${PROJECT_VERSION}.md" "^# .* ([0-9]+\\.[0-9]+\\.[0-9]+)([^0-9.]|$)" "release notes")

# Apply warning flags to each target explicitly so the production layers can use the
# stricter set without imposing new diagnostics on test fixtures.
function(phy104_enable_warnings target)
    if(MSVC)
        target_compile_options(${target} PRIVATE /utf-8 /W4)   # /utf-8: Greek symbols in source files
    elseif(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(${target} PRIVATE -Wall -Wextra)
        if("${ARGV1}" STREQUAL "STRICT")
            target_compile_options(${target} PRIVATE -Wshadow -Wold-style-cast -Wconversion)
        endif()
    endif()
endfunction()

# Business layer: pure C++, no Qt -> easy to unit test
add_subdirectory(src/core)

# Data layer + application (needs Qt 6)
if(PHY104_BUILD_GUI)
    add_subdirectory(src)
endif()

if(PHY104_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
