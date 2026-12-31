/* SPDX-License-Identifier: MIT */
#include "win_x64.h"
#include <string.h>
#include <excpt.h>

#if !defined(_M_X64) || defined(_M_ARM64EC)
# error "This backend requires native Windows x64"
#endif
_Static_assert(sizeof(uintptr_t) == 8, "x64 pointers required");

/* Only guard access faults caused while inspecting metadata/stack memory.
 * Never intercept exceptions from the user's trace callback. */
static int ut_access_filter(DWORD code)
{
    return code == EXCEPTION_ACCESS_VIOLATION ||
           code == EXCEPTION_IN_PAGE_ERROR
        ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH;
}

static bool ut_query_memory(uintptr_t address, MEMORY_BASIC_INFORMATION *memory)
{
    return address != 0 &&
           VirtualQuery((LPCVOID)address, memory, sizeof *memory) != 0 &&
           memory->State == MEM_COMMIT &&
           (memory->Protect & (PAGE_GUARD | PAGE_NOACCESS)) == 0;
}

static bool ut_executable_address(uintptr_t address)
{
    MEMORY_BASIC_INFORMATION memory = {0};
    if (!ut_query_memory(address, &memory)) {
        return false;
    }
    switch (memory.Protect & 0xffu) {
    case PAGE_EXECUTE:
    case PAGE_EXECUTE_READ:
    case PAGE_EXECUTE_READWRITE:
    case PAGE_EXECUTE_WRITECOPY:
        return true;
    default:
        return false;
    }
}

static bool ut_readable_slot(uintptr_t address, size_t size)
{
    MEMORY_BASIC_INFORMATION memory = {0};
    if (!ut_query_memory(address, &memory)) {
        return false;
    }
    const uintptr_t offset = address - (uintptr_t)memory.BaseAddress;
    if (offset >= memory.RegionSize || size > memory.RegionSize - offset) {
        return false;
    }
    switch (memory.Protect & 0xffu) {
    case PAGE_READONLY:
    case PAGE_READWRITE:
    case PAGE_WRITECOPY:
    case PAGE_EXECUTE_READ:
    case PAGE_EXECUTE_READWRITE:
    case PAGE_EXECUTE_WRITECOPY:
        return true;
    default:
        return false;
    }
}

typedef struct ut_function {
    PRUNTIME_FUNCTION entry;
    DWORD64 base;
    uintptr_t begin;
    uintptr_t end;
} ut_function;

/* A recovered return address belongs to the preceding instruction for
 * attribution. Never pass the middle of a CALL instruction as ControlPc. */
static bool ut_lookup(uintptr_t ip, bool return_address, ut_function *function)
{
    uintptr_t pc = 0;
    *function = (ut_function){0};
    if (!ut_lookup_pc(ip, return_address, &pc) || !ut_executable_address(pc)) {
        return false;
    }
    function->entry = RtlLookupFunctionEntry((DWORD64)pc, &function->base, NULL);
    return !function->entry ||
           ut_function_range((uintptr_t)function->base,
               function->entry->BeginAddress, function->entry->EndAddress,
               pc, &function->begin, &function->end);
}

ut_virtual_unwind2_fn ut_resolve_unwind2(void)
{
    const HMODULE module = GetModuleHandleW(L"ntdll.dll");
    const FARPROC proc = module ? GetProcAddress(module, "RtlVirtualUnwind2") : NULL;
    ut_virtual_unwind2_fn resolved = NULL;
    /* Windows x64 represents both function pointer types identically. */
    _Static_assert(sizeof resolved == sizeof proc, "function pointer size");
    memcpy(&resolved, &proc, sizeof resolved);
    return resolved;
}

