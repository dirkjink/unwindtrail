# SPDX-FileCopyrightText: 2026 unwindtrail contributors
#
# SPDX-License-Identifier: MIT

cmake_minimum_required(VERSION 3.28...4.4)
project(stacktrail-discovery LANGUAGES C)

# Configured by a test against the installed libunwindtrail: the patched
# function of stacktrail must pass its real compiler and linker checks.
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
