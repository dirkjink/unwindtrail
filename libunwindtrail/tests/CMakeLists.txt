# SPDX-FileCopyrightText: 2026 unwindtrail contributors
#
# SPDX-License-Identifier: MIT

# Functional tests: build in-tree (via add_subdirectory) or standalone against
# an installed libunwindtrail:
#   cmake -S libunwindtrail/tests -B build/libunwindtrail-tests -DCMAKE_PREFIX_PATH=<install-prefix>
cmake_minimum_required(VERSION 3.28...4.4)
if(CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_CURRENT_BINARY_DIR)
  message(FATAL_ERROR "In-source builds are not supported. Remove CMakeCache.txt "
                      "and CMakeFiles/, then configure with -B <dir> or a preset.")
endif()
project(libunwindtrail-tests LANGUAGES C CXX)

if(PROJECT_IS_TOP_LEVEL)
  include(CTest)
endif()
# In-tree the alias already exists; standalone it comes from the package.
if(NOT TARGET unwindtrail::unwindtrail)
  find_package(libunwindtrail 0.4 CONFIG REQUIRED)
endif()

# What every program and library of the tests needs. Unwind tables are no
# policy but a need of the tests: a backtrace stops without them. The feature
# macros declare dladdr(), which is no part of ISO C.
function(libunwindtrail_tests_setup target)
  # <support/check.h>, <windows/fixture.h>
  target_include_directories(${target} PRIVATE ${PROJECT_SOURCE_DIR})
  if(MSVC)
    # clang-cl ignores /std:clatest for C.
    target_compile_options(${target} PRIVATE
      $<IF:$<C_COMPILER_ID:MSVC>,/std:clatest,/clang:-std=c2x>)
    target_compile_definitions(${target} PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX _WIN32_WINNT=0x0602)
  else()
    target_compile_features(${target} PRIVATE c_std_23)
    target_compile_options(${target} PRIVATE -fasynchronous-unwind-tables)
    target_compile_definitions(${target} PRIVATE
      $<$<PLATFORM_ID:Linux,Android>:_GNU_SOURCE>
      $<$<PLATFORM_ID:Darwin>:_DARWIN_C_SOURCE>
      $<$<PLATFORM_ID:OpenBSD>:_BSD_SOURCE>
      $<$<PLATFORM_ID:NetBSD>:_NETBSD_SOURCE>)
  endif()
endfunction()

# libunwindtrail_tests_add(<name> SOURCES <source>... [LIBRARIES <target>...]
#   [DEFINITIONS <macro>...]): the test libunwindtrail-tests.<name>.
function(libunwindtrail_tests_add name)
  cmake_parse_arguments(PARSE_ARGV 1 arg "" "" "SOURCES;LIBRARIES;DEFINITIONS")
  set(test_name libunwindtrail-tests.${name})
  add_executable(${test_name} ${arg_SOURCES})
  libunwindtrail_tests_setup(${test_name})
  target_link_libraries(${test_name} PRIVATE ${arg_LIBRARIES})
  target_compile_definitions(${test_name} PRIVATE ${arg_DEFINITIONS})
  libunwindtrail_tests_register(${test_name})
  if(NOT WIN32)
    # dladdr() finds only the exported functions of a program.
    set_target_properties(${test_name} PROPERTIES ENABLE_EXPORTS ON)
  endif()
endfunction()

# Runs the program <test_name> as the test of the same name.
function(libunwindtrail_tests_register test_name)
  add_test(NAME ${test_name} COMMAND ${test_name})
  set_tests_properties(${test_name} PROPERTIES TIMEOUT 60)
  if(WIN32)
    # Windows has no RPATH: the DLLs are found through the PATH.
    set_tests_properties(${test_name} PROPERTIES ENVIRONMENT_MODIFICATION
      "PATH=path_list_prepend:$<TARGET_FILE_DIR:unwindtrail::unwindtrail>;PATH=path_list_prepend:$<TARGET_FILE_DIR:libunwindtrail-tests-fixture>")
  endif()
endfunction()

# --- The platform's backend ---------------------------------------------------------
# The fixture is a shared library that calls back into the test, so that a
# backtrace crosses the boundary between two modules.
if(WIN32 AND NOT MINGW)
  set(platform windows)
  set(platform_libraries "")
else()
  set(platform itanium)
  find_package(Threads REQUIRED)
  set(platform_libraries Threads::Threads ${CMAKE_DL_LIBS})
endif()
add_library(libunwindtrail-tests-fixture SHARED ${platform}/fixture.c)
libunwindtrail_tests_setup(libunwindtrail-tests-fixture)
libunwindtrail_tests_add(${platform}
  SOURCES ${platform}/driver.c
  LIBRARIES unwindtrail::itanium libunwindtrail-tests-fixture ${platform_libraries})

# --- The source adapter for <unwind.h> ------------------------------------------------
libunwindtrail_tests_add(example SOURCES example/driver.c LIBRARIES unwindtrail::itanium)
libunwindtrail_tests_add(adapter SOURCES adapter/driver.c LIBRARIES unwindtrail::itanium)
libunwindtrail_tests_add(adapter-gcc SOURCES adapter/driver.c LIBRARIES unwindtrail::itanium
  DEFINITIONS LIBUNWINDTRAIL_ITANIUM_GCC_SEH)

