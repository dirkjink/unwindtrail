// SPDX-FileCopyrightText: 2026 unwindtrail contributors
//
// SPDX-License-Identifier: MIT

#include <support/check.h>
#include <libunwindtrail/private/windows_x64.h>
#include <string.h>

/* Synthetic metadata and an instrumented replacement for RtlVirtualUnwind2.
 * The mock verifies status propagation, stack bounds and raw machine PC
 * handling; no generated code or exception handler is executed. */
static DWORD64 expected_base;
static DWORD64 expected_low;
static DWORD64 expected_high;
static bool mock_fail;

static LONG NTAPI mock_unwind2(
    DWORD handler_type, DWORD64 base, DWORD64 pc, PRUNTIME_FUNCTION entry,
    PCONTEXT ctx, PBOOLEAN machine, PVOID *data, PDWORD64 establisher,
    PKNONVOLATILE_CONTEXT_POINTERS pointers, PDWORD64 low, PDWORD64 high,
    PEXCEPTION_ROUTINE *routine, DWORD flags)
{
    CHECK(handler_type == UNW_FLAG_NHANDLER);
    CHECK(base == expected_base && pc == ctx->Rip && entry != NULL);
    CHECK(low && high && *low == expected_low && *high == expected_high);
    CHECK(machine && data && establisher && routine && !pointers && flags == 0);
    ctx->Rip = base + 0x100;
    ctx->Rsp += sizeof(DWORD64);
    *machine = TRUE;
    return mock_fail ? -1L : 0L;
}

