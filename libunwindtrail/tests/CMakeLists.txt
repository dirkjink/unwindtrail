# The portable walk core has no Windows dependency. Compile it directly so
# internal invariants are exercised even when the shipped library is a DLL.
add_executable(test_walk test_walk.c ../src/walk.c)
target_include_directories(test_walk PRIVATE ../include ../src)
target_compile_definitions(test_walk PRIVATE UNWINDTRAIL_STATIC)
unwindtrail_c23(test_walk)
foreach(case complete stop recursion bad_frames terminal_limits null_bounds accessors gcc_stop pc_range handler_data)
    add_test(NAME core.${case} COMMAND test_walk ${case})
endforeach()
add_executable(test_push test_push.c ../src/walk.c)
target_include_directories(test_push PRIVATE ../include ../src)
target_compile_definitions(test_push PRIVATE UNWINDTRAIL_STATIC)
unwindtrail_c23(test_push)
foreach(case sequence stops limit errors)
    add_test(NAME push.${case} COMMAND test_push ${case})
endforeach()

add_subdirectory(stacktrail)

if(UNWINDTRAIL_PORTABLE_TESTS_ONLY)
    return()
endif()

if(WIN32)
add_library(unwindtrail_test_fixture SHARED test_fixture.c)
set_target_properties(unwindtrail_test_fixture PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
unwindtrail_c23(unwindtrail_test_fixture)

add_executable(test_native test_native.c)
target_link_libraries(test_native PRIVATE unwindtrail::itanium unwindtrail_test_fixture)
target_compile_definitions(test_native PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX _WIN32_WINNT=0x0602)
set_target_properties(test_native PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
unwindtrail_c23(test_native)
foreach(case basic callbacks recursion threads dll reference reentrant callback_exception)
    add_test(NAME native.${case} COMMAND test_native ${case})
    set_tests_properties(native.${case} PROPERTIES TIMEOUT 20)
endforeach()

# White-box native step tests, including synthetic leaf state and guard faults.
# Do not export test hooks or force DLL consumers to link internal symbols.
add_executable(test_native_step test_native_step.c ../src/walk.c ../src/win_x64.c)
target_include_directories(test_native_step PRIVATE ../include ../src)
target_compile_definitions(test_native_step PRIVATE UNWINDTRAIL_STATIC WIN32_LEAN_AND_MEAN NOMINMAX _WIN32_WINNT=0x0602)
target_link_libraries(test_native_step PRIVATE kernel32)
unwindtrail_c23(test_native_step)
foreach(case leaf invalid_return unreadable end guard metadata boundary machine_frame unwind2_failure)
    add_test(NAME native_step.${case} COMMAND test_native_step ${case})
    set_tests_properties(native_step.${case} PROPERTIES TIMEOUT 10)
endforeach()

else()
    find_package(Threads REQUIRED)
    add_library(unwindtrail_test_unix_fixture SHARED test_unix_fixture.c)
    unwindtrail_c23(unwindtrail_test_unix_fixture)
    add_executable(test_unix test_unix.c)
    target_link_libraries(test_unix PRIVATE unwindtrail::unwindtrail
        unwindtrail_test_unix_fixture Threads::Threads ${CMAKE_DL_LIBS})
    set_target_properties(test_unix PROPERTIES ENABLE_EXPORTS TRUE)
    target_compile_definitions(test_unix PRIVATE ${unwindtrail_unix_test_definitions})
    unwindtrail_c23(test_unix)
    foreach(case basic callbacks recursion threads reentrant dso)
        add_test(NAME native.unix.${case} COMMAND test_unix ${case})
        set_tests_properties(native.unix.${case} PROPERTIES TIMEOUT 20)
    endforeach()
endif()

# A standalone executable using the shim illustrates the real link path.
if(TARGET unwindtrail_example)
    add_test(NAME native.example COMMAND unwindtrail_example)
endif()

# Compile and link the public ABI aliases independently in both modes.
foreach(mode llvm gcc)
    add_executable(test_compat_${mode} test_compat.c)
    target_link_libraries(test_compat_${mode} PRIVATE unwindtrail::itanium)
    set_target_properties(test_compat_${mode} PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
    if(mode STREQUAL "gcc")
        target_compile_definitions(test_compat_${mode} PRIVATE UNWINDTRAIL_COMPAT_GCC_SEH)
    endif()
    unwindtrail_c23(test_compat_${mode})
    add_test(NAME native.compat_${mode} COMMAND test_compat_${mode})
endforeach()
