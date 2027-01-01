# SPDX-FileCopyrightText: 2026 unwindtrail contributors
#
# SPDX-License-Identifier: MIT

cmake_minimum_required(VERSION 3.28...4.4)

# In-source builds would drop the generated export.h right next to the
# real headers in libunwindtrail/libunwindtrail/. Checked before project() so it fails
# before compiler detection.
if(CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_CURRENT_BINARY_DIR)
  message(FATAL_ERROR "In-source builds are not supported. Remove CMakeCache.txt "
                      "and CMakeFiles/, then configure with -B <dir> or a preset.")
endif()

project(libunwindtrail VERSION 0.4.0
  DESCRIPTION "Read-only stack unwinding with the unwinder of the platform"
  LANGUAGES C)

# Tests are on by default only when this package is the top-level project;
# a workspace switches them on explicitly.
if(PROJECT_IS_TOP_LEVEL)
  include(CTest)
endif()
option(LIBUNWINDTRAIL_BUILD_TESTS "Build libunwindtrail unit and functional tests" ${PROJECT_IS_TOP_LEVEL})
option(LIBUNWINDTRAIL_BUILD_API_DOCS "Add the target libunwindtrail_api_docs (requires Doxygen)" OFF)
option(LIBUNWINDTRAIL_FUZZING "Build the fuzz targets as libFuzzer executables (Clang)" OFF)
if(LIBUNWINDTRAIL_FUZZING AND NOT CMAKE_C_COMPILER_ID MATCHES "Clang")
  message(FATAL_ERROR "LIBUNWINDTRAIL_FUZZING requires Clang (libFuzzer); use the preset fuzz with CC=clang CXX=clang++")
endif()

include(GenerateExportHeader)
include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

# --- Version compatibility ------------------------------------------------------
# Semantic versioning: a new major version may break the API and ABI, and so
# may every new minor version while the major version is 0. The soname and
# the installed package's compatibility follow that: libunwindtrail.so.0.4 and
# SameMinorVersion during 0.x, libunwindtrail.so.1 and SameMajorVersion from 1.0 on.
# A consumer built against 0.4 then neither loads nor finds 0.5 (CMK-8,
# CMK-14).
if(PROJECT_VERSION_MAJOR EQUAL 0)
  set(libunwindtrail_soversion 0.${PROJECT_VERSION_MINOR})
  set(libunwindtrail_compatibility SameMinorVersion)
else()
  set(libunwindtrail_soversion ${PROJECT_VERSION_MAJOR})
  set(libunwindtrail_compatibility SameMajorVersion)
endif()

# --- Language standard ------------------------------------------------------------
# PRIVATE, not PUBLIC: the sources need C23, the public headers only C99 or
# C++, so a program chooses its standard itself. MSVC has C23 only as
# /std:clatest, which older versions of CMake do not know as c_std_23
# (docs/decisions/0001-adopt-cmake-canonical.md). clang-cl ignores that option
# for C and takes Clang's own.
function(libunwindtrail_use_c23 target)
  if(CMAKE_C_COMPILER_ID STREQUAL "MSVC")
    target_compile_options(${target} PRIVATE /std:clatest)
  elseif(MSVC) # clang-cl
    target_compile_options(${target} PRIVATE /clang:-std=c2x)
  else()
    target_compile_features(${target} PRIVATE c_std_23)
  endif()
endfunction()

# --- Platform-specific implementation ---------------------------------------------
# libunwindtrail/<platform>/ calls the unwinder of the platform and is added
# below the library target (PLAT-1, PLAT-2):
# - itanium: the <unwind.h> of GCC or Clang, on Unix systems and with MinGW;
# - windows: the functions of Windows, for MSVC and clang-cl, which have no
#   <unwind.h>.
# So on Windows the compiler decides, not the system. Each directory needs
# the headers of its target: STRINGS lists only what the target can build.
if(WIN32 AND NOT MINGW)
  set(libunwindtrail_platforms windows)
else()
  set(libunwindtrail_platforms itanium)
endif()
set(LIBUNWINDTRAIL_PLATFORM "auto" CACHE STRING
  "Platform implementation: auto, or the directory of the target (itanium, windows)")