# --- The languages of the public headers -----------------------------------------------
# The oldest standards the headers are meant for, C99 and C++98
# (docs/decisions/0001-adopt-cmake-canonical.md, CMK-6), without the settings of
# the other tests. MSVC has no switch for them and takes its default.
# -pedantic-errors: otherwise GCC and Clang accept newer syntax as an extension.
foreach(variant IN ITEMS c99 c99-gcc cxx98 cxx98-gcc)
  set(test_name libunwindtrail-tests.${variant})
  if(variant MATCHES "^cxx")
    add_executable(${test_name} languages/driver.cpp)
  else()
    add_executable(${test_name} languages/driver.c)
  endif()
  set_target_properties(${test_name} PROPERTIES
    C_STANDARD 99 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF
    CXX_STANDARD 98 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF
    # Warnings in the installed headers count, too.
    NO_SYSTEM_FROM_IMPORTED ON)
  target_include_directories(${test_name} PRIVATE ${PROJECT_SOURCE_DIR})
  if(NOT MSVC)
    target_compile_options(${test_name} PRIVATE -pedantic-errors -fasynchronous-unwind-tables)
  endif()
  if(variant MATCHES "-gcc$")
    target_compile_definitions(${test_name} PRIVATE LIBUNWINDTRAIL_ITANIUM_GCC_SEH)
  endif()
  target_link_libraries(${test_name} PRIVATE unwindtrail::itanium)
  libunwindtrail_tests_register(${test_name})
endforeach()

# --- stacktrail as a user ---------------------------------------------------------
# The unchanged sources of stacktrail that walk the stack (docs/stacktrail.md),
# on the installed library. Not our code: only the compiler checks it.
set(stacktrail_sources
  stacktrail/upstream/libstacktrail/simple.c
  stacktrail/upstream/libstacktrail/stacktrail.c)
set_source_files_properties(${stacktrail_sources} PROPERTIES SKIP_LINTING ON)
foreach(variant IN ITEMS stacktrail stacktrail-gcc)
  libunwindtrail_tests_add(${variant}
    SOURCES stacktrail/driver.c stacktrail/stubs.c ${stacktrail_sources}
    LIBRARIES unwindtrail::itanium ${CMAKE_DL_LIBS}
    DEFINITIONS TEST_GETIPINFO $<$<STREQUAL:${variant},stacktrail-gcc>:LIBUNWINDTRAIL_ITANIUM_GCC_SEH>)
  target_include_directories(libunwindtrail-tests.${variant} PRIVATE stacktrail/include stacktrail/upstream)
endforeach()

# stacktrail's test reads the module next to it: here the patched one.
configure_file(stacktrail/discovery/libstacktrail-unwind.cmake
  ${PROJECT_BINARY_DIR}/stacktrail-selection/libstacktrail-unwind.cmake COPYONLY)
configure_file(stacktrail/upstream/cmake/libstacktrail-unwind.test.cmake
  ${PROJECT_BINARY_DIR}/stacktrail-selection/libstacktrail-unwind.test.cmake COPYONLY)
# What is tested: the module of docs/stacktrail-discovery.patch, with which
#   stacktrail looks for an unwinder, against stacktrail's own test of it.
# Success criteria: with the option LIBSTACKTRAIL_USE_UNWINDTRAIL off, every
#   combination of link results selects the libraries that stacktrail expects.
# Why it matters: the patch must not change stacktrail for anybody who does
#   not ask for unwindtrail.
add_test(NAME libunwindtrail-tests.stacktrail-selection
  COMMAND ${CMAKE_COMMAND}
    -P ${PROJECT_BINARY_DIR}/stacktrail-selection/libstacktrail-unwind.test.cmake)

# The build tree has no package to find, so only against the installation.
if(PROJECT_IS_TOP_LEVEL)
  # Arguments in CC, such as -m32, belong to the compiler: without them the
  # project would not accept the installed package.
  set(compiler_arguments "")
  if(CMAKE_C_COMPILER_ARG1)
    string(STRIP "${CMAKE_C_COMPILER_ARG1}" compiler_arguments)
    set(compiler_arguments "-DCMAKE_C_FLAGS=${compiler_arguments}")
  endif()
  # What is tested: the same module, asked for unwindtrail, in a project that
  #   finds the installed package.
  # Success criteria: the project configures: both link checks of stacktrail
  #   pass with unwindtrail::itanium, and an explicit "no unwinder" still wins.
  # Why it matters: these are the real compiler and linker checks that decide
  #   whether stacktrail can use the installed package.
  add_test(NAME libunwindtrail-tests.stacktrail-discovery
    COMMAND ${CMAKE_COMMAND} --fresh
      -S ${PROJECT_SOURCE_DIR}/stacktrail/discovery
      -B ${PROJECT_BINARY_DIR}/stacktrail-discovery
      -G ${CMAKE_GENERATOR}
      -A "${CMAKE_GENERATOR_PLATFORM}"
      -T "${CMAKE_GENERATOR_TOOLSET}"
      -DCMAKE_C_COMPILER=${CMAKE_C_COMPILER}
      ${compiler_arguments}
      -Dlibunwindtrail_DIR=${libunwindtrail_DIR}
      -DCMAKE_TRY_COMPILE_CONFIGURATION=$<CONFIG>)
endif()
