/* SPDX-License-Identifier: MIT */
#include "walk.h"
#include "unix_features.h"

/* This is the actual compiler/runtime header, NOT the project shim.
 * The compat include path belongs exclusively to consumer targets. */
#include <unwind.h>

#if !defined(__linux__) && !defined(__APPLE__) && \
    !defined(__FreeBSD__) && !defined(__OpenBSD__)
# error "Unsupported Unix unwindtrail backend"
#endif

static_assert((int)_URC_NO_REASON == (int)UNWINDTRAIL_NO_REASON &&
               (int)_URC_END_OF_STACK == (int)UNWINDTRAIL_END_OF_STACK &&
               (int)_URC_FATAL_PHASE1_ERROR == (int)UNWINDTRAIL_FATAL_PHASE1_ERROR,
               "Unexpected native unwind reason codes");

#if UNWINDTRAIL_HAVE_LSDA
static unwindtrail_ptr ut_unix_handler_data(const void *opaque)
{
    /* The pointer refers to a borrowed native context that remains live
     * only inside this callback, including during a nested capture. */
    return (unwindtrail_ptr)_Unwind_GetLanguageSpecificData(
        (struct _Unwind_Context *)opaque);
}
#endif

static _Unwind_Reason_Code ut_unix_callback(struct _Unwind_Context *native,
                                           void *opaque)
{
    ut_push_state *state = opaque;
    if (state->stopped) {
        return _URC_END_OF_STACK;
    }
    unwindtrail_context frame = {0};
    if (!native) {
        (void)ut_push_frame(state, NULL);
        return _URC_END_OF_STACK;
    }
#if UNWINDTRAIL_HAVE_IP_INFO
    int before = 0;
    frame.ip = (uintptr_t)_Unwind_GetIPInfo(native, &before);
    frame.ip_before_instruction = before != 0;
#else
    frame.ip = (uintptr_t)_Unwind_GetIP(native);
#endif

    /* Don't ask a native provider for optional context metadata for the
     * entry frame we hide, its zero-IP end marker, or an invalid PC. */
    uintptr_t lookup = 0;
    if (state->skip == 0 &&
        ut_lookup_pc(frame.ip, !frame.ip_before_instruction, &lookup)) {
#if UNWINDTRAIL_HAVE_CFA
        frame.sp = (uintptr_t)_Unwind_GetCFA(native);
#endif
#if UNWINDTRAIL_HAVE_REGION_START
        frame.region_start = (uintptr_t)_Unwind_GetRegionStart(native);
#endif
#if UNWINDTRAIL_HAVE_LSDA
        frame.handler_data = ut_unix_handler_data;
        frame.handler_state = native;
#endif
#if defined(__x86_64__)
        /* Do not call _Unwind_GetGR for arbitrary historical registers:
         * providers may abort/dereference unavailable saved locations.
         * CFA is also NOT necessarily the architectural RSP. */
        frame.registers[UNWINDTRAIL_X64_RIP] = frame.ip;
        frame.valid_registers = UINT32_C(1) << UNWINDTRAIL_X64_RIP;
#endif
    }

    /* Remember the user result in our state. Some native unwinders convert
     * any callback stop into a fatal native return; never depend on that
     * return code to recover the user's reason. */
    return ut_push_frame(state, &frame) ? _URC_NO_REASON : _URC_END_OF_STACK;
}

/* Invoke the native unwinder in EACH public entry (no helper frame and
 * no tail call). GCC/LLVM deliver their caller as the first callback.
 * Hide exactly that entry frame, leaving the public caller visible. */
#define UT_UNIX_BACKTRACE_BODY(selected_policy)                              \
    if (!callback) {                                                         \
        return UNWINDTRAIL_FATAL_PHASE1_ERROR;                                \
    }                                                                        \
    ut_push_state state = {                                                  \
        .callback = callback, .data = user_data, .policy = selected_policy,  \
        .skip = 1, .limit = UT_MAX_FRAMES                                     \
    };                                                                       \
    const _Unwind_Reason_Code native_result =                                 \
        _Unwind_Backtrace(ut_unix_callback, &state);                           \
    return ut_push_finish(&state, native_result == _URC_END_OF_STACK)

__attribute__((noinline))
unwindtrail_reason_code unwindtrail_backtrace(unwindtrail_trace_fn callback,
                                              void *user_data)
{
    UT_UNIX_BACKTRACE_BODY(UT_CALLBACK_PROPAGATE);
}

__attribute__((noinline))
unwindtrail_reason_code unwindtrail_backtrace_gcc(unwindtrail_trace_fn callback,
                                                  void *user_data)
{
    UT_UNIX_BACKTRACE_BODY(UT_CALLBACK_GCC_SEH);
}
#undef UT_UNIX_BACKTRACE_BODY

void *unwindtrail_find_enclosing_function(void *pc)
{
#if UNWINDTRAIL_HAVE_FIND_ENCLOSING
    const uintptr_t address = (uintptr_t)pc;
    if (address == 0) {
        return NULL;
    }
#if UNWINDTRAIL_FIND_PC_BIAS
    if (address > UINTPTR_MAX - UNWINDTRAIL_FIND_PC_BIAS) {
        return NULL;
    }
#endif
    return _Unwind_FindEnclosingFunction(
        (void *)(address + UNWINDTRAIL_FIND_PC_BIAS));
#else
    (void)pc;
    return NULL;
#endif
}

uint32_t unwindtrail_get_capabilities(void)
{
    uint32_t caps = 0;
#if UNWINDTRAIL_HAVE_IP_INFO
    caps |= UNWINDTRAIL_CAP_IP_INFO;
#endif
#if UNWINDTRAIL_HAVE_CFA
    caps |= UNWINDTRAIL_CAP_CFA;
#endif
#if UNWINDTRAIL_HAVE_REGION_START
    caps |= UNWINDTRAIL_CAP_REGION_START;
#endif
#if UNWINDTRAIL_HAVE_LSDA
    caps |= UNWINDTRAIL_CAP_LSDA;
#endif
#if UNWINDTRAIL_HAVE_FIND_ENCLOSING
    caps |= UNWINDTRAIL_CAP_FIND_ENCLOSING;
#endif
#if defined(__x86_64__)
    caps |= UNWINDTRAIL_CAP_X64_GR; /* RIP only */
#endif
    return caps;
}
