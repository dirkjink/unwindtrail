// SPDX-FileCopyrightText: 2026 unwindtrail contributors
//
// SPDX-License-Identifier: MIT

#pragma once

#include <libunwindtrail/private/walk.h>

#include <Windows.h>

/* Resolve dynamically: the legacy fallback still works on older systems.
 * The documented x64 signature uses an NTSTATUS-sized result. */
typedef LONG(NTAPI *unwindtrail_virtual_unwind2_fn)(
    DWORD, DWORD64, DWORD64, PRUNTIME_FUNCTION, PCONTEXT, PBOOLEAN, PVOID *,
    PDWORD64, PKNONVOLATILE_CONTEXT_POINTERS, PDWORD64, PDWORD64,
    PEXCEPTION_ROUTINE *, DWORD);

typedef struct unwindtrail_x64_state {
  CONTEXT context;
  unwindtrail_limits limits;
  unwindtrail_virtual_unwind2_fn unwind2;
  bool return_address;
  unsigned char padding[7]; /* CONTEXT has 16-byte alignment on x64. */
} unwindtrail_x64_state;

unwindtrail_virtual_unwind2_fn unwindtrail_resolve_unwind2(void);
unwindtrail_step_result unwindtrail_x64_step(void *opaque,
                                             unwindtrail_context *frame);
