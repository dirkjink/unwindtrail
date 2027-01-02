// SPDX-FileCopyrightText: 2026 unwindtrail contributors
//
// SPDX-License-Identifier: MIT

#pragma once

#include <libunwindtrail/libunwindtrail.h>

#include <stddef.h>
#include <stdint.h>

enum { UNWINDTRAIL_REGISTER_COUNT = 17, UNWINDTRAIL_MAX_FRAMES = 4096 };

typedef uintptr_t (*unwindtrail_handler_data_fn)(const void *);

struct unwindtrail_context {
  uintptr_t ip;
  uintptr_t sp;  // Windows cursor SP; Unix native CFA, never checked as SP
  uintptr_t region_start;
  uintptr_t registers[UNWINDTRAIL_REGISTER_COUNT];
  uint32_t valid_registers;
  bool ip_before_instruction;
  unwindtrail_handler_data_fn handler_data;
  const void *handler_state;
};

typedef enum unwindtrail_step_result {
  UNWINDTRAIL_STEP_OK,
  UNWINDTRAIL_STEP_END,
  UNWINDTRAIL_STEP_ERROR
} unwindtrail_step_result;
typedef unwindtrail_step_result (*unwindtrail_step_fn)(void *,
                                                       unwindtrail_context *);

typedef struct unwindtrail_limits {
  uintptr_t low;   // inclusive
  uintptr_t high;  // exclusive; SP itself may equal high
} unwindtrail_limits;

typedef enum unwindtrail_callback_policy {
  UNWINDTRAIL_CALLBACK_PROPAGATE,
  UNWINDTRAIL_CALLBACK_GCC
} unwindtrail_callback_policy;

// Delivers frames to the program: skip, IP validation, callback policy and
// limit. A backend whose unwinder calls back uses it directly,
// unwindtrail_walk() for one that steps.
// The callback is not null, the limit not 0: the public functions see to it.
typedef struct unwindtrail_push_state {
  unwindtrail_trace_fn callback;
  void *data;
  unwindtrail_callback_policy policy;
  size_t skip;
  size_t limit;
  size_t delivered;
  bool stopped;
  unwindtrail_reason_code result;
} unwindtrail_push_state;

bool unwindtrail_push_frame(unwindtrail_push_state *state,
                            unwindtrail_context *frame);
// The result of the walk; an error if it delivered no frame.
unwindtrail_reason_code unwindtrail_push_finish(
    const unwindtrail_push_state *state, bool native_end);

// Normalize IP for attribution, not for epilogue instruction decoding.
// False if there is no such address; *pc is 0 then.
bool unwindtrail_lookup_pc(uintptr_t ip, bool return_address, uintptr_t *pc);
// Gives the range of a function, if it is valid and contains lookup_pc. Else
// false, and *begin and *end stay unchanged.
bool unwindtrail_function_range(uintptr_t base, uint32_t begin_rva,
                                uint32_t end_rva, uintptr_t lookup_pc,
                                uintptr_t *begin, uintptr_t *end);
bool unwindtrail_valid_sp(unwindtrail_limits limits, uintptr_t sp);
bool unwindtrail_valid_stack_read(unwindtrail_limits limits, uintptr_t address,
                                  size_t size);
// Takes the frames from step() and checks that they stay on the stack.
unwindtrail_reason_code unwindtrail_walk(
    unwindtrail_step_fn step, void *state, uintptr_t initial_sp,
    unwindtrail_limits limits, size_t max_frames, unwindtrail_trace_fn callback,
    void *data, unwindtrail_callback_policy policy);
