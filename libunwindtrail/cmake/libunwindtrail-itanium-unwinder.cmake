# SPDX-FileCopyrightText: 2026 unwindtrail contributors
#
# SPDX-License-Identifier: MIT

# Probe declarations AND actual executable links; never use the project's
# opt-in adapter while compiling the native backend.
include(CheckCSourceCompiles)
include(CheckCCompilerFlag)
include(CheckCSourceRuns)
include(CMakePushCheckState)

set(LIBUNWINDTRAIL_ITANIUM_LIBRARIES "AUTO" CACHE STRING
    "Native unwind link libraries: AUTO, DEFAULT (compiler driver), or explicit semicolon-separated list")

set(LIBUNWINDTRAIL_FIND_PC_MODE "AUTO" CACHE STRING
    "Function lookup: AUTO calibrates for the native unwinder; EXACT, RETURN_ADDRESS, or DISABLED")
set_property(CACHE LIBUNWINDTRAIL_FIND_PC_MODE PROPERTY STRINGS AUTO EXACT RETURN_ADDRESS DISABLED)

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

    # GCC's _Unwind_FindEnclosingFunction treats its input as a return
    # address (pc-1); other implementations can use exact addresses.
    # Calibrate with the selected runtime, not a compiler-brand assumption.
    # Cross builds cannot run this test unless an emulator is configured.
    set(LIBUNWINDTRAIL_FIND_PC_BIAS 0)
    if(LIBUNWINDTRAIL_HAVE_FIND_ENCLOSING)
        if(LIBUNWINDTRAIL_FIND_PC_MODE STREQUAL "AUTO")
            if(CMAKE_CROSSCOMPILING AND NOT CMAKE_CROSSCOMPILING_EMULATOR)
                set(LIBUNWINDTRAIL_HAVE_FIND_ENCLOSING OFF)
                message(STATUS "Function lookup disabled for uncalibrated cross build; set LIBUNWINDTRAIL_FIND_PC_MODE if it is known how the unwinder looks up addresses")
            else()
                set(calibration_source "
                    #include <unwind.h>
                    #include <stdint.h>
                    #include <string.h>
                    __attribute__((noinline)) static int target(int x) {
                        volatile int y = x;
                        return y + 1;
                    }
                    int main(void) {
                        int (*p)(int) = target;
                        uintptr_t pc = 0;
                        _Static_assert(sizeof pc == sizeof p, \"function pointer width\");
                        memcpy(&pc, &p, sizeof pc);
                        return (uintptr_t)_Unwind_FindEnclosingFunction((void *)(pc + BIAS)) == pc
                            && target(1) == 2 ? 0 : 1;
                    }")
                foreach(bias 0 1)
                    set(CMAKE_REQUIRED_DEFINITIONS "-DBIAS=${bias}")
                    set(run_probe "LIBUNWINDTRAIL_FIND_BIAS_${bias}_${fingerprint}")
                    check_c_source_runs("${calibration_source}" "${run_probe}")
                    if(${run_probe})
                        set(LIBUNWINDTRAIL_FIND_PC_BIAS ${bias})
                        break()
                    endif()
                    if(bias EQUAL 1)
                        set(LIBUNWINDTRAIL_HAVE_FIND_ENCLOSING OFF)
                        message(WARNING "Cannot calibrate exact native function lookup; disabling optional lookup capability.")
                    endif()
                endforeach()
            endif()
        elseif(LIBUNWINDTRAIL_FIND_PC_MODE STREQUAL "RETURN_ADDRESS")
            set(LIBUNWINDTRAIL_FIND_PC_BIAS 1)
        elseif(LIBUNWINDTRAIL_FIND_PC_MODE STREQUAL "DISABLED")
            set(LIBUNWINDTRAIL_HAVE_FIND_ENCLOSING OFF)
        elseif(NOT LIBUNWINDTRAIL_FIND_PC_MODE STREQUAL "EXACT")
            message(FATAL_ERROR "Invalid LIBUNWINDTRAIL_FIND_PC_MODE")
        endif()
    elseif(NOT LIBUNWINDTRAIL_FIND_PC_MODE MATCHES "^(AUTO|DISABLED)$")
        message(FATAL_ERROR "Selected native runtime has no _Unwind_FindEnclosingFunction")
    endif()
    foreach(feature IP_INFO CFA REGION_START LSDA FIND_ENCLOSING)
        set(LIBUNWINDTRAIL_HAVE_${feature} "${LIBUNWINDTRAIL_HAVE_${feature}}" PARENT_SCOPE)
    endforeach()
    set(LIBUNWINDTRAIL_FIND_PC_BIAS "${LIBUNWINDTRAIL_FIND_PC_BIAS}" PARENT_SCOPE)
    cmake_pop_check_state()
    set(libunwindtrail_link_libraries "${selected}" PARENT_SCOPE)
    message(STATUS "libunwindtrail native unwind link selection: ${selected_key} [${selected}]")
endfunction()
