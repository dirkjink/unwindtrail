# SPDX-License-Identifier: MIT
# Test-only vendored source files, byte-identical to the pinned upstream
# commit. The BSD-3-Clause license is in upstream/LICENSE.
set(upstream "${CMAKE_CURRENT_SOURCE_DIR}/upstream")
set(upstream_sources
    "${upstream}/libstacktrail/simple.c"
    "${upstream}/libstacktrail/stacktrail.c")
set(fixture_headers "${CMAKE_CURRENT_SOURCE_DIR}/include" "${upstream}")
set(root "${CMAKE_CURRENT_SOURCE_DIR}/../..")

# Compile the unchanged consumer source against a test-only deterministic
# backend, production core and actual source-compatibility header.
foreach(mode llvm_ipinfo llvm_ip gcc_ipinfo gcc_ip)
    add_executable(test_stacktrail_${mode}
        ${upstream_sources} stubs.c test_contract.c "${root}/src/walk.c")
    target_include_directories(test_stacktrail_${mode} PRIVATE
        ${fixture_headers} "${root}/include" "${root}/src" "${root}/tests")
    if(WIN32)
        target_include_directories(test_stacktrail_${mode} PRIVATE "${root}/compat/include")
    else()
        target_include_directories(test_stacktrail_${mode} PRIVATE portable_include)
    endif()
    target_compile_definitions(test_stacktrail_${mode} PRIVATE UNWINDTRAIL_STATIC)
    if(mode MATCHES "^gcc")
        target_compile_definitions(test_stacktrail_${mode} PRIVATE UNWINDTRAIL_COMPAT_GCC_SEH)
    endif()
    if(mode MATCHES "ipinfo$")
        target_compile_definitions(test_stacktrail_${mode} PRIVATE UT_TEST_GETIPINFO)
    endif()
    unwindtrail_c23(test_stacktrail_${mode})
    foreach(case simple ip full)
        add_test(NAME stacktrail.contract.${mode}.${case}
                 COMMAND test_stacktrail_${mode} ${case})
    endforeach()
endforeach()

# The optional upstream CMake discovery patch has its own regressions.
# Stacktrail itself requires 3.28+, whereas this standalone project still
# supports CMake 3.25+; only these upstream-specific checks need 3.28.
if(CMAKE_VERSION VERSION_GREATER_EQUAL 3.28)
    add_test(NAME stacktrail.discovery.selection COMMAND "${CMAKE_COMMAND}"
        "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/discovery"
        "-DDESTINATION=${CMAKE_CURRENT_BINARY_DIR}/selection"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/discovery/selection.cmake")

    if(UNWINDTRAIL_PORTABLE_TESTS_ONLY AND NOT WIN32)
        add_library(ut_discovery_mock_backend STATIC
            discovery/probe_backend.c "${root}/src/walk.c")
        target_include_directories(ut_discovery_mock_backend PRIVATE "${root}/include")
        target_compile_definitions(ut_discovery_mock_backend PRIVATE UNWINDTRAIL_STATIC)
        unwindtrail_c23(ut_discovery_mock_backend)
        add_test(NAME stacktrail.discovery.link COMMAND "${CMAKE_COMMAND}"
            -S "${CMAKE_CURRENT_SOURCE_DIR}/discovery"
            -B "${CMAKE_CURRENT_BINARY_DIR}/discovery-host"
            -G "${CMAKE_GENERATOR}"
            "-DCMAKE_C_COMPILER=${CMAKE_C_COMPILER}"
            "-DCMAKE_C_FLAGS=${CMAKE_C_FLAGS}"
            "-DCMAKE_BUILD_TYPE=${CMAKE_BUILD_TYPE}"
            "-DUNWINDTRAIL_FIXTURE_LIBRARY=$<TARGET_FILE:ut_discovery_mock_backend>"
            "-DUNWINDTRAIL_FIXTURE_ROOT=${root}")
    endif()
endif()

if(UNWINDTRAIL_PORTABLE_TESTS_ONLY)
    return()
endif()

# Repeat the consumer calls with the real native backend and both source
# modes. Both use IPInfo; fallback is tested deterministically above.
foreach(mode llvm gcc)
    add_executable(test_stacktrail_native_${mode}
        ${upstream_sources} stubs.c test_native_contract.c)
    target_include_directories(test_stacktrail_native_${mode} PRIVATE
        ${fixture_headers} "${root}/tests")
    target_link_libraries(test_stacktrail_native_${mode} PRIVATE unwindtrail::itanium)
    target_compile_definitions(test_stacktrail_native_${mode} PRIVATE UT_TEST_GETIPINFO)
    if(WIN32)
        target_compile_definitions(test_stacktrail_native_${mode} PRIVATE
            WIN32_LEAN_AND_MEAN NOMINMAX _WIN32_WINNT=0x0602)
    else()
        target_compile_definitions(test_stacktrail_native_${mode} PRIVATE
            ${unwindtrail_unix_test_definitions})
        target_link_libraries(test_stacktrail_native_${mode} PRIVATE ${CMAKE_DL_LIBS})
        set_target_properties(test_stacktrail_native_${mode} PROPERTIES ENABLE_EXPORTS TRUE)
    endif()
    if(mode STREQUAL "gcc")
        target_compile_definitions(test_stacktrail_native_${mode} PRIVATE UNWINDTRAIL_COMPAT_GCC_SEH)
    endif()
    set_target_properties(test_stacktrail_native_${mode} PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
    unwindtrail_c23(test_stacktrail_native_${mode})
    foreach(case simple full)
        add_test(NAME stacktrail.native.${mode}.${case}
                 COMMAND test_stacktrail_native_${mode} ${case})
        set_tests_properties(stacktrail.native.${mode}.${case} PROPERTIES TIMEOUT 20)
    endforeach()
endforeach()
