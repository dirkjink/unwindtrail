// SPDX-FileCopyrightText: 2026 unwindtrail contributors
//
// SPDX-License-Identifier: MIT

#include <languages/consumer.h>

int main() {
  // What is tested: the public headers, with <unwind.h>, in a program in
  //   C++98.
  // Success criteria: it compiles without compiler extensions and links, each
  //   of the three walks reports a frame, and the queries of a frame give the
  //   same values under both names. The test "adapter" checks the result of
  //   _Unwind_Backtrace().
  // Why it matters: a conversion that only C allows, or a missing extern "C",
  //   breaks programs in C++, and no test in C shows it.
  consumer_run();
  return 0;
}
