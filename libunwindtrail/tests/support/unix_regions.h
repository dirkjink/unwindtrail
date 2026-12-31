// SPDX-FileCopyrightText: 2026 unwindtrail contributors
//
// SPDX-License-Identifier: MIT

#pragma once

#include <libunwindtrail/details/platform_config.h>
#include <libunwindtrail/libunwindtrail.h>

#include <support/check.h>

#include <dlfcn.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* Function-pointer representation on the targeted Unix x86-64/AArch64
 * ABIs permits address inspection. memcpy avoids a non-ISO cast. */
static inline uintptr_t test_function_address(const void *storage,
                                              size_t size) {
  uintptr_t result = 0;
  CHECK(size == sizeof result);
  memcpy(&result, storage, size);
  return result;
}
#define TEST_FUNCTION_ADDRESS(type, fn) \
  test_function_address((const void *)&(type){fn}, sizeof(type))

/* Gives the start of the function at pc. On macOS only dladdr() does: a code
 * region of the unwind data can cover several functions there. */
static inline uintptr_t test_region(uintptr_t pc) {
#if !LIBUNWINDTRAIL_IS(OS_MACOS)
  if (unwindtrail_get_capabilities() & UNWINDTRAIL_CAP_FIND_ENCLOSING) {
    void *start = unwindtrail_find_enclosing_function((void *)pc);
    if (start) {
      return (uintptr_t)start;
    }
  }
#endif
  Dl_info info = {0};
  return dladdr((void *)pc, &info) && info.dli_saddr ? (uintptr_t)info.dli_saddr
                                                     : 0;
}
