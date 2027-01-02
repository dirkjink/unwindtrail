// SPDX-FileCopyrightText: 2026 unwindtrail contributors
//
// SPDX-License-Identifier: MIT

#pragma once

// A program that uses every function of the library, in what C99 and C++98
// have in common. driver.c and driver.cpp compile it in these languages.
// <unwind.h> is the one of unwindtrail::itanium.

// Programs may include this one to find out whether the target is supported.
#include <libunwindtrail/details/platform_config.h>
#include <libunwindtrail/libunwindtrail.h>
#include <libunwindtrail/version.h>

#include <support/check.h>

#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <unwind.h>

#ifdef __cplusplus
extern "C" {
#endif

static unwindtrail_reason_code consumer_frame(unwindtrail_context *frame,
                                              void *data) {
  unsigned *count = (unsigned *)data;
  int before = 0;
  uintptr_t value = 0;
  const uintptr_t ip = unwindtrail_get_ip(frame);
  ++*count;
  CHECK(ip != 0);
  CHECK(unwindtrail_get_ip_info(frame, &before) == ip);
  CHECK(unwindtrail_try_get_gr(frame, UNWINDTRAIL_X64_RIP, &value) ==
        (unwindtrail_get_gr(frame, UNWINDTRAIL_X64_RIP) != 0));
  CHECK(_Unwind_GetIP(frame) == ip);
  CHECK(_Unwind_GetIPInfo(frame, &before) == ip);
  CHECK(_Unwind_GetGR(frame, UNWINDTRAIL_X64_RIP) == value);
  CHECK(_Unwind_GetCFA(frame) == unwindtrail_get_cfa(frame));
  CHECK(_Unwind_GetRegionStart(frame) == unwindtrail_get_region_start(frame));
  CHECK((uintptr_t)_Unwind_GetLanguageSpecificData(frame) ==
        unwindtrail_get_language_specific_data(frame));
  return UNWINDTRAIL_NORMAL_STOP;
}

static void consumer_run(void) {
  unsigned count = 0;
  CHECK(unwindtrail_backtrace(consumer_frame, &count) ==
        UNWINDTRAIL_NORMAL_STOP);
  CHECK(unwindtrail_backtrace_gcc(consumer_frame, &count) ==
        UNWINDTRAIL_FATAL_PHASE1_ERROR);
  (void)_Unwind_Backtrace(consumer_frame, &count);
  CHECK(count == 3);
  CHECK(_Unwind_FindEnclosingFunction(NULL) == NULL);
  CHECK(unwindtrail_find_enclosing_function(NULL) == NULL);
  (void)unwindtrail_get_capabilities();
  CHECK(strlen(LIBUNWINDTRAIL_VERSION_STR) > 0);
}

#ifdef __cplusplus
}
#endif
