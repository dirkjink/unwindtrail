/* SPDX-License-Identifier: MIT */
#ifndef UNWINDTRAIL_WALK_H
#define UNWINDTRAIL_WALK_H
#include <unwindtrail/unwind.h>
#include <stddef.h>

enum { UT_REGISTER_COUNT = 17, UT_MAX_FRAMES = 4096 };

typedef unwindtrail_ptr (*ut_handler_data_fn)(const void *);

struct unwindtrail_context {
    uintptr_t ip;
    uintptr_t sp; /* Windows cursor SP; Unix native CFA, never checked as SP */
    uintptr_t region_start;
    uintptr_t image_base;
    uintptr_t registers[UT_REGISTER_COUNT];
    uint32_t valid_registers;
    bool ip_before_instruction;
    ut_handler_data_fn handler_data;
    const void *handler_state;
};

typedef enum ut_step_result {
    UT_STEP_OK, UT_STEP_END, UT_STEP_ERROR
} ut_step_result;
typedef ut_step_result (*ut_step_fn)(void *, unwindtrail_context *);

typedef struct ut_limits {
    uintptr_t low;  /* inclusive */
    uintptr_t high; /* exclusive; SP itself may equal high */
} ut_limits;

typedef enum ut_callback_policy {
    UT_CALLBACK_PROPAGATE, UT_CALLBACK_GCC_SEH
} ut_callback_policy;

/* Normalize IP for attribution, not for epilogue instruction decoding. */
/* Streaming/native provider adapter. Native unwinder controls stack advance;
 * this shared state controls skip, IP validation, callback policy and limit. */
typedef struct ut_push_state {
    unwindtrail_trace_fn callback;
    void *data;
    ut_callback_policy policy;
    size_t skip;
    size_t limit;
    size_t delivered;
    bool stopped;
    unwindtrail_reason_code result;
} ut_push_state;

bool ut_push_frame(ut_push_state *state, unwindtrail_context *frame);
unwindtrail_reason_code ut_push_finish(const ut_push_state *state,
                                       bool native_end);

bool ut_lookup_pc(uintptr_t ip, bool return_address, uintptr_t *pc);
bool ut_function_range(uintptr_t base, uint32_t begin_rva, uint32_t end_rva,
                       uintptr_t lookup_pc, uintptr_t *begin, uintptr_t *end);
bool ut_valid_sp(ut_limits limits, uintptr_t sp);
bool ut_valid_stack_read(ut_limits limits, uintptr_t address, size_t size);
unwindtrail_reason_code ut_walk(
    ut_step_fn step, void *state, uintptr_t initial_sp, ut_limits limits,
    size_t max_frames, unwindtrail_trace_fn callback, void *data,
    ut_callback_policy policy);

#endif
