// SPDX-FileCopyrightText: 2026 unwindtrail contributors
//
// SPDX-License-Identifier: MIT

#include <languages/consumer.h>

int main(void) {
  // What is tested: the public headers, with <unwind.h>, in a program in
  //   C99.
  // Success criteria: it compiles without compiler extensions and links, each
  //   of the three walks reports a frame, and the queries of a frame give the
  //   same values under both names. The test "adapter" checks the result of
  //   _Unwind_Backtrace().
  // Why it matters: the library and its other tests are written in C23: a C23
  //   keyword in a header would pass all of them and break older programs.
  consumer_run();
  return 0;
}
