// SPDX-FileCopyrightText: 2026 unwindtrail contributors
//
// SPDX-License-Identifier: MIT

#include <libunwindtrail/private/walk.h>

static unwindtrail_reason_code map_callback(unwindtrail_reason_code reason,
                                              unwindtrail_callback_policy policy)
{
    return policy == UNWINDTRAIL_CALLBACK_GCC_SEH
        ? UNWINDTRAIL_FATAL_PHASE1_ERROR : reason;
}

static bool push_stop(unwindtrail_push_state *state, unwindtrail_reason_code reason)
{
    state->stopped = true;
    state->result = reason;
    return false;
}

bool unwindtrail_push_frame(unwindtrail_push_state *state, unwindtrail_context *frame)
{
    if (!state || state->stopped) {
        return false;
    }
    if (!frame || !state->callback || state->limit == 0 ||
        (state->policy != UNWINDTRAIL_CALLBACK_PROPAGATE &&
         state->policy != UNWINDTRAIL_CALLBACK_GCC_SEH)) {
        return push_stop(state, UNWINDTRAIL_FATAL_PHASE1_ERROR);
    }
    /* Some native implementations call back once more at IP=0. */
    if (frame->ip == 0) {
        return push_stop(state, UNWINDTRAIL_END_OF_STACK);
    }
    uintptr_t lookup = 0;
    if (!unwindtrail_lookup_pc(frame->ip, !frame->ip_before_instruction, &lookup)) {
        return push_stop(state, UNWINDTRAIL_FATAL_PHASE1_ERROR);
    }
    if (state->skip != 0) {
        --state->skip;
        return true;
    }
    if (state->delivered == state->limit) {
        return push_stop(state, UNWINDTRAIL_FATAL_PHASE1_ERROR);
    }
    ++state->delivered;
    const unwindtrail_reason_code reason = state->callback(frame, state->data);
    if (reason != UNWINDTRAIL_NO_REASON) {
        return push_stop(state, map_callback(reason, state->policy));
    }
    if (state->delivered == state->limit) {
        return push_stop(state, UNWINDTRAIL_FATAL_PHASE1_ERROR);
    }
    return true;
}

unwindtrail_reason_code unwindtrail_push_finish(const unwindtrail_push_state *state,
                                      bool native_end)
{
    if (!state) {
        return UNWINDTRAIL_FATAL_PHASE1_ERROR;
    }
    if (state->stopped) {
        return state->result;
    }
    return native_end ? UNWINDTRAIL_END_OF_STACK : UNWINDTRAIL_FATAL_PHASE1_ERROR;
}

bool unwindtrail_lookup_pc(uintptr_t ip, bool return_address, uintptr_t *pc)
{
    if (!pc) {
        return false;
    }
    *pc = 0;
    if (ip == 0 || (return_address && ip == 1)) {
        return false;
    }
    *pc = return_address ? ip - 1 : ip;
    return true;
}

bool unwindtrail_function_range(uintptr_t base, uint32_t begin_rva, uint32_t end_rva,
                       uintptr_t lookup_pc, uintptr_t *begin, uintptr_t *end)
{
    if (!begin || !end || begin_rva >= end_rva ||
        base > UINTPTR_MAX - end_rva) {
        return false;
    }
    const uintptr_t start = base + begin_rva;
    const uintptr_t limit = base + end_rva;
    if (!start || lookup_pc < start || lookup_pc >= limit) {
        return false;
    }
    *begin = start;
    *end = limit;
    return true;
}

bool unwindtrail_valid_sp(unwindtrail_limits limits, uintptr_t sp)
{
    return limits.low < limits.high && sp >= limits.low &&
           sp <= limits.high && (sp % sizeof(uintptr_t)) == 0;
}

bool unwindtrail_valid_stack_read(unwindtrail_limits limits, uintptr_t address, size_t size)
{
    return unwindtrail_valid_sp(limits, address) &&
           size <= limits.high - address;
}

unwindtrail_reason_code unwindtrail_walk(
    unwindtrail_step_fn step, void *state, uintptr_t initial_sp, unwindtrail_limits limits,
    size_t max_frames, unwindtrail_trace_fn callback, void *data,
    unwindtrail_callback_policy policy)
{
    if (!step || !callback || max_frames == 0 ||
        !unwindtrail_valid_sp(limits, initial_sp) ||
        (policy != UNWINDTRAIL_CALLBACK_PROPAGATE && policy != UNWINDTRAIL_CALLBACK_GCC_SEH)) {
        return UNWINDTRAIL_FATAL_PHASE1_ERROR;
    }
    uintptr_t previous_sp = initial_sp;
    for (size_t i = 0; i < max_frames; ++i) {
        unwindtrail_context frame = {0};
        const unwindtrail_step_result result = step(state, &frame);
        if (result == UNWINDTRAIL_STEP_END) {
            return UNWINDTRAIL_END_OF_STACK;
        }
        uintptr_t attributed_pc = 0;
        if (result != UNWINDTRAIL_STEP_OK ||
            !unwindtrail_lookup_pc(frame.ip, !frame.ip_before_instruction, &attributed_pc) ||
            !unwindtrail_valid_sp(limits, frame.sp) || frame.sp <= previous_sp) {
            return UNWINDTRAIL_FATAL_PHASE1_ERROR;
        }
        previous_sp = frame.sp;
        const unwindtrail_reason_code reason = callback(&frame, data);
        if (reason != UNWINDTRAIL_NO_REASON) {
            return map_callback(reason, policy);
        }
    }
    /* A hard ceiling bounds work even if corrupted data keeps progressing.
     * Do not silently report a complete trace at the ceiling. */
    return UNWINDTRAIL_FATAL_PHASE1_ERROR;
}

uintptr_t unwindtrail_get_ip(const unwindtrail_context *context)
{
    return context ? context->ip : 0;
}

uintptr_t unwindtrail_get_ip_info(const unwindtrail_context *context,
                                int *ip_before_instruction)
{
    if (ip_before_instruction) {
        *ip_before_instruction = context && context->ip_before_instruction;
    }
    return unwindtrail_get_ip(context);
}

uintptr_t unwindtrail_get_cfa(const unwindtrail_context *context)
{
    return context ? context->sp : 0;
}

bool unwindtrail_try_get_gr(const unwindtrail_context *context, int reg,
                          uintptr_t *value)
{
    if (!value) {
        return false;
    }
    *value = 0;
    if (!context || reg < 0 || reg >= UNWINDTRAIL_REGISTER_COUNT ||
        !(context->valid_registers & (UINT32_C(1) << (unsigned)reg))) {
        return false;
    }
    *value = context->registers[reg];
    return true;
}

uintptr_t unwindtrail_get_gr(const unwindtrail_context *context, int reg)
{
    uintptr_t value = 0;
    (void)unwindtrail_try_get_gr(context, reg, &value);
    return value;
}

uintptr_t unwindtrail_get_region_start(const unwindtrail_context *context)
{
    return context ? context->region_start : 0;
}

unwindtrail_ptr unwindtrail_get_language_specific_data(const unwindtrail_context *context)
{
    return context && context->handler_data
        ? context->handler_data(context->handler_state) : 0;
}

unwindtrail_ptr unwindtrail_get_text_rel_base(const unwindtrail_context *context)
{
    return context ? context->image_base : 0;
}