static bool ut_virtual_unwind(const ut_x64_state *state, ut_function function,
                              DWORD handler_type, CONTEXT *context,
                              bool *machine_frame, PVOID *handler_data,
                              PEXCEPTION_ROUTINE *handler_routine)
{
    DWORD64 establisher = 0;
    *machine_frame = false;
    *handler_data = NULL;
    *handler_routine = NULL;

    /* Windows requires a ControlPc within the described function range.
     * A return address at its exclusive end is valid for attribution, but
     * the prior byte is not necessarily a valid instruction boundary. */
    if (!function.entry || context->Rip < function.begin ||
        context->Rip >= function.end ||
        !ut_executable_address((uintptr_t)context->Rip)) {
        return false;
    }
    if (state->unwind2) {
        BOOLEAN machine = FALSE;
        DWORD64 low = state->limits.low;
        DWORD64 high = state->limits.high;
        const LONG status = state->unwind2(
            handler_type, function.base, context->Rip, function.entry,
            context, &machine, handler_data, &establisher, NULL,
            &low, &high, handler_routine, 0);
        if (status != 0) {
            return false; /* Do not retry a rejected unwind with weaker checks. */
        }
        *machine_frame = machine != FALSE;
    } else {
        *handler_routine = RtlVirtualUnwind(
            handler_type, function.base, context->Rip, function.entry,
            context, handler_data, &establisher, NULL);
    }
    return true;
}

/* Lazy read-only inspection; query the current frame on a copy, not the
 * next frame's handler metadata. The routine pointer is never invoked. */
static unwindtrail_ptr ut_get_handler_data(const void *opaque)
{
    const ut_x64_state *state = opaque;
    __try {
        ut_function function;
        if (!ut_lookup((uintptr_t)state->context.Rip,
                       state->return_address, &function) || !function.entry ||
            !ut_valid_stack_read(state->limits, (uintptr_t)state->context.Rsp,
                                 sizeof(DWORD64)) ||
            !ut_readable_slot((uintptr_t)state->context.Rsp, sizeof(DWORD64))) {
            return 0;
        }
        const DWORD types[] = {UNW_FLAG_EHANDLER, UNW_FLAG_UHANDLER};
        for (size_t i = 0; i < sizeof types / sizeof types[0]; ++i) {
            CONTEXT copy = state->context;
            bool machine_frame;
            PVOID data;
            PEXCEPTION_ROUTINE routine;
            if (!ut_virtual_unwind(state, function, types[i], &copy,
                                   &machine_frame, &data, &routine)) {
                return 0;
            }
            if (routine && data) {
                return (unwindtrail_ptr)data;
            }
        }
        return 0;
    } __except (ut_access_filter(GetExceptionCode())) {
        return 0;
    }
}

static void ut_set_reg(unwindtrail_context *frame, unsigned reg, DWORD64 value)
{
    frame->registers[reg] = (uintptr_t)value;
    frame->valid_registers |= UINT32_C(1) << reg;
}

/* Nonvolatile registers can be reconstructed by Windows unwind metadata.
 * Volatile registers from older frames cannot generally be recovered. */
static void ut_snapshot(const ut_x64_state *state, unwindtrail_context *frame)
{
    const CONTEXT *context = &state->context;
    *frame = (unwindtrail_context){0};
    frame->ip = (uintptr_t)context->Rip;
    frame->sp = (uintptr_t)context->Rsp;
    frame->ip_before_instruction = !state->return_address;
    frame->handler_data = ut_get_handler_data;
    frame->handler_state = state;
    ut_set_reg(frame, UNWINDTRAIL_X64_RBX, context->Rbx);
    ut_set_reg(frame, UNWINDTRAIL_X64_RBP, context->Rbp);
    ut_set_reg(frame, UNWINDTRAIL_X64_RSI, context->Rsi);
    ut_set_reg(frame, UNWINDTRAIL_X64_RDI, context->Rdi);
    ut_set_reg(frame, UNWINDTRAIL_X64_RSP, context->Rsp);
    ut_set_reg(frame, UNWINDTRAIL_X64_R12, context->R12);
    ut_set_reg(frame, UNWINDTRAIL_X64_R13, context->R13);
    ut_set_reg(frame, UNWINDTRAIL_X64_R14, context->R14);
    ut_set_reg(frame, UNWINDTRAIL_X64_R15, context->R15);
    ut_set_reg(frame, UNWINDTRAIL_X64_RIP, context->Rip);
}

