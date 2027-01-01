// SPDX-FileCopyrightText: 2026 unwindtrail contributors
//
// SPDX-License-Identifier: MIT

#pragma once

#include <libunwindtrail/libunwindtrail.h>

// Calls unwindtrail_backtrace() from a function without unwind tables.
unwindtrail_reason_code capture_without_tables(unwindtrail_trace_fn callback,
                                               void *data);
