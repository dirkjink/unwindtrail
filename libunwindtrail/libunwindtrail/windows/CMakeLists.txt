# SPDX-FileCopyrightText: 2026 unwindtrail contributors
#
# SPDX-License-Identifier: MIT

# Added conditionally from the package root (LIBUNWINDTRAIL_PLATFORM).
# Contributes sources and unit tests to the package target only: the target,
# its file sets and all properties are owned by the package root.
target_sources(libunwindtrail PRIVATE backtrace.c)
libunwindtrail_add_unit_test(step.test.c)