static void test_metadata(const char *name)
{
    unsigned char *page = VirtualAlloc(NULL, 4096, MEM_RESERVE | MEM_COMMIT,
                                       PAGE_READWRITE);
    CHECK(page != NULL);
    memset(page, 0x90, 4096); /* NOPs: not an epilogue. */
    /* Two otherwise identical frame descriptors, with only E/U handler flags.
     * UNWIND_INFO: v1, no prolog/slots, no frame register, handler RVA. */
    const unsigned char eh[] = {0x09, 0, 0, 0, 0x00, 0x03, 0, 0};
    const unsigned char uh[] = {0x11, 0, 0, 0, 0x00, 0x03, 0, 0};
    memcpy(page + 0x200, eh, sizeof eh);
    memcpy(page + 0x220, uh, sizeof uh);
    RUNTIME_FUNCTION entries[2] = {0};
    entries[0].BeginAddress = 0x100;
    entries[0].EndAddress = 0x180;
    entries[0].UnwindData = 0x200;
    entries[1].BeginAddress = 0x180;
    entries[1].EndAddress = 0x1c0;
    entries[1].UnwindData = 0x220;
    DWORD protection = 0;
    CHECK(VirtualProtect(page, 4096, PAGE_EXECUTE_READ, &protection));
    CHECK(RtlAddFunctionTable(entries, 2, (DWORD64)(uintptr_t)page));
    const uintptr_t base = (uintptr_t)page;
    CHECK(unwindtrail_find_enclosing_function(page + 0x120) == page + 0x100);
    CHECK(unwindtrail_find_enclosing_function(page + 0x180) == page + 0x180);
    CHECK(unwindtrail_find_enclosing_function(page + 0x1c0) == NULL);

    for (unsigned variant = 0; variant < 2; ++variant) {
        /* Always execute legacy; also execute the actual modern API when
         * exported. If unavailable, the second iteration remains legacy. */
        DWORD64 stack[4] = {base + 0x120, base + 0x190, base + 0x40, 0};
        unwindtrail_x64_state state = {0};
        state.context.Rip = base + 0x40;
        state.context.Rsp = (uintptr_t)stack;
        state.limits = (unwindtrail_limits){(uintptr_t)stack, (uintptr_t)(stack + 4)};
        state.unwind2 = variant ? unwindtrail_resolve_unwind2() : NULL;
        unwindtrail_context snapshot = {0};

        if (strcmp(name, "metadata") == 0) {
            CHECK(unwindtrail_x64_step(&state, &snapshot) == UNWINDTRAIL_STEP_OK);
            CHECK(snapshot.ip == base + 0x120 && snapshot.region_start == base + 0x100);
            CHECK(unwindtrail_get_language_specific_data(&snapshot) == base + 0x208);
            CHECK(unwindtrail_get_text_rel_base(&snapshot) == base);
            CHECK(state.context.Rip == base + 0x120 && state.context.Rsp == (uintptr_t)(stack + 1));
            CHECK(unwindtrail_x64_step(&state, &snapshot) == UNWINDTRAIL_STEP_OK);
            CHECK(snapshot.ip == base + 0x190 && snapshot.region_start == base + 0x180);
            CHECK(unwindtrail_get_language_specific_data(&snapshot) == base + 0x228);
            CHECK(unwindtrail_x64_step(&state, &snapshot) == UNWINDTRAIL_STEP_OK);
            CHECK(snapshot.region_start == 0 && unwindtrail_get_language_specific_data(&snapshot) == 0);
            CHECK(unwindtrail_get_text_rel_base(&snapshot) == 0);
            CHECK(unwindtrail_x64_step(&state, &snapshot) == UNWINDTRAIL_STEP_END);
        } else if (strcmp(name, "boundary") == 0) {
            stack[0] = base + 0x180; /* Exact end of the first function. */
            CHECK(unwindtrail_x64_step(&state, &snapshot) == UNWINDTRAIL_STEP_OK);
            CHECK(snapshot.region_start == base + 0x100);
            CHECK(unwindtrail_get_language_specific_data(&snapshot) == 0);
            CHECK(unwindtrail_x64_step(&state, &snapshot) == UNWINDTRAIL_STEP_ERROR);
            CHECK(state.context.Rip == base + 0x180);
            CHECK(state.context.Rsp == (uintptr_t)(stack + 1));
            CHECK(snapshot.ip == base + 0x180);
        } else {
            expected_base = base;
            expected_low = state.limits.low;
            expected_high = state.limits.high;
            mock_fail = strcmp(name, "unwind2_failure") == 0;
            state.unwind2 = mock_unwind2;
            state.context.Rip = base + 0x140;
            if (mock_fail) {
                CHECK(unwindtrail_x64_step(&state, &snapshot) == UNWINDTRAIL_STEP_ERROR);
                CHECK(state.context.Rip == base + 0x140);
                CHECK(state.context.Rsp == (uintptr_t)stack);
                CHECK(snapshot.ip == 0);
            } else {
                CHECK(strcmp(name, "machine_frame") == 0);
                CHECK(unwindtrail_x64_step(&state, &snapshot) == UNWINDTRAIL_STEP_OK);
                int before = 0;
                CHECK(unwindtrail_get_ip_info(&snapshot, &before) == base + 0x100);
                CHECK(before == 1 && !state.return_address);
                CHECK(snapshot.region_start == base + 0x100);
            }
        }
    }
    CHECK(RtlDeleteFunctionTable(entries));
    CHECK(VirtualFree(page, 0, MEM_RELEASE));
}

/* Synthetic executable mapping with intentionally no unwind metadata.
 * No generated code is ever executed. It tests the leaf fallback directly. */
