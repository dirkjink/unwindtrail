# SPDX-FileCopyrightText: 2026 unwindtrail contributors
#
# SPDX-License-Identifier: MIT

# Added conditionally from the package root (LIBUNWINDTRAIL_PLATFORM).
# Contributes sources and unit tests to the package target only: the target,
# its file sets and all properties are owned by the package root.
target_sources(libunwindtrail
  PRIVATE
    backtrace.c
  PRIVATE FILE_SET private_generated TYPE HEADERS
    BASE_DIRS ${PROJECT_BINARY_DIR}
    FILES
      ${PROJECT_BINARY_DIR}/libunwindtrail/private/itanium_features.h)
libunwindtrail_add_unit_test(backtrace.test.c)
