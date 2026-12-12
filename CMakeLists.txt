cmake_minimum_required(VERSION 3.21)

# data/content.sqlite3 is the single source of truth for the release metadata (the `meta` table);
# CMake reads the version from it at configure time. The Nix package cannot parse SQLite at
# evaluation time, so packaging/nix/version.nix carries a copy of the same three values, and this
# configure step refuses to continue while the copy has drifted from the database.
set(PHY104_CONTENT_DB "${CMAKE_CURRENT_LIST_DIR}/data/content.sqlite3")
find_program(PHY104_SQLITE3_CLI NAMES sqlite3)
find_program(PHY104_PYTHON3 NAMES python3 python)
if(NOT PHY104_SQLITE3_CLI AND NOT PHY104_PYTHON3)
    # Windows runners ship CPython via setup-python without a python3 alias; locate it through CMake.
    find_package(Python3 COMPONENTS Interpreter)
    if(Python3_Interpreter_FOUND)
        set(PHY104_PYTHON3 "${Python3_EXECUTABLE}")
    endif()
endif()

# Reads one value from the content database meta table: phy104_content_meta(<output> <key>).
function(phy104_content_meta output key)
    if(PHY104_SQLITE3_CLI)
        execute_process(
            COMMAND "${PHY104_SQLITE3_CLI}" -readonly -noheader -list "${PHY104_CONTENT_DB}"
                    "SELECT value FROM meta WHERE key = '${key}';"
            RESULT_VARIABLE result OUTPUT_VARIABLE value ERROR_QUIET OUTPUT_STRIP_TRAILING_WHITESPACE)
    elseif(PHY104_PYTHON3)
        execute_process(
            COMMAND "${PHY104_PYTHON3}" -c
                    "import sqlite3, sys; row = sqlite3.connect('file:' + sys.argv[1] + '?mode=ro', uri=True).execute('SELECT value FROM meta WHERE key = ?', (sys.argv[2],)).fetchone(); print(row[0] if row else '')"
                    "${PHY104_CONTENT_DB}" "${key}"
            RESULT_VARIABLE result OUTPUT_VARIABLE value ERROR_QUIET OUTPUT_STRIP_TRAILING_WHITESPACE)
    else()
        message(FATAL_ERROR "data/content.sqlite3 holds the release metadata; install the sqlite3 CLI or python3 so CMake can read it at configure time.")
    endif()
    if(NOT result EQUAL 0)
        message(FATAL_ERROR "Could not read '${key}' from data/content.sqlite3 (is the file a valid content database?).")
    endif()
    string(STRIP "${value}" value)
    set(${output} "${value}" PARENT_SCOPE)
endfunction()

phy104_content_meta(PHY104_RELEASE_VERSION "version")
if(NOT "${PHY104_RELEASE_VERSION}" MATCHES "^[0-9]+\\.[0-9]+\\.[0-9]+$")
    message(FATAL_ERROR "content.sqlite3 meta: \"version\" must be MAJOR.MINOR.PATCH, got \"${PHY104_RELEASE_VERSION}\"")
endif()
phy104_content_meta(PHY104_META_NAME "name")
phy104_content_meta(PHY104_META_DESCRIPTION "description")

# The Nix package cannot read SQLite at evaluation time, so packaging/nix/version.nix carries a
# copy of the three values it needs; refuse to configure while the copy has drifted.
file(READ "${CMAKE_CURRENT_LIST_DIR}/packaging/nix/version.nix" PHY104_NIX_METADATA)
string(REGEX MATCH "version = \"([0-9]+\\.[0-9]+\\.[0-9]+)\"" PHY104_NIX_VERSION_MATCH "${PHY104_NIX_METADATA}")
set(PHY104_NIX_VERSION "${CMAKE_MATCH_1}")
string(REGEX MATCH "name = \"([^\"]*)\"" PHY104_NIX_NAME_MATCH "${PHY104_NIX_METADATA}")
set(PHY104_NIX_NAME "${CMAKE_MATCH_1}")
string(REGEX MATCH "description = \"([^\"]*)\"" PHY104_NIX_DESCRIPTION_MATCH "${PHY104_NIX_METADATA}")
set(PHY104_NIX_DESCRIPTION "${CMAKE_MATCH_1}")
if(NOT "${PHY104_NIX_VERSION}" STREQUAL "${PHY104_RELEASE_VERSION}" OR
   NOT "${PHY104_NIX_NAME}" STREQUAL "${PHY104_META_NAME}" OR
   NOT "${PHY104_NIX_DESCRIPTION}" STREQUAL "${PHY104_META_DESCRIPTION}")
    message(FATAL_ERROR "packaging/nix/version.nix has drifted from data/content.sqlite3 (meta). Rewrite it to exactly:
{
  version = "${PHY104_RELEASE_VERSION}";
  name = "${PHY104_META_NAME}";
  description = "${PHY104_META_DESCRIPTION}";
}
(or update the meta rows of the database instead)")
endif()

project(PHY104OpticalAssistant VERSION ${PHY104_RELEASE_VERSION} LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(PHY104_BUILD_GUI   "Build the Qt6 desktop application" ON)
option(PHY104_BUILD_TESTS "Build unit tests"                  ON)

# Lua runs the tools in tools/ (diagram generation, screenshot comparison, warning annotation and
# the citation guard); the application itself does not embed or depend on a Lua runtime. Found
# before add_subdirectory(tests) so the citation test can skip on a machine without it.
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
# configure when one of those copies has drifted from the database.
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
        message(FATAL_ERROR "Version consistency: ${relative_path} declares ${what} ${CMAKE_MATCH_1}, content.sqlite3 (meta) declares ${PROJECT_VERSION}.")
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
