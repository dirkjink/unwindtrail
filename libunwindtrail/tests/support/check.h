// SPDX-FileCopyrightText: 2026 unwindtrail contributors
//
// SPDX-License-Identifier: MIT

#pragma once

#include <stdio.h>
#include <stdlib.h>

/* Unlike assert(), checks remain active in optimized Release builds. */
#define CHECK(expr)                                                            \
  do {                                                                         \
    if (!(expr)) {                                                             \
      fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #expr); \
      exit(EXIT_FAILURE);                                                      \
    }                                                                          \
  } while (0)
