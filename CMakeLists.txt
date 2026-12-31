cmake_minimum_required(VERSION 3.25)
project(unwindtrail VERSION 0.3.0 LANGUAGES C)

include(CTest)
include(GNUInstallDirs)
option(UNWINDTRAIL_PORTABLE_TESTS_ONLY "Build only platform-independent unit tests" OFF)
option(UNWINDTRAIL_BUILD_EXAMPLES "Build the native example" ON)
option(UNWINDTRAIL_WARNINGS_AS_ERRORS "Treat project warnings as errors" ON)
option(UNWINDTRAIL_UNIX_DISABLE_OPTIONAL "Disable optional Unix queries (minimal-provider regression mode)" OFF)
option(UNWINDTRAIL_REQUIRE_IP_INFO "Fail Unix configure if native _Unwind_GetIPInfo is unavailable" OFF)
include(CheckCCompilerFlag)
include(CheckCSourceCompiles)

# MSVC 17.14 does not claim complete ISO C23 conformance. Explicitly select
# its latest C dialect rather than silently decaying to /std:c17.
function(unwindtrail_c23 target)
    if(CMAKE_C_COMPILER_ID STREQUAL "MSVC")
        target_compile_options(${target} PRIVATE /std:clatest /W4)
        if(UNWINDTRAIL_WARNINGS_AS_ERRORS)
            target_compile_options(${target} PRIVATE /WX)
        endif()
    else()
        set_target_properties(${target} PROPERTIES
            C_STANDARD 23 C_STANDARD_REQUIRED YES C_EXTENSIONS NO)
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
        if(unwindtrail_unwind_table_flag)
            target_compile_options(${target} PRIVATE ${unwindtrail_unwind_table_flag})
        endif()
        if(UNWINDTRAIL_WARNINGS_AS_ERRORS)
            target_compile_options(${target} PRIVATE -Werror)
        endif()
    endif()
endfunction()

if(UNWINDTRAIL_PORTABLE_TESTS_ONLY)
    if(NOT BUILD_TESTING)
        message(FATAL_ERROR "Portable-tests-only mode requires BUILD_TESTING=ON")
    endif()
