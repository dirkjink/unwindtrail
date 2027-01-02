// SPDX-FileCopyrightText: 2026 unwindtrail contributors
//
// SPDX-License-Identifier: MIT

#pragma once

// What the tests of the backend itanium/ ask the system: which function and
// which module an address belongs to, and several threads at once.

#include <libunwindtrail/details/platform_config.h>
#include <libunwindtrail/libunwindtrail.h>

#include <support/check.h>
#include <support/meeting.h>

#include <stddef.h>
#include <stdint.h>
#include <string.h>
#if LIBUNWINDTRAIL_IS(OS_WINDOWS)
#  include <windows.h>
#else
#  include <dlfcn.h>
#  include <pthread.h>
#endif

// Function-pointer representation on the targeted ABIs
// permits address inspection. memcpy avoids a non-ISO cast.
static inline uintptr_t test_function_address(const void *storage,
                                              size_t size) {
  uintptr_t result = 0;
  CHECK(size == sizeof result);
  memcpy(&result, storage, size);
  return result;
}
#define TEST_FUNCTION_ADDRESS(type, fn) \
  test_function_address((const void *)&(type){fn}, sizeof(type))

// The start of the function at pc, from the system and not from the library:
// the symbol, or on Windows the entry in the table of functions.
static inline uintptr_t test_system_function(uintptr_t pc) {
#if LIBUNWINDTRAIL_IS(OS_WINDOWS)
  DWORD64 base = 0;
  const RUNTIME_FUNCTION *entry = RtlLookupFunctionEntry(pc, &base, nullptr);
  return entry ? (uintptr_t)(base + entry->BeginAddress) : 0;
#else
  Dl_info info = {0};
  return dladdr((void *)pc, &info) ? (uintptr_t)info.dli_saddr : 0;
#endif
}

// The start of the function at pc. On macOS only the symbol tells it: a code
// region of the unwind data can cover several functions there.
static inline uintptr_t test_region(uintptr_t pc) {
#if !LIBUNWINDTRAIL_IS(OS_MACOS)
  if (unwindtrail_get_capabilities() & UNWINDTRAIL_CAP_FIND_ENCLOSING) {
    void *start = unwindtrail_find_enclosing_function((void *)pc);
    if (start) {
      return (uintptr_t)start;
    }
  }
#endif
  return test_system_function(pc);
}

// The base address of the program or library that contains pc; 0 if none.
static inline uintptr_t test_module(uintptr_t pc) {
#if LIBUNWINDTRAIL_IS(OS_WINDOWS)
  HMODULE module = nullptr;
  return GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                                GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                            (LPCWSTR)pc, &module)
             ? (uintptr_t)module
             : 0;
#else
  Dl_info info = {0};
  return dladdr((void *)pc, &info) ? (uintptr_t)info.dli_fbase : 0;
#endif
}

#if LIBUNWINDTRAIL_IS(OS_WINDOWS)
typedef DWORD test_thread_result;
#  define TEST_THREAD_CALL WINAPI
#else
typedef void *test_thread_result;
#  define TEST_THREAD_CALL
#endif
typedef test_thread_result(TEST_THREAD_CALL *test_thread_fn)(void *);

// Runs the function in TEST_THREADS threads at once, each with a test_worker,
// and waits for them.
static inline void test_run_threads(test_thread_fn function) {
  test_meeting meeting = TEST_MEETING_INIT;
  test_worker workers[TEST_THREADS];
  for (unsigned i = 0; i < TEST_THREADS; ++i) {
    workers[i] = (test_worker){.number = i, .meeting = &meeting};
  }
#if LIBUNWINDTRAIL_IS(OS_WINDOWS)
  HANDLE threads[TEST_THREADS];
  for (size_t i = 0; i < TEST_THREADS; ++i) {
    threads[i] = CreateThread(nullptr, 0, function, &workers[i], 0, nullptr);
    CHECK(threads[i] != nullptr);
  }
  CHECK(WaitForMultipleObjects(TEST_THREADS, threads, TRUE, INFINITE) ==
        WAIT_OBJECT_0);
  for (size_t i = 0; i < TEST_THREADS; ++i) {
    CHECK(CloseHandle(threads[i]));
  }
#else
  // glibc defines pthread_t in a header that programs must not include.
  // NOLINTNEXTLINE(misc-include-cleaner)
  pthread_t threads[TEST_THREADS];
  for (size_t i = 0; i < TEST_THREADS; ++i) {
    CHECK(pthread_create(&threads[i], nullptr, function, &workers[i]) == 0);
  }
  for (size_t i = 0; i < TEST_THREADS; ++i) {
    CHECK(pthread_join(threads[i], nullptr) == 0);
  }
#endif
}
