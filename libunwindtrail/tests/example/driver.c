// SPDX-FileCopyrightText: 2026 unwindtrail contributors
//
// SPDX-License-Identifier: MIT

#include <inttypes.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <unwind.h>

static _Unwind_Reason_Code print_frame(struct _Unwind_Context *context,
                                       void *data) {
  size_t *count = data;
  int before = 0;
  const uintptr_t ip = _Unwind_GetIPInfo(context, &before);
  const uintptr_t address = before || !ip ? ip : ip - 1;
  printf("%zu: IP=0x%" PRIxPTR " lookup=0x%" PRIxPTR "\n", (*count)++, ip,
         address);
  return *count == 64 ? _URC_NORMAL_STOP : _URC_NO_REASON;
}

int main(void) {
  // What is tested: the example of the documentation: a program that prints
  //   its backtrace with <unwind.h> and unwindtrail::itanium only.
  // Success criteria: it prints at least one frame and ends at the end of the
  //   stack or at its own limit.
  // Why it matters: it is the first program a user copies; it has to compile
  //   and work against the installation.
  size_t count = 0;
  const _Unwind_Reason_Code result = _Unwind_Backtrace(print_frame, &count);
  // Covers every printf() above: the stream remembers an error.
  if (fflush(stdout) != 0 || ferror(stdout)) {
    return 1;
  }
  return count && (result == _URC_END_OF_STACK || result == _URC_NORMAL_STOP)
             ? 0
             : 1;
}
