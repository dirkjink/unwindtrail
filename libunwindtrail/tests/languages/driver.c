// SPDX-FileCopyrightText: 2026 unwindtrail contributors
//
// SPDX-License-Identifier: MIT

#include <languages/consumer.h>

int main(void) {
  // What is tested: the public headers, with <unwind.h>, in a program in
  //   C99.
  // Success criteria: it compiles without compiler extensions, links, and
  //   every function gives the same result under both names.
  // Why it matters: the library and its other tests are written in C23: a C23
  //   keyword in a header would pass all of them and break older programs.
  consumer_run();
  return 0;
}
