# SPDX-License-Identifier: MIT
cmake_minimum_required(VERSION 3.28)
project(stacktrail_unwindtrail_discovery LANGUAGES C)

# Native use: configure against the real installed unwindtrail package.
# Portable use: link against a clearly identified test-only static archive.
# The same, patched upstream function must run real compiler/link checks.
if(DEFINED UNWINDTRAIL_FIXTURE_LIBRARY)
    if(WIN32)
        message(FATAL_ERROR "The discovery surrogate is for non-Windows hosts only")
    endif()
    include(CMakePackageConfigHelpers)
    set(package "${CMAKE_CURRENT_BINARY_DIR}/mock-unwindtrail")
    file(MAKE_DIRECTORY "${package}")
    file(WRITE "${package}/unwindtrailConfig.cmake"
"add_library(unwindtrail::unwindtrail STATIC IMPORTED)
set_target_properties(unwindtrail::unwindtrail PROPERTIES
  IMPORTED_LOCATION \"${UNWINDTRAIL_FIXTURE_LIBRARY}\"
  INTERFACE_COMPILE_DEFINITIONS UNWINDTRAIL_STATIC
  INTERFACE_INCLUDE_DIRECTORIES \"${UNWINDTRAIL_FIXTURE_ROOT}/include\")
add_library(unwindtrail::itanium INTERFACE IMPORTED)
set_target_properties(unwindtrail::itanium PROPERTIES
  INTERFACE_LINK_LIBRARIES unwindtrail::unwindtrail
  INTERFACE_INCLUDE_DIRECTORIES \"${UNWINDTRAIL_FIXTURE_ROOT}/tests/stacktrail/portable_include\")
")
    write_basic_package_version_file("${package}/unwindtrailConfigVersion.cmake"
        VERSION 0.3.0 COMPATIBILITY SameMinorVersion)
    set(unwindtrail_DIR "${package}")
endif()

include("${CMAKE_CURRENT_LIST_DIR}/libstacktrail-unwind.cmake")
set(LIBSTACKTRAIL_USE_UNWINDTRAIL ON CACHE BOOL "" FORCE)
unset(LIBSTACKTRAIL_HAVE_UNWIND CACHE)
# Retest even if the child configure directory is reused.
unset(LIBSTACKTRAIL_UNWIND_UNWINDTRAIL CACHE)
unset(LIBSTACKTRAIL_GETIPINFO_UNWINDTRAIL CACHE)
libstacktrail_find_unwinder()
if(NOT LIBSTACKTRAIL_HAVE_UNWIND OR NOT HAVE_GETIPINFO OR
   NOT libstacktrail_unwind_libraries STREQUAL "unwindtrail::itanium")
    message(FATAL_ERROR "Stacktrail did not discover both unwindtrail API probes")
endif()

# Explicit user opt-out must win, even if successful results are cached.
set(LIBSTACKTRAIL_HAVE_UNWIND OFF CACHE BOOL "" FORCE)
libstacktrail_find_unwinder()
if(LIBSTACKTRAIL_HAVE_UNWIND OR HAVE_GETIPINFO OR libstacktrail_unwind_libraries)
    message(FATAL_ERROR "Explicit opt-out was ignored")
endif()
