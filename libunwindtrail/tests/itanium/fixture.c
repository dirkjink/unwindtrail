// SPDX-FileCopyrightText: 2026 unwindtrail contributors
//
// SPDX-License-Identifier: MIT

typedef int (*fixture_fn)(void *);

/* Exported without an attribute: visible by default on Unix systems, and
 * MinGW exports every function of a DLL that marks none. */
__attribute__((noinline)) int fixture_invoke(fixture_fn callback, void *data) {
  volatile int result = callback(data);
  return result;
}
