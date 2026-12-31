// SPDX-FileCopyrightText: 2026 unwindtrail contributors
//
// SPDX-License-Identifier: MIT

typedef int (*fixture_fn)(void *);

__attribute__((noinline, visibility("default"))) int fixture_invoke(
    fixture_fn callback, void *data) {
  volatile int result = callback(data);
  return result;
}
