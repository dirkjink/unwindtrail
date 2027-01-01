// SPDX-FileCopyrightText: 2026 unwindtrail contributors
//
// SPDX-License-Identifier: MIT

#include <itanium/fixture.h>

// Exported without an attribute: visible by default on Unix systems, and
// MinGW exports every function of a DLL that marks none.
__attribute__((noinline)) int fixture_invoke(fixture_callback callback,
                                             void *data) {
  volatile int result = callback(data);
  return result;
}