else()
    if(WIN32)
        if(NOT CMAKE_C_COMPILER_ID STREQUAL "MSVC" OR MSVC_VERSION LESS 1944)
            message(FATAL_ERROR "Native Windows requires MSVC 19.44+ (VS 2022 17.14+) and x64.")
        endif()
        check_c_compiler_flag("/std:clatest" UNWINDTRAIL_HAS_CLATEST)
        if(NOT UNWINDTRAIL_HAS_CLATEST)
            message(FATAL_ERROR "The C compiler must support /std:clatest.")
        endif()
        check_c_source_compiles("
            #if !defined(_M_X64) || defined(_M_ARM64EC)
            #error Native x64 only
            #endif
            int main(void) { return 0; }" UNWINDTRAIL_IS_NATIVE_X64)
        if(NOT UNWINDTRAIL_IS_NATIVE_X64)
            message(FATAL_ERROR "The Windows backend supports native x64 only.")
        endif()
        set(backend_source src/win_x64.c)
        set(backend_libraries kernel32)
    elseif(CMAKE_SYSTEM_NAME MATCHES "^(Linux|Darwin|FreeBSD|OpenBSD)$")
        if(NOT CMAKE_C_COMPILER_ID MATCHES "^(GNU|Clang|AppleClang)$")
            message(FATAL_ERROR "Unix backend requires GCC or Clang with a native unwind runtime.")
        endif()
        # The native runtime is responsible for other registers/architectures.
        # The documented initial targets are x86-64 and AArch64 (LP64).
        check_c_source_compiles("
            #if !(defined(__x86_64__) || defined(__aarch64__) || defined(__arm64__))
            #error Unix backend targets x86-64 and AArch64
            #endif
            #include <stdint.h>
            _Static_assert(sizeof(uintptr_t) == 8, \"64-bit pointers required\");
            int main(void) { return 0; }" UNWINDTRAIL_UNIX_ARCH)
        if(NOT UNWINDTRAIL_UNIX_ARCH)
            message(FATAL_ERROR "Unix backend requires x86-64 or AArch64, with 64-bit pointers.")
        endif()
        check_c_compiler_flag("-fasynchronous-unwind-tables" UNWINDTRAIL_HAS_ASYNC_UNWIND_TABLES)
        if(UNWINDTRAIL_HAS_ASYNC_UNWIND_TABLES)
            set(unwindtrail_unwind_table_flag -fasynchronous-unwind-tables)
        else()
            check_c_compiler_flag("-funwind-tables" UNWINDTRAIL_HAS_UNWIND_TABLES)
            if(NOT UNWINDTRAIL_HAS_UNWIND_TABLES)
                message(FATAL_ERROR "The compiler must generate unwind tables.")
            endif()
            set(unwindtrail_unwind_table_flag -funwind-tables)
        endif()
        include(cmake/CheckUnixUnwinder.cmake)
        unwindtrail_find_unix_unwinder()
        if(UNWINDTRAIL_UNIX_DISABLE_OPTIONAL)
            foreach(feature IP_INFO CFA REGION_START LSDA FIND_ENCLOSING)
                set(UNWINDTRAIL_HAVE_${feature} OFF)
            endforeach()
        endif()
        if(NOT UNWINDTRAIL_HAVE_IP_INFO)
            if(UNWINDTRAIL_REQUIRE_IP_INFO)
                message(FATAL_ERROR "Selected native unwinder has no _Unwind_GetIPInfo.")
            endif()
            if(UNWINDTRAIL_UNIX_DISABLE_OPTIONAL)
                message(STATUS "Optional Unix metadata queries intentionally disabled.")
            else()
                message(WARNING "Native runtime has no _Unwind_GetIPInfo; interrupted PC detection is unavailable.")
            endif()
        endif()
        configure_file(cmake/unix_features.h.in "${CMAKE_CURRENT_BINARY_DIR}/generated/unix_features.h")
        if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
            set(unwindtrail_unix_test_definitions _GNU_SOURCE)
        elseif(CMAKE_SYSTEM_NAME STREQUAL "Darwin")
            set(unwindtrail_unix_test_definitions _DARWIN_C_SOURCE)
        elseif(CMAKE_SYSTEM_NAME STREQUAL "OpenBSD")
            set(unwindtrail_unix_test_definitions _BSD_SOURCE)
        else()
            set(unwindtrail_unix_test_definitions "")
        endif()
        set(backend_source src/unix_unwind.c)
        set(backend_libraries "${unwindtrail_unix_link_libraries}")
    else()
        message(FATAL_ERROR "Unsupported operating system: ${CMAKE_SYSTEM_NAME}.")
    endif()

    add_library(unwindtrail src/walk.c ${backend_source})
    add_library(unwindtrail::unwindtrail ALIAS unwindtrail)
    set_target_properties(unwindtrail PROPERTIES VERSION ${PROJECT_VERSION}
        SOVERSION "${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}"
        C_VISIBILITY_PRESET hidden
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
        ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")
    target_include_directories(unwindtrail PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)
    if(WIN32)
        target_compile_definitions(unwindtrail PRIVATE WIN32_LEAN_AND_MEAN
            NOMINMAX _WIN32_WINNT=0x0602)
    else()
        target_include_directories(unwindtrail PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated")
    endif()
    if(BUILD_SHARED_LIBS)
        target_compile_definitions(unwindtrail PRIVATE UNWINDTRAIL_BUILD_DLL)
    else()
        target_compile_definitions(unwindtrail PUBLIC UNWINDTRAIL_STATIC)
    endif()
    if(backend_libraries)
        target_link_libraries(unwindtrail PRIVATE ${backend_libraries})
    endif()
    unwindtrail_c23(unwindtrail)

    # Opt-in header-only source adapter: makes #include <unwind.h> resolve
    # to the read-only subset. The native backend never sees this header.
    add_library(unwindtrail_itanium INTERFACE)
    add_library(unwindtrail::itanium ALIAS unwindtrail_itanium)
    set_target_properties(unwindtrail_itanium PROPERTIES EXPORT_NAME itanium)
    target_link_libraries(unwindtrail_itanium INTERFACE unwindtrail)
    target_include_directories(unwindtrail_itanium INTERFACE
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/compat/include>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/unwindtrail/compat>)

    include(CMakePackageConfigHelpers)
    install(TARGETS unwindtrail unwindtrail_itanium EXPORT unwindtrailTargets
        RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
        ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
        LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR})
    install(DIRECTORY include/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
    install(FILES compat/include/unwind.h
        DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/unwindtrail/compat)
    set(package_dir "${CMAKE_INSTALL_LIBDIR}/cmake/unwindtrail")
    configure_package_config_file(cmake/unwindtrailConfig.cmake.in
        "${CMAKE_CURRENT_BINARY_DIR}/unwindtrailConfig.cmake"
        INSTALL_DESTINATION "${package_dir}")
    write_basic_package_version_file(
        "${CMAKE_CURRENT_BINARY_DIR}/unwindtrailConfigVersion.cmake"
        VERSION ${PROJECT_VERSION} COMPATIBILITY SameMinorVersion)
    install(EXPORT unwindtrailTargets NAMESPACE unwindtrail::
        DESTINATION "${package_dir}")
    install(FILES "${CMAKE_CURRENT_BINARY_DIR}/unwindtrailConfig.cmake"
        "${CMAKE_CURRENT_BINARY_DIR}/unwindtrailConfigVersion.cmake"
        DESTINATION "${package_dir}")
    install(FILES LICENSE README.md CHANGELOG.md
        DESTINATION ${CMAKE_INSTALL_DATADIR}/unwindtrail)
    install(FILES docs/ABI-AUDIT.md docs/DESIGN.md docs/VALIDATION.md
        docs/STACKTRAIL-INTEGRATION.md
        DESTINATION ${CMAKE_INSTALL_DATADIR}/unwindtrail/docs)
    install(FILES integration/stacktrail/stacktrail-unwindtrail-discovery.patch
        integration/stacktrail/README.md
        DESTINATION ${CMAKE_INSTALL_DATADIR}/unwindtrail/integration/stacktrail)
    install(FILES tests/stacktrail/upstream/LICENSE
        RENAME LICENSE-stacktrail
        DESTINATION ${CMAKE_INSTALL_DATADIR}/unwindtrail/integration/stacktrail)

    if(UNWINDTRAIL_BUILD_EXAMPLES)
        add_executable(unwindtrail_example examples/backtrace.c)
        target_link_libraries(unwindtrail_example PRIVATE unwindtrail::itanium)
        set_target_properties(unwindtrail_example PROPERTIES
            RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
        unwindtrail_c23(unwindtrail_example)
    endif()
endif()

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
