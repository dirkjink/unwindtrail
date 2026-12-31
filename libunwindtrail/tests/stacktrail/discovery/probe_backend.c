/* SPDX-License-Identifier: MIT */
/* Link-only surrogate for the Windows backend. This is compiled solely to
 * exercise the real upstream CMake probes on non-Windows test hosts. */
#include <unwindtrail/unwind.h>

unwindtrail_reason_code unwindtrail_backtrace(unwindtrail_trace_fn callback, void *data)
{
    (void)data;
    return callback ? UNWINDTRAIL_END_OF_STACK : UNWINDTRAIL_FATAL_PHASE1_ERROR;
}
