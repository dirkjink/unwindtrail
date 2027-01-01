// SPDX-FileCopyrightText: 2026 unwindtrail contributors
//
// SPDX-License-Identifier: MIT

#include <libunwindtrail/libunwindtrail.h>
#include <libunwindtrail/private/walk.h>

#include <libstacktrail/private/internal.h>
#include <support/check.h>

#include <limits.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* Deterministic backend, but use the production walk core, accessors and
 * actual shim, and call the unmodified Stacktrail entry points. */
typedef struct input_frame {
  uintptr_t ip;
  bool before;
} input_frame;

static const input_frame normal[] = {
    {0x101, false}, /* stacktrail_simple/full itself (first callback) */
    {0x201, false}, /* caller */
    {0x301, false}, /* caller's caller */
    {0x301, false}  /* recursion: same IP, different SP */
};
static const input_frame interrupted[] = {
    {0x101, false}, {0x201, true}, {0x301, false}};
static const input_frame invalid[] = {
    {0x101, false}, {1, false}, {0x301, false}};
static const input_frame zero[] = {{0x101, false}, {0, false}, {0x301, false}};

// The entry points have no parameter for the backend, so its state is global.
// NOLINTBEGIN(cppcoreguidelines-avoid-non-const-global-variables)
static const input_frame *inputs;
static size_t input_count, next_input, attempts;
static unwindtrail_step_result terminal;
static unwindtrail_reason_code last_reason;
// NOLINTEND(cppcoreguidelines-avoid-non-const-global-variables)

static void reset(const input_frame *frames, size_t count,
                  unwindtrail_step_result end) {
  inputs = frames;
  input_count = count;
  next_input = attempts = 0;
  terminal = end;
  last_reason = UNWINDTRAIL_NO_REASON;
}

#define RESET(frames, end) \
  reset(frames, sizeof(frames) / sizeof((frames)[0]), end)

static unwindtrail_step_result step(void *opaque, unwindtrail_context *out) {
  (void)opaque;
  ++attempts;
  if (next_input == input_count) {
    return terminal;
  }
  const input_frame *current = &inputs[next_input++];
  out->ip = current->ip;
  out->ip_before_instruction = current->before;
  out->sp = (uintptr_t)0x1000 + next_input * sizeof(uintptr_t);
  return UNWINDTRAIL_STEP_OK;
}

static unwindtrail_reason_code capture(unwindtrail_trace_fn callback,
                                       void *data,
                                       unwindtrail_callback_policy policy) {
  last_reason =
      unwindtrail_walk(step, NULL, 0x1000, (unwindtrail_limits){0x1000, 0x2000},
                       UNWINDTRAIL_MAX_FRAMES, callback, data, policy);
  return last_reason;
}

unwindtrail_reason_code unwindtrail_backtrace(unwindtrail_trace_fn callback,
                                              void *user_data) {
  return capture(callback, user_data, UNWINDTRAIL_CALLBACK_PROPAGATE);
}

unwindtrail_reason_code unwindtrail_backtrace_gcc(unwindtrail_trace_fn callback,
                                                  void *user_data) {
  return capture(callback, user_data, UNWINDTRAIL_CALLBACK_GCC_SEH);
}

typedef struct result {
  uintptr_t pc[8];
  size_t count, errors;
  size_t stop_at;
  int stop_value;
  int error_code;
} result;

static int receive(void *opaque, uintptr_t pc) {
  result *r = opaque;
  CHECK(r->count < sizeof r->pc / sizeof r->pc[0]);
  CHECK(pc != 0);
  r->pc[r->count++] = pc;
  return r->count == r->stop_at ? r->stop_value : 0;
}

static int receive_full(void *opaque, uintptr_t pc, const char *file, int line,
                        const char *name) {
  (void)file;
  (void)line;
  (void)name;
  return receive(opaque, pc);
}

static void error(void *opaque, const char *message, int code) {
  result *r = opaque;
  CHECK(message != NULL);
  ++r->errors;
  r->error_code = code;
}

static void check_stop(void) {
#if defined(LIBUNWINDTRAIL_ITANIUM_GCC_SEH)
  CHECK(last_reason == UNWINDTRAIL_FATAL_PHASE1_ERROR);
#else
  CHECK(last_reason == UNWINDTRAIL_END_OF_STACK);
#endif
}

static void test_simple(void) {
  RESET(normal, UNWINDTRAIL_STEP_END);
  result r = {0};
  CHECK(stacktrail_simple(NULL, 0, receive, error, &r) == 0);
  CHECK(r.count == 3 && r.errors == 0);
  CHECK(r.pc[0] == 0x200 && r.pc[1] == 0x300 && r.pc[2] == 0x300);
  CHECK(last_reason == UNWINDTRAIL_END_OF_STACK && attempts == 5);

  RESET(normal, UNWINDTRAIL_STEP_END);
  r = (result){0};
  CHECK(stacktrail_simple(NULL, 1, receive, error, &r) == 0);
  CHECK(r.count == 2 && r.pc[0] == 0x300 && r.pc[1] == 0x300);

  RESET(normal, UNWINDTRAIL_STEP_END);
  r = (result){0};
  CHECK(stacktrail_simple(NULL, -1, receive, error, &r) == 0);
  CHECK(r.count == 4 && r.pc[0] == 0x100);

  RESET(normal, UNWINDTRAIL_STEP_END);
  r = (result){.stop_at = 1, .stop_value = -17};
  CHECK(stacktrail_simple(NULL, 0, receive, error, &r) == -17);
  CHECK(r.count == 1 && attempts == 2 && r.errors == 0);
  check_stop();

  RESET(normal, UNWINDTRAIL_STEP_END);
  r = (result){0};
  CHECK(stacktrail_simple(NULL, INT_MAX, receive, error, &r) == 0);
  CHECK(r.count == 0 && r.errors == 1 && r.error_code == 0);
}