static ut_step_result ut_step_impl(ut_x64_state *state, unwindtrail_context *frame)
{
    if (!state || !frame) {
        return UT_STEP_ERROR;
    }
    const uintptr_t old_ip = (uintptr_t)state->context.Rip;
    const uintptr_t old_sp = (uintptr_t)state->context.Rsp;
    if (!ut_valid_sp(state->limits, old_sp)) {
        return UT_STEP_ERROR;
    }
    if (!old_ip) {
        return UT_STEP_END;
    }
    if (!ut_valid_stack_read(state->limits, old_sp, sizeof(DWORD64)) ||
        !ut_readable_slot(old_sp, sizeof(DWORD64))) {
        return UT_STEP_ERROR;
    }
    ut_function function;
    if (!ut_lookup(old_ip, state->return_address, &function)) {
        return UT_STEP_ERROR;
    }

    /* Transactional: failed OS unwinds must not partially update our cursor. */
    CONTEXT next = state->context;
    bool machine_frame = false;
    if (function.entry) {
        PVOID handler_data;
        PEXCEPTION_ROUTINE handler_routine;
        if (!ut_virtual_unwind(state, function, UNW_FLAG_NHANDLER,
                               &next, &machine_frame, &handler_data,
                               &handler_routine)) {
            return UT_STEP_ERROR;
        }
    } else {
        /* No entry is normally a leaf function; this is best effort. */
        DWORD64 return_ip = 0;
        memcpy(&return_ip, (const void *)old_sp, sizeof return_ip);
        next.Rip = return_ip;
        next.Rsp += sizeof return_ip;
    }

    if (!ut_valid_sp(state->limits, (uintptr_t)next.Rsp) ||
        next.Rsp <= old_sp) {
        return UT_STEP_ERROR;
    }
    if (next.Rip == 0) {
        state->context = next;
        state->return_address = !machine_frame;
        return UT_STEP_END;
    }
    ut_function caller;
    if (!ut_lookup((uintptr_t)next.Rip, !machine_frame, &caller)) {
        return UT_STEP_ERROR;
    }

    state->context = next;
    state->return_address = !machine_frame;
    ut_snapshot(state, frame);
    frame->region_start = caller.begin;
    frame->image_base = caller.entry ? (uintptr_t)caller.base : 0;
    return UT_STEP_OK;
}

ut_step_result ut_x64_step(void *opaque, unwindtrail_context *frame)
{
    /* User callback runs in ut_walk(), outside this guard. */
    __try {
        return ut_step_impl((ut_x64_state *)opaque, frame);
    } __except (ut_access_filter(GetExceptionCode())) {
        return UT_STEP_ERROR;
    }
}

/* Capture in EACH public entry, not in a helper which has already returned.
 * Both entry points therefore start at their caller (no added shim frame). */
#define UT_BACKTRACE_BODY(policy)                                             \
    if (!callback) {                                                         \
        return UNWINDTRAIL_FATAL_PHASE1_ERROR;                                 \
    }                                                                        \
    ut_x64_state state = {0};                                                 \
    state.unwind2 = ut_resolve_unwind2();                                     \
    GetCurrentThreadStackLimits(&state.limits.low, &state.limits.high);         \
    RtlCaptureContext(&state.context);                                       \
    return ut_walk(ut_x64_step, &state, (uintptr_t)state.context.Rsp,           \
                   state.limits, UT_MAX_FRAMES, callback, user_data, policy)

__declspec(noinline)
unwindtrail_reason_code unwindtrail_backtrace(unwindtrail_trace_fn callback,
                                        void *user_data)
{
    UT_BACKTRACE_BODY(UT_CALLBACK_PROPAGATE);
}

__declspec(noinline)
unwindtrail_reason_code unwindtrail_backtrace_gcc(unwindtrail_trace_fn callback,
                                            void *user_data)
{
    UT_BACKTRACE_BODY(UT_CALLBACK_GCC_SEH);
}
#undef UT_BACKTRACE_BODY

void *unwindtrail_find_enclosing_function(void *pc)
{
    __try {
        ut_function function;
        return ut_lookup((uintptr_t)pc, false, &function)
            ? (void *)function.begin : NULL;
    } __except (ut_access_filter(GetExceptionCode())) {
        return NULL;
    }
}

uint32_t unwindtrail_get_capabilities(void)
{
    uint32_t caps = UNWINDTRAIL_CAP_CFA | UNWINDTRAIL_CAP_REGION_START |
        UNWINDTRAIL_CAP_LSDA | UNWINDTRAIL_CAP_FIND_ENCLOSING |
        UNWINDTRAIL_CAP_X64_GR | UNWINDTRAIL_CAP_TEXT_REL_BASE;
    if (ut_resolve_unwind2()) {
        caps |= UNWINDTRAIL_CAP_IP_INFO;
    }
    return caps;
}
