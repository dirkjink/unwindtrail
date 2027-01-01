// SPDX-FileCopyrightText: 2026 unwindtrail contributors
//
// SPDX-License-Identifier: MIT

// Compiled without unwind tables (CMakeLists.txt), as C code for 32-bit ARM is
// by default.

#include <libunwindtrail/libunwindtrail.h>

unwindtrail_reason_code capture_without_tables(unwindtrail_trace_fn callback,
                                               void *data);

__attribute__((noinline)) unwindtrail_reason_code
capture_without_tables(unwindtrail_trace_fn callback, void *data) {
  volatile unwindtrail_reason_code result =
      unwindtrail_backtrace(callback, data);
  return result;
}
