# SPDX-FileCopyrightText: 2026 unwindtrail contributors
#
# SPDX-License-Identifier: MIT

# Probe declarations AND actual executable links; never use the project's
# opt-in adapter while compiling the native backend.
include(CheckCSourceCompiles)
include(CheckCCompilerFlag)
include(CMakePushCheckState)

set(LIBUNWINDTRAIL_ITANIUM_LIBRARIES "AUTO" CACHE STRING
    "Native unwind link libraries: AUTO, DEFAULT (compiler driver), or explicit semicolon-separated list")

function(libunwindtrail_find_itanium_unwinder)
    cmake_push_check_state(RESET)
    set(CMAKE_TRY_COMPILE_TARGET_TYPE EXECUTABLE)
    # Probe in the same language dialect as the production Unix target: CMake
    # passes these variables on to the checks, and CMAKE_C_EXTENSIONS as the
    # build sets it. As an option among the flags, the standard would lose
    # against the one that CMake adds after it for CMAKE_C_STANDARD.
    set(CMAKE_C_STANDARD 23)
    set(CMAKE_C_STANDARD_REQUIRED ON)
    # A missing declaration must not quietly pass an executable link check. No
    # other warning may decide: the flags of the build can cause some that say
    # nothing about the unwinder, such as Clang's for an unused -static-libgcc.
    set(CMAKE_REQUIRED_FLAGS "-Wno-error -Werror=implicit-function-declaration ${libunwindtrail_unwind_table_flag}")
    if(LIBUNWINDTRAIL_ITANIUM_LIBRARIES STREQUAL "AUTO")
        set(keys driver gcc_s unwind cxxabi cxxabi_pthread)
    elseif(LIBUNWINDTRAIL_ITANIUM_LIBRARIES STREQUAL "DEFAULT")
        set(keys driver)
    else()
        set(keys custom)
    endif()
    set(libs_driver "")
    set(libs_gcc_s gcc_s)
    set(libs_unwind unwind)
    set(libs_cxxabi c++abi)
    set(libs_cxxabi_pthread c++abi pthread)
    set(libs_custom "${LIBUNWINDTRAIL_ITANIUM_LIBRARIES}")
    set(found OFF)
    foreach(key IN LISTS keys)
        set(CMAKE_REQUIRED_LIBRARIES "${libs_${key}}")
        # Give each runtime/link line its own probe cache entries. Hash
        # everything that can select another unwinder, so that a change in an
        # existing build tree does not reuse the results of the old one.
        string(SHA256 fingerprint "C23-v4|${CMAKE_C_EXTENSIONS}|${libunwindtrail_unwind_table_flag}|${CMAKE_C_COMPILER}|${CMAKE_C_COMPILER_VERSION}|${CMAKE_C_FLAGS}|${CMAKE_REQUIRED_LIBRARIES}|${CMAKE_OSX_ARCHITECTURES}|${CMAKE_OSX_DEPLOYMENT_TARGET}|${CMAKE_SYSROOT}|${CMAKE_EXE_LINKER_FLAGS}|${CMAKE_C_STANDARD_LIBRARIES}|${CMAKE_C_COMPILER_TARGET}|${CMAKE_C_COMPILER_EXTERNAL_TOOLCHAIN}")
        string(SUBSTRING "${fingerprint}" 0 16 fingerprint)
        set(probe "LIBUNWINDTRAIL_LINK_${key}_${fingerprint}")
        check_c_source_compiles("
            #include <unwind.h>
            static _Unwind_Reason_Code trace(struct _Unwind_Context *c, void *p) {
                (void)p;
                return _Unwind_GetIP(c) ? _URC_NO_REASON : _URC_END_OF_STACK;
            }
            int main(void) { return _Unwind_Backtrace(trace, 0) == _URC_END_OF_STACK ? 0 : 1; }
        " "${probe}")
        if(${probe})
            set(found ON)
            set(selected "${CMAKE_REQUIRED_LIBRARIES}")
            set(selected_key "${key}")
            break()
        endif()
    endforeach()
    if(NOT found)
        message(FATAL_ERROR "No native <unwind.h> + _Unwind_Backtrace/_Unwind_GetIP executable link succeeded. Install the system compiler's unwind development/runtime package or set LIBUNWINDTRAIL_ITANIUM_LIBRARIES explicitly. The messages of the compiler are in CMakeFiles/CMakeConfigureLog.yaml of the build tree.")
    endif()

    # Each expression is checked using the selected runtime, not a
    # different library that happens to offer additional symbols.
    set(expr_IP_INFO "_Unwind_GetIPInfo(c, &before)")
    set(expr_CFA "_Unwind_GetCFA(c)")
    set(expr_REGION_START "_Unwind_GetRegionStart(c)")
    set(expr_LSDA "_Unwind_GetLanguageSpecificData(c)")
    set(expr_FIND_ENCLOSING "_Unwind_FindEnclosingFunction((void *)c)")
    foreach(feature IP_INFO CFA REGION_START LSDA FIND_ENCLOSING)
        set(probe "LIBUNWINDTRAIL_HAVE_${feature}_${fingerprint}")
        check_c_source_compiles("
            #include <unwind.h>
            #include <stdint.h>
            int main(void) {
                struct _Unwind_Context *c = 0;
                int before = 0;
                (void)before;
                return (int)(uintptr_t)(${expr_${feature}});
            }
        " "${probe}")
        set(LIBUNWINDTRAIL_HAVE_${feature} "${${probe}}")
    endforeach()

    # GCC for MinGW has the function, but during a backtrace it answers for the
    # frame before the current one. No data is better than that of another
    # function. (The region has the same flaw; backtrace.c asks Windows.)
    if(MINGW)
        set(LIBUNWINDTRAIL_HAVE_LSDA OFF)
    endif()

    foreach(feature IP_INFO CFA REGION_START LSDA FIND_ENCLOSING)
        set(LIBUNWINDTRAIL_HAVE_${feature} "${LIBUNWINDTRAIL_HAVE_${feature}}" PARENT_SCOPE)
    endforeach()
    cmake_pop_check_state()
    set(libunwindtrail_link_libraries "${selected}" PARENT_SCOPE)
    message(STATUS "libunwindtrail native unwind link selection: ${selected_key} [${selected}]")
endfunction()