static void test_ip(void) {
  RESET(interrupted, UNWINDTRAIL_STEP_END);
  result r = {0};
  CHECK(stacktrail_simple(NULL, 0, receive, error, &r) == 0);
  CHECK(r.count == 2 && r.pc[1] == 0x300);
#if defined(TEST_GETIPINFO)
  CHECK(r.pc[0] == 0x201); /* interrupted PC must not be decremented */
#else
  CHECK(r.pc[0] == 0x200); /* upstream fallback cannot distinguish it */
#endif
  RESET(invalid, UNWINDTRAIL_STEP_END);
  r = (result){0};
  CHECK(stacktrail_simple(NULL, 0, receive, error, &r) == 0);
  CHECK(r.count == 0 && r.errors == 1 && attempts == 2);
  CHECK(last_reason == UNWINDTRAIL_FATAL_PHASE1_ERROR);

  RESET(zero, UNWINDTRAIL_STEP_END);
  r = (result){0};
  CHECK(stacktrail_simple(NULL, 0, receive, error, &r) == 0);
  CHECK(r.count == 0 && r.errors == 1 && attempts == 2);

  RESET(normal, UNWINDTRAIL_STEP_ERROR);
  r = (result){0};
  CHECK(stacktrail_simple(NULL, 0, receive, error, &r) == 0);
  /* stacktrail reports that the trace is incomplete. */
  CHECK(last_reason == UNWINDTRAIL_FATAL_PHASE1_ERROR && r.count == 3 &&
        r.errors == 1);
}

static void test_full(void) {
  struct stacktrail_state state = {0};
  result r = {0};
  RESET(normal, UNWINDTRAIL_STEP_END);
  CHECK(stacktrail_full(&state, 0, receive_full, error, &r) == 0);
  CHECK(r.count == 3 && r.pc[0] == 0x200 && r.pc[2] == 0x300);
  CHECK(r.errors == 0 && state.symbol_calls == 0);

  RESET(normal, UNWINDTRAIL_STEP_END);
  r = (result){.stop_at = 1, .stop_value = 23};
  CHECK(stacktrail_full(&state, 1, receive_full, error, &r) == 23);
  CHECK(r.count == 1 && r.pc[0] == 0x300 && attempts == 3);
  check_stop();

  RESET(interrupted, UNWINDTRAIL_STEP_END);
  r = (result){0};
  CHECK(stacktrail_full(&state, 0, receive_full, error, &r) == 0);
#if defined(TEST_GETIPINFO)
  CHECK(r.pc[0] == 0x201);
#else
  CHECK(r.pc[0] == 0x200);
#endif

  RESET(invalid, UNWINDTRAIL_STEP_END);
  r = (result){0};
  CHECK(stacktrail_full(&state, 0, receive_full, error, &r) == 0);
  CHECK(r.count == 0 && r.errors == 1 && attempts == 2);
  CHECK(last_reason == UNWINDTRAIL_FATAL_PHASE1_ERROR);

  RESET(zero, UNWINDTRAIL_STEP_END);
  r = (result){0};
  CHECK(stacktrail_full(&state, 0, receive_full, error, &r) == 0);
  CHECK(r.count == 0 && r.errors == 1 && attempts == 2);

  RESET(normal, UNWINDTRAIL_STEP_ERROR);
  r = (result){0};
  CHECK(stacktrail_full(&state, 0, receive_full, error, &r) == 0);
  CHECK(r.count == 3 && r.errors == 1);
  CHECK(last_reason == UNWINDTRAIL_FATAL_PHASE1_ERROR);

  RESET(normal, UNWINDTRAIL_STEP_END);
  r = (result){0};
  CHECK(stacktrail_full(&state, INT_MAX, receive_full, error, &r) == 0);
  CHECK(r.count == 0 && r.errors == 1);

  RESET(normal, UNWINDTRAIL_STEP_END);
  state.allocation_available = 1;
  state.inline_pc = 0x200;
  r = (result){.stop_at = 1, .stop_value = 9};
  CHECK(stacktrail_full(&state, 1, receive_full, error, &r) == 9);
  /* Two reports for one physical frame: skip the first inline report,
   * retain the second; the walker must not advance another frame. */
  CHECK(r.count == 1 && r.pc[0] == 0x200 && attempts == 2);
  CHECK(state.symbol_calls == 1 && r.errors == 0);
  check_stop();

  RESET(normal, UNWINDTRAIL_STEP_END);
  state.inline_pc = 0;
  state.missing_pc = 0x200;
  r = (result){0};
  CHECK(stacktrail_full(&state, 1, receive_full, error, &r) == 0);
  CHECK(r.count == 2 && r.pc[0] == 0x300 && r.errors == 0);

  RESET(normal, UNWINDTRAIL_STEP_END);
  state.file_only = 1;
  r = (result){0};
  CHECK(stacktrail_full(&state, 0, receive_full, error, &r) == 0);
  CHECK(r.count == 0 && r.errors == 1 && attempts == 0);
}

int main(void) {
  // What is tested: the unchanged stacktrail_simple() and stacktrail_full()
  //   of stacktrail on the core of this library, through <unwind.h>, with a
  //   backend that reports fixed frames.
  // Success criteria: stacktrail reports the expected addresses, skips the
  //   expected number of frames, returns the result of its callback, and
  //   reports an error where no frame could be read or the walk failed later.
  // Why it matters: stacktrail relies on details of <unwind.h>: when the
  //   address is before the instruction, and what a complete, a failed and a
  //   stopped walk return. This library promises to match them.
  test_simple();
  test_ip();
  test_full();
  return 0;
}
