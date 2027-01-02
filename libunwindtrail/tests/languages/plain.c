// SPDX-FileCopyrightText: 2026 unwindtrail contributors
//
// SPDX-License-Identifier: MIT

#include <libunwindtrail/libunwindtrail.h>

#include <support/check.h>

#include <stddef.h>

// The header of the compiler, if it has one: MSVC does not.
#if defined(__has_include)
#  if __has_include(<unwind.h>)
#    include <unwind.h>
#  endif
#endif
#ifdef _Unwind_Backtrace
#  error "unwindtrail::unwindtrail replaces <unwind.h>"
#endif

static unwindtrail_reason_code count_frame(unwindtrail_context *frame,
                                           void *data) {
  unsigned *count = data;
  CHECK(unwindtrail_get_ip(frame) != 0);
  ++*count;
  return UNWINDTRAIL_NORMAL_STOP;
}

int main(void) {
  // What is tested: a program in C99 that links unwindtrail::unwindtrail, and
  //   not unwindtrail::itanium as all other functional tests do.
  // Success criteria: it compiles and links, a walk reports a frame, and
  //   <unwind.h> is not the one of this library.
  // Why it matters: a program that does not ask for the replacement of
  //   <unwind.h> must keep the header of its compiler, which it may need for
  //   exceptions.
  unsigned count = 0;
  CHECK(unwindtrail_backtrace(count_frame, &count) == UNWINDTRAIL_NORMAL_STOP);
  CHECK(count == 1);
  return 0;
}