set_property(CACHE LIBUNWINDTRAIL_PLATFORM PROPERTY STRINGS auto ${libunwindtrail_platforms})
if(LIBUNWINDTRAIL_PLATFORM STREQUAL "auto")
  set(libunwindtrail_platform ${libunwindtrail_platforms})
elseif(LIBUNWINDTRAIL_PLATFORM IN_LIST libunwindtrail_platforms)
  set(libunwindtrail_platform ${LIBUNWINDTRAIL_PLATFORM})
else()
  message(FATAL_ERROR "LIBUNWINDTRAIL_PLATFORM must be auto or ${libunwindtrail_platforms} on "
                      "this target, not '${LIBUNWINDTRAIL_PLATFORM}'")
endif()

option(LIBUNWINDTRAIL_ITANIUM_DISABLE_OPTIONAL
  "itanium: use none of the optional queries of the unwinder (to test the fallback)" OFF)
option(LIBUNWINDTRAIL_REQUIRE_IP_INFO
  "itanium: stop if the unwinder has no _Unwind_GetIPInfo()" OFF)

# --- What the target offers -------------------------------------------------------
if(libunwindtrail_platform STREQUAL "windows")
  if(CMAKE_C_COMPILER_ID STREQUAL "MSVC")
    if(CMAKE_C_COMPILER_VERSION VERSION_LESS 19.44)
      message(FATAL_ERROR "libunwindtrail: MSVC 19.44 (Visual Studio 2022 17.14) or newer is needed")
    endif()
  elseif(NOT (CMAKE_C_COMPILER_ID STREQUAL "Clang" AND CMAKE_C_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC"))
    message(FATAL_ERROR "libunwindtrail: Windows needs MSVC, clang-cl, or MinGW with GCC or Clang")
  endif()
  set(libunwindtrail_link_libraries kernel32)
else()
  if(NOT CMAKE_C_COMPILER_ID MATCHES "^(GNU|Clang|AppleClang|IntelLLVM)$")
    message(FATAL_ERROR "libunwindtrail: this target needs GCC, Clang or icx with their unwinder")
  endif()
  # Not a policy but a need of the code: a backtrace stops at the first
  # function without unwind tables.
  include(CheckCCompilerFlag)
  check_c_compiler_flag(-fasynchronous-unwind-tables LIBUNWINDTRAIL_HAS_ASYNC_UNWIND_TABLES)
  if(LIBUNWINDTRAIL_HAS_ASYNC_UNWIND_TABLES)
    set(libunwindtrail_unwind_table_flag -fasynchronous-unwind-tables)
  else()
    check_c_compiler_flag(-funwind-tables LIBUNWINDTRAIL_HAS_UNWIND_TABLES)
    if(NOT LIBUNWINDTRAIL_HAS_UNWIND_TABLES)
      message(FATAL_ERROR "libunwindtrail: the compiler must generate unwind tables")
    endif()
    set(libunwindtrail_unwind_table_flag -funwind-tables)
  endif()
  include(cmake/libunwindtrail-itanium-unwinder.cmake)
  libunwindtrail_find_itanium_unwinder()
  if(LIBUNWINDTRAIL_ITANIUM_DISABLE_OPTIONAL)
    foreach(feature IN ITEMS IP_INFO CFA REGION_START LSDA FIND_ENCLOSING)
      set(LIBUNWINDTRAIL_HAVE_${feature} OFF)
    endforeach()
    message(STATUS "libunwindtrail: optional queries of the unwinder switched off")
  endif()
  if(NOT LIBUNWINDTRAIL_HAVE_IP_INFO)
    if(LIBUNWINDTRAIL_REQUIRE_IP_INFO)
      message(FATAL_ERROR "libunwindtrail: the unwinder has no _Unwind_GetIPInfo()")
    elseif(NOT LIBUNWINDTRAIL_ITANIUM_DISABLE_OPTIONAL)
      message(WARNING "libunwindtrail: the unwinder has no _Unwind_GetIPInfo(); "
                      "interrupted instructions are not recognized")
    endif()
  endif()
  configure_file(libunwindtrail/private/itanium_features.h.in
    ${PROJECT_BINARY_DIR}/libunwindtrail/private/itanium_features.h @ONLY)
endif()

# --- Library target -----------------------------------------------------------
# A library in C: libunwindtrail.a / libunwindtrail.so, imported as
# unwindtrail::unwindtrail. Code in C++ links it like any other; the headers
# have the extern "C" guards (CODE-11).
add_library(libunwindtrail)
add_library(unwindtrail::unwindtrail ALIAS libunwindtrail)
set_target_properties(libunwindtrail PROPERTIES
  OUTPUT_NAME            unwindtrail
  EXPORT_NAME            unwindtrail
  DEBUG_POSTFIX          d
  VERSION                ${PROJECT_VERSION}
  SOVERSION              ${libunwindtrail_soversion}
  C_VISIBILITY_PRESET    hidden)

generate_export_header(libunwindtrail
  BASE_NAME        libunwindtrail
  EXPORT_FILE_NAME ${PROJECT_BINARY_DIR}/libunwindtrail/export.h)
configure_file(libunwindtrail/version.h.in ${PROJECT_BINARY_DIR}/libunwindtrail/version.h @ONLY)

target_sources(libunwindtrail
  PRIVATE
    libunwindtrail/walk.c
  PUBLIC FILE_SET HEADERS
    BASE_DIRS ${PROJECT_SOURCE_DIR}
    FILES
      libunwindtrail/libunwindtrail.h
      libunwindtrail/itanium.h
      libunwindtrail/details/platform_config.h
  PUBLIC FILE_SET generated TYPE HEADERS
    BASE_DIRS ${PROJECT_BINARY_DIR}
    FILES
      ${PROJECT_BINARY_DIR}/libunwindtrail/export.h
      ${PROJECT_BINARY_DIR}/libunwindtrail/version.h
  PRIVATE FILE_SET private TYPE HEADERS
    BASE_DIRS ${PROJECT_SOURCE_DIR}
    FILES
      libunwindtrail/private/walk.h
      libunwindtrail/private/windows_x64.h)

libunwindtrail_use_c23(libunwindtrail)
target_link_libraries(libunwindtrail PRIVATE ${libunwindtrail_link_libraries})
if(libunwindtrail_platform STREQUAL "windows")
  target_compile_definitions(libunwindtrail PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX _WIN32_WINNT=0x0602)
else()
  target_compile_options(libunwindtrail PRIVATE ${libunwindtrail_unwind_table_flag})
endif()
if(NOT BUILD_SHARED_LIBS)
  target_compile_definitions(libunwindtrail PUBLIC LIBUNWINDTRAIL_STATIC_DEFINE)
endif()

# --- Source adapter for <unwind.h> ---------------------------------------------
# unwindtrail::itanium makes #include <unwind.h> find the read-only subset of
# <libunwindtrail/itanium.h>. Only a program that links it gets the
# directory: the library itself and every other user see the unwind.h of the
# compiler.
add_library(libunwindtrail-itanium INTERFACE)
add_library(unwindtrail::itanium ALIAS libunwindtrail-itanium)
# EXPORT_NO_SYSTEM: the directories of an imported target are system
# directories by default, and clang-cl searches those (-imsvc) only after its
# own headers, so it would find Clang's <unwind.h>.
set_target_properties(libunwindtrail-itanium PROPERTIES
  EXPORT_NAME      itanium
  EXPORT_NO_SYSTEM ON)
target_link_libraries(libunwindtrail-itanium INTERFACE libunwindtrail)
target_sources(libunwindtrail-itanium
  INTERFACE FILE_SET compat TYPE HEADERS
    BASE_DIRS ${PROJECT_SOURCE_DIR}/libunwindtrail/compat
    FILES
      libunwindtrail/compat/unwind.h)

# --- Unit tests -------------------------------------------------------------------
# Static configurations only: hidden visibility keeps internals out of a
# shared library (as in every library package of the template).
get_target_property(libunwindtrail_type libunwindtrail TYPE)
if(BUILD_TESTING AND LIBUNWINDTRAIL_BUILD_TESTS AND libunwindtrail_type STREQUAL "STATIC_LIBRARY")
  set(libunwindtrail_unit_tests ON)
else()
  set(libunwindtrail_unit_tests OFF)
endif()

# libunwindtrail/walk.test.c -> target libunwindtrail.walk.test
function(libunwindtrail_add_unit_test source)
  if(NOT libunwindtrail_unit_tests)
    return()
  endif()
  file(RELATIVE_PATH test_name ${PROJECT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/${source})
  string(REGEX REPLACE "\\.c$" "" test_name "${test_name}")
  string(REPLACE "/" "." test_name "${test_name}")
  add_executable(${test_name} ${source})
  libunwindtrail_use_c23(${test_name})
  target_link_libraries(${test_name} PRIVATE libunwindtrail)
  # <support/check.h>
  target_include_directories(${test_name} PRIVATE ${PROJECT_SOURCE_DIR}/tests)
  add_test(NAME ${test_name} COMMAND ${test_name})
  set_tests_properties(${test_name} PROPERTIES TIMEOUT 60)
endfunction()

libunwindtrail_add_unit_test(libunwindtrail/walk.test.c)
libunwindtrail_add_unit_test(libunwindtrail/push.test.c)

if(libunwindtrail_unit_tests AND UNIX)
  # What is tested: which functions of others the built library calls.
  # Success criteria: only those of the unwinder, and those that copy or clear
  #   memory (cmake/libunwindtrail-check-calls.cmake).
  # Why it matters: on Unix the library promises to allocate no memory and to
  #   take no lock. Programs take a backtrace in a signal handler, where
  #   either can block forever, but only now and then, so no run shows it.
  add_test(NAME libunwindtrail.calls
    COMMAND ${CMAKE_COMMAND} -DNM=${CMAKE_NM} -DLIBRARY=$<TARGET_FILE:libunwindtrail>
      -DUNDERSCORE=$<BOOL:${APPLE}>
      -P ${PROJECT_SOURCE_DIR}/cmake/libunwindtrail-check-calls.cmake)
endif()

# The unchanged sources of stacktrail that walk the stack, on the core of
# this library with a deterministic backend: once per way to read the
# callback result (LLVM, GCC on Windows) and with and without
# _Unwind_GetIPInfo(). The test defines the two entry points itself, so the
# linker does not take the platform's from the static library.
if(libunwindtrail_unit_tests)
  set(stacktrail_dir ${PROJECT_SOURCE_DIR}/tests/stacktrail)
  foreach(variant IN ITEMS llvm-ipinfo llvm-ip gcc-ipinfo gcc-ip)
    set(test_name libunwindtrail.stacktrail_contract.test.${variant})
    add_executable(${test_name}
      libunwindtrail/stacktrail_contract.test.c
      tests/stacktrail/stubs.c
      tests/stacktrail/upstream/libstacktrail/simple.c
      tests/stacktrail/upstream/libstacktrail/stacktrail.c)
    # Not our code: only the compiler checks it (docs/stacktrail.md).
    set_source_files_properties(
      tests/stacktrail/upstream/libstacktrail/simple.c
      tests/stacktrail/upstream/libstacktrail/stacktrail.c
      PROPERTIES SKIP_LINTING ON)
    libunwindtrail_use_c23(${test_name})
    target_link_libraries(${test_name} PRIVATE unwindtrail::itanium)
    target_include_directories(${test_name} PRIVATE
      ${PROJECT_SOURCE_DIR}/tests ${stacktrail_dir}/include ${stacktrail_dir}/upstream)
    target_compile_definitions(${test_name} PRIVATE
      $<$<STREQUAL:${variant},gcc-ipinfo>:LIBUNWINDTRAIL_ITANIUM_GCC_SEH>
      $<$<STREQUAL:${variant},gcc-ip>:LIBUNWINDTRAIL_ITANIUM_GCC_SEH>
      $<$<STREQUAL:${variant},llvm-ipinfo>:TEST_GETIPINFO>
      $<$<STREQUAL:${variant},gcc-ipinfo>:TEST_GETIPINFO>)
    add_test(NAME ${test_name} COMMAND ${test_name})
  endforeach()
endif()

# --- Fuzz targets -------------------------------------------------------------------
# A fuzz target (*.fuzz.c next to the code, like a unit test) defines
# libFuzzer's entry point LLVMFuzzerTestOneInput and checks the invariants
# of the code under test (docs/spec/testing.md, TEST-8). It is built one of two
# ways:
# - regression, in every test run and with any compiler: linked with
#   fuzz/regression_main.c, it replays the empty input and its corpus
#   fuzz/corpus/<target>/ (static configurations only, as unit tests);
# - with LIBUNWINDTRAIL_FUZZING (Clang, preset "fuzz"): a libFuzzer executable,
#   run by the nightly Fuzz workflow.
# libunwindtrail/walk.fuzz.c -> target libunwindtrail.walk.fuzz
function(libunwindtrail_add_fuzz_target source)
  file(RELATIVE_PATH name ${PROJECT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/${source})
  string(REGEX REPLACE "\\.c$" "" name "${name}")
  string(REPLACE "/" "." name "${name}")
  if(LIBUNWINDTRAIL_FUZZING)
    add_executable(${name} ${source})
    libunwindtrail_use_c23(${name})
    target_link_libraries(${name} PRIVATE libunwindtrail)
    target_link_options(${name} PRIVATE -fsanitize=fuzzer)
  elseif(libunwindtrail_unit_tests AND NOT WIN32) # regression_main.c needs POSIX
    add_executable(${name} ${source} ${PROJECT_SOURCE_DIR}/fuzz/regression_main.c)
    target_link_libraries(${name} PRIVATE libunwindtrail)
    libunwindtrail_use_c23(${name})
    # scandir() of regression_main.c (CODE-2); with 32-bit processors it fails
    # for file numbers that need 64 bits, unless off_t and ino_t have them.
    target_compile_definitions(${name} PRIVATE _POSIX_C_SOURCE=200809L _FILE_OFFSET_BITS=64)
    add_test(NAME ${name} COMMAND ${name} ${PROJECT_SOURCE_DIR}/fuzz/corpus/${name})
  endif()
endfunction()

libunwindtrail_add_fuzz_target(libunwindtrail/walk.fuzz.c)

# --- Platform directory -----------------------------------------------------------
# The one place where a subdirectory of the sources gets its own
# CMakeLists.txt (CMK-11): it is added conditionally. It only contributes
# sources and unit tests.
add_subdirectory(libunwindtrail/${libunwindtrail_platform})

# --- Platform configuration ---------------------------------------------------------
# libunwindtrail/details/platform_config.h is the one file that tests the
# compiler's and the platform's macros (PLAT-4); code reads its flags with
# LIBUNWINDTRAIL_IS(<flag>) (PLAT-5). Its unit test compares the flags with what
# CMake found; the tests below it show that a mistake does not compile and,
# with Clang, that the header names every target it knows (PLAT-6). They call
# the compiler directly with GCC's and Clang's options, so not with MSVC's
# (TOOL-5).
if(libunwindtrail_unit_tests)
  if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    set(libunwindtrail_expected_os OS_LINUX)
  elseif(CMAKE_SYSTEM_NAME STREQUAL "Darwin")
    set(libunwindtrail_expected_os OS_MACOS)
  elseif(CMAKE_SYSTEM_NAME STREQUAL "Windows")
    set(libunwindtrail_expected_os OS_WINDOWS)
  elseif(CMAKE_SYSTEM_NAME STREQUAL "FreeBSD")
    set(libunwindtrail_expected_os OS_FREEBSD)
  elseif(CMAKE_SYSTEM_NAME STREQUAL "OpenBSD")
    set(libunwindtrail_expected_os OS_OPENBSD)
  elseif(CMAKE_SYSTEM_NAME STREQUAL "NetBSD")
    set(libunwindtrail_expected_os OS_NETBSD)
  elseif(CMAKE_SYSTEM_NAME STREQUAL "DragonFly")
    set(libunwindtrail_expected_os OS_DRAGONFLY)
  elseif(CMAKE_SYSTEM_NAME STREQUAL "Android")
    set(libunwindtrail_expected_os OS_ANDROID)
  else()
    set(libunwindtrail_expected_os UNSUPPORTED_OS)
  endif()
  if(CMAKE_C_COMPILER_ID MATCHES "^(Clang|AppleClang|IntelLLVM)$")
    set(libunwindtrail_expected_compiler COMPILER_CLANG)
  elseif(CMAKE_C_COMPILER_ID STREQUAL "GNU")
    set(libunwindtrail_expected_compiler COMPILER_GCC)
  elseif(CMAKE_C_COMPILER_ID STREQUAL "MSVC")
    set(libunwindtrail_expected_compiler COMPILER_MSVC)
  else()
    set(libunwindtrail_expected_compiler UNSUPPORTED_COMPILER)
  endif()
  if(MINGW)
    set(libunwindtrail_expected_abi ABI_MINGW)
  elseif(WIN32)
    set(libunwindtrail_expected_abi ABI_MSVC)
  else()
    set(libunwindtrail_expected_abi ABI_NONE)
  endif()
  libunwindtrail_add_unit_test(libunwindtrail/details/platform_config.test.c)
  target_compile_definitions(libunwindtrail.details.platform_config.test PRIVATE
    LIBUNWINDTRAIL_TEST_EXPECTED_OS=${libunwindtrail_expected_os}
    LIBUNWINDTRAIL_TEST_EXPECTED_COMPILER=${libunwindtrail_expected_compiler}
    LIBUNWINDTRAIL_TEST_EXPECTED_ABI=${libunwindtrail_expected_abi})
endif()
if(libunwindtrail_unit_tests AND NOT MSVC)
  set(libunwindtrail_compile_check ${CMAKE_COMMAND}
    -DCOMPILER=${CMAKE_C_COMPILER} -DINCLUDE_DIR=${PROJECT_SOURCE_DIR})
  set(libunwindtrail_compile_check_script -P ${PROJECT_SOURCE_DIR}/cmake/libunwindtrail-expect-compile-error.cmake)

  # What is tested: a flag name that does not exist, read in #if.
  # Success criteria: platform_config.test.c with the flag OS_LINUXX does
  #   not compile, and the diagnostic is the preprocessor's (GCC: "missing
  #   binary operator", Clang: the undefined LIBUNWINDTRAIL_FLAG_OS_LINUXX).
  # Why it matters: with #ifdef or a flag defined as 0 or 1, a mistyped name
  #   is false and the code silently takes the other branch (PLAT-5).
  add_test(NAME libunwindtrail.details.platform_config.unknown-flag
    COMMAND ${libunwindtrail_compile_check}
      "-DOPTIONS=-DLIBUNWINDTRAIL_TEST_EXPECTED_OS=OS_LINUXX -DLIBUNWINDTRAIL_TEST_EXPECTED_COMPILER=${libunwindtrail_expected_compiler} -DLIBUNWINDTRAIL_TEST_EXPECTED_ABI=${libunwindtrail_expected_abi}"
      -DSOURCE=${PROJECT_SOURCE_DIR}/libunwindtrail/details/platform_config.test.c
      "-DEXPECTED=missing binary operator|LIBUNWINDTRAIL_FLAG_OS_LINUXX"
      ${libunwindtrail_compile_check_script})

  # What is tested: a file that reads a flag without including the header.
  # Success criteria: platform_config_not_included.c does not compile, and
  #   the diagnostic is the preprocessor's (GCC: "missing binary operator",
  #   Clang: the undefined LIBUNWINDTRAIL_IS).
  # Why it matters: a forgotten include would otherwise make every flag false
  #   in that file, the mistake -Wundef catches only where whoever builds
  #   switches it on (PLAT-5).
  add_test(NAME libunwindtrail.details.platform_config.not-included
    COMMAND ${libunwindtrail_compile_check}
      -DSOURCE=${PROJECT_SOURCE_DIR}/libunwindtrail/details/platform_config_not_included.c
      "-DEXPECTED=missing binary operator|LIBUNWINDTRAIL_IS"
      ${libunwindtrail_compile_check_script})

  # What is tested: the header on a target it does not know, simulated by
  #   removing the macros it recognizes an operating system by (__linux__,
  #   __APPLE__, __FreeBSD__, __OpenBSD__, __NetBSD__, __DragonFly__,
  #   _WIN32), so that the test holds on each of them.
  # Success criteria: platform_config.test.c does not compile, with the
  #   header's own message "unsupported operating system".
  # Why it matters: a target the header does not know must stop the build,
  #   not leave every operating system flag undefined or false (PLAT-4).
  add_test(NAME libunwindtrail.details.platform_config.unsupported-os
    COMMAND ${libunwindtrail_compile_check}
      "-DOPTIONS=-U__linux__ -U__APPLE__ -U__FreeBSD__ -U__OpenBSD__ -U__NetBSD__ -U__DragonFly__ -U_WIN32 -DLIBUNWINDTRAIL_TEST_EXPECTED_OS=${libunwindtrail_expected_os} -DLIBUNWINDTRAIL_TEST_EXPECTED_COMPILER=${libunwindtrail_expected_compiler} -DLIBUNWINDTRAIL_TEST_EXPECTED_ABI=${libunwindtrail_expected_abi}"
      -DSOURCE=${PROJECT_SOURCE_DIR}/libunwindtrail/details/platform_config.test.c
      "-DEXPECTED=unsupported operating system"
      ${libunwindtrail_compile_check_script})
endif()
if(libunwindtrail_unit_tests AND NOT MSVC AND CMAKE_C_COMPILER_ID MATCHES "^(Clang|AppleClang)$")
  # What is tested: the header compiled for every operating system and
  #   processor it knows, and for some it does not, with Clang's --target
  #   (cmake/libunwindtrail-check-targets.cmake).
  # Success criteria: each known target compiles with the flags of its
  #   operating system, compiler and ABI, checked by a static_assert; the
  #   others stop with the header's error. The script lists both.
  # Why it matters: a pull request builds natively on a few of the targets
  #   only; this check names all of them, from the macros Clang predefines
  #   for them (PLAT-6).
  add_test(NAME libunwindtrail.details.platform_config.targets
    COMMAND ${CMAKE_COMMAND}
      -DCOMPILER=${CMAKE_C_COMPILER} -DINCLUDE_DIR=${PROJECT_SOURCE_DIR}
      -DSOURCE=${PROJECT_SOURCE_DIR}/libunwindtrail/details/platform_config.test.c
      -P ${PROJECT_SOURCE_DIR}/cmake/libunwindtrail-check-targets.cmake)
endif()

# --- API reference ----------------------------------------------------------------
if(LIBUNWINDTRAIL_BUILD_API_DOCS)
  include(cmake/libunwindtrail-api-docs.cmake)
endif()

# --- Installation and package export -------------------------------------------
install(TARGETS libunwindtrail libunwindtrail-itanium EXPORT libunwindtrail-targets
  FILE_SET HEADERS
  FILE_SET generated
  FILE_SET compat DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/libunwindtrail/compat)
install(EXPORT libunwindtrail-targets
  NAMESPACE   unwindtrail::
  DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/libunwindtrail)
configure_package_config_file(cmake/libunwindtrail-config.cmake.in
  ${PROJECT_BINARY_DIR}/libunwindtrail-config.cmake
  INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/libunwindtrail)
write_basic_package_version_file(${PROJECT_BINARY_DIR}/libunwindtrail-config-version.cmake
  COMPATIBILITY ${libunwindtrail_compatibility})
install(FILES
    ${PROJECT_BINARY_DIR}/libunwindtrail-config.cmake
    ${PROJECT_BINARY_DIR}/libunwindtrail-config-version.cmake
  DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/libunwindtrail)
install(FILES LICENSE
  DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/libunwindtrail)

# --- Functional tests -------------------------------------------------------------
if(BUILD_TESTING AND LIBUNWINDTRAIL_BUILD_TESTS)
  if(NOT libunwindtrail_unit_tests)
    message(STATUS "libunwindtrail: shared build, unit tests skipped (functional tests still run)")
  endif()
  add_subdirectory(tests)
endif()