static void test_leaf(const char *name)
{
    void *page = VirtualAlloc(NULL, 4096, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READ);
    CHECK(page != NULL);
    const uintptr_t ip = (uintptr_t)page + 16;
    DWORD64 base = 0;
    CHECK(RtlLookupFunctionEntry(ip, &base, NULL) == NULL);
    CHECK(unwindtrail_find_enclosing_function((void *)ip) == NULL);

    DWORD64 stack[4] = {(DWORD64)(ip + 8), 0, 0, 0};
    unwindtrail_x64_state state = {0};
    state.context.Rip = ip;
    state.context.Rsp = (uintptr_t)stack;
    state.limits = (unwindtrail_limits){(uintptr_t)stack, (uintptr_t)(stack + 4)};
    unwindtrail_context snapshot = {0};

    if (strcmp(name, "leaf") == 0) {
        CHECK(unwindtrail_x64_step(&state, &snapshot) == UNWINDTRAIL_STEP_OK);
        CHECK(snapshot.ip == ip + 8);
        CHECK(snapshot.sp == (uintptr_t)(stack + 1));
        CHECK(snapshot.region_start == 0);
        CHECK(unwindtrail_get_language_specific_data(&snapshot) == 0);
        CHECK(state.return_address);
        CHECK(unwindtrail_x64_step(&state, &snapshot) == UNWINDTRAIL_STEP_END);
    } else if (strcmp(name, "invalid_return") == 0) {
        stack[0] = 1;
        CHECK(unwindtrail_x64_step(&state, &snapshot) == UNWINDTRAIL_STEP_ERROR);
        CHECK(state.context.Rip == ip && state.context.Rsp == (uintptr_t)stack);
        CHECK(snapshot.ip == 0);
    } else if (strcmp(name, "guard") == 0) {
        void *guard = VirtualAlloc(NULL, 4096, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
        CHECK(guard);
        DWORD old = 0;
        CHECK(VirtualProtect(guard, 4096, PAGE_READWRITE | PAGE_GUARD, &old));
        state.context.Rsp = (uintptr_t)guard;
        state.limits = (unwindtrail_limits){(uintptr_t)guard, (uintptr_t)guard + 4096};
        CHECK(unwindtrail_x64_step(&state, &snapshot) == UNWINDTRAIL_STEP_ERROR);
        MEMORY_BASIC_INFORMATION memory = {0};
        CHECK(VirtualQuery(guard, &memory, sizeof memory));
        CHECK((memory.Protect & PAGE_GUARD) != 0);
        CHECK(VirtualFree(guard, 0, MEM_RELEASE));
    } else if (strcmp(name, "unreadable") == 0) {
        void *unreadable = VirtualAlloc(NULL, 4096, MEM_RESERVE | MEM_COMMIT, PAGE_NOACCESS);
        CHECK(unreadable != NULL);
        state.context.Rsp = (uintptr_t)unreadable;
        state.limits = (unwindtrail_limits){(uintptr_t)unreadable, (uintptr_t)unreadable + 4096};
        CHECK(unwindtrail_x64_step(&state, &snapshot) == UNWINDTRAIL_STEP_ERROR);
        CHECK(VirtualFree(unreadable, 0, MEM_RELEASE));
    } else if (strcmp(name, "end") == 0) {
        stack[0] = 0;
        CHECK(unwindtrail_x64_step(&state, &snapshot) == UNWINDTRAIL_STEP_END);
        state.context.Rip = ip;
        state.context.Rsp = state.limits.high;
        CHECK(unwindtrail_x64_step(&state, &snapshot) == UNWINDTRAIL_STEP_ERROR);
    } else {
        CHECK(false);
    }
    CHECK(VirtualFree(page, 0, MEM_RELEASE));
}

int main(void)
{
    // What is tested: a single step of the Windows backend on made-up stacks
    //   and function tables: functions with and without unwind data, handler
    //   data, a replaced RtlVirtualUnwind2(), and unreadable stacks.
    // Success criteria: a step reports the frame that the data describe; a step
    //   that fails leaves the state unchanged, returns an error and keeps a
    //   guard page intact.
    // Why it matters: real programs rarely reach these cases. A mistake would
    //   crash the program that only asked for a backtrace.
    test_metadata("metadata");
    test_metadata("boundary");
    test_metadata("machine_frame");
    test_metadata("unwind2_failure");
    test_leaf("leaf");
    test_leaf("invalid_return");
    test_leaf("guard");
    test_leaf("unreadable");
    test_leaf("end");
    return 0;
}
