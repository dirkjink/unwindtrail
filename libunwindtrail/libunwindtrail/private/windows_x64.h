/* SPDX-License-Identifier: MIT */
#ifndef UNWINDTRAIL_WIN_X64_H
#define UNWINDTRAIL_WIN_X64_H
#include "walk.h"
#include <Windows.h>

/* Resolve dynamically: the legacy fallback still works on older systems.
 * The documented x64 signature uses an NTSTATUS-sized result. */
typedef LONG (NTAPI *ut_virtual_unwind2_fn)(
    DWORD, DWORD64, DWORD64, PRUNTIME_FUNCTION, PCONTEXT, PBOOLEAN,
    PVOID *, PDWORD64, PKNONVOLATILE_CONTEXT_POINTERS, PDWORD64,
    PDWORD64, PEXCEPTION_ROUTINE *, DWORD);

typedef struct ut_x64_state {
    CONTEXT context;
    ut_limits limits;
    ut_virtual_unwind2_fn unwind2;
    bool return_address;
    unsigned char padding[7]; /* CONTEXT has 16-byte alignment on x64. */
} ut_x64_state;

ut_virtual_unwind2_fn ut_resolve_unwind2(void);
ut_step_result ut_x64_step(void *opaque, unwindtrail_context *frame);
#endif
