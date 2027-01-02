// SPDX-FileCopyrightText: 2026 unwindtrail contributors
//
// SPDX-License-Identifier: MIT

#include <libunwindtrail/libunwindtrail.h>
#include <libunwindtrail/private/walk.h>

#include <support/check.h>

#include <stddef.h>
#include <stdint.h>

typedef struct result {
  size_t count;
  size_t stop_at;
  unwindtrail_reason_code stop_reason;
  uintptr_t last_ip;
  bool last_before;
} result;

static unwindtrail_reason_code collect(unwindtrail_context *c, void *data) {
  result *r = data;
  int before = -1;
  r->last_ip = unwindtrail_get_ip_info(c, &before);
  r->last_before = before != 0;
  ++r->count;
  return r->count == r->stop_at ? r->stop_reason : UNWINDTRAIL_NO_REASON;
}

static unwindtrail_push_state state(result *r, size_t skip, size_t limit,
                                    unwindtrail_callback_policy policy) {
  return (unwindtrail_push_state){.callback = collect,
                                  .data = r,
                                  .policy = policy,
                                  .skip = skip,
                                  .limit = limit};
}

static void test_sequence(void) {
  result r = {0};
  unwindtrail_push_state s = state(&r, 1, 10, UNWINDTRAIL_CALLBACK_PROPAGATE);
  unwindtrail_context f = {.ip = 0x101};  // CFA unavailable; don't invent SP.
  CHECK(unwindtrail_push_frame(&s, &f) && r.count == 0);
  f.ip = 0x200;
  f.ip_before_instruction = true;
  CHECK(unwindtrail_push_frame(&s, &f) && r.count == 1 && r.last_before);
  CHECK(r.last_ip == 0x200);
  // Equal CFA/IP can be legitimate; the unwinder owns progression.
  CHECK(unwindtrail_push_frame(&s, &f) && r.count == 2);
  f = (unwindtrail_context){.ip = 0};
  CHECK(!unwindtrail_push_frame(&s, &f) && r.count == 2);
  CHECK(unwindtrail_push_finish(&s, false) == UNWINDTRAIL_END_OF_STACK);
  CHECK(!unwindtrail_push_frame(&s, &f));
}

static void test_stops(void) {
  const unwindtrail_callback_policy policies[] = {
      UNWINDTRAIL_CALLBACK_PROPAGATE, UNWINDTRAIL_CALLBACK_GCC};
  for (size_t i = 0; i < sizeof policies / sizeof policies[0]; ++i) {
    result r = {.stop_at = 1, .stop_reason = UNWINDTRAIL_NORMAL_STOP};
    unwindtrail_push_state s = state(&r, 0, 1, policies[i]);
    unwindtrail_context f = {.ip = 0x101};
    CHECK(!unwindtrail_push_frame(&s, &f) && r.count == 1);
    CHECK(unwindtrail_push_finish(&s, false) ==
          (i == 0 ? UNWINDTRAIL_NORMAL_STOP : UNWINDTRAIL_FATAL_PHASE1_ERROR));
    CHECK(!unwindtrail_push_frame(&s, &f) && r.count == 1);
  }
}

static void test_limit(void) {
  result r = {0};
  unwindtrail_push_state s = state(&r, 1, 2, UNWINDTRAIL_CALLBACK_PROPAGATE);
  unwindtrail_context f = {.ip = 0x101};
  CHECK(unwindtrail_push_frame(&s, &f) && r.count == 0);
  CHECK(unwindtrail_push_frame(&s, &f) && r.count == 1);
  CHECK(!unwindtrail_push_frame(&s, &f) && r.count == 2);
  CHECK(unwindtrail_push_finish(&s, true) == UNWINDTRAIL_FATAL_PHASE1_ERROR);
}

static void test_errors(void) {
  result r = {0};
  unwindtrail_push_state s = state(&r, 0, 5, UNWINDTRAIL_CALLBACK_PROPAGATE);
  // No frame at all: an error, also if the unwinder reports the end ...
  CHECK(unwindtrail_push_finish(&s, true) == UNWINDTRAIL_FATAL_PHASE1_ERROR);
  CHECK(unwindtrail_push_finish(&s, false) == UNWINDTRAIL_FATAL_PHASE1_ERROR);
  // ... or its end marker right after the hidden frame.
  s = state(&r, 1, 5, UNWINDTRAIL_CALLBACK_PROPAGATE);
  unwindtrail_context f = {.ip = 0x101};
  CHECK(unwindtrail_push_frame(&s, &f));
  f.ip = 0;
  CHECK(!unwindtrail_push_frame(&s, &f) && r.count == 0);
  CHECK(unwindtrail_push_finish(&s, true) == UNWINDTRAIL_FATAL_PHASE1_ERROR);
  s = state(&r, 0, 5, UNWINDTRAIL_CALLBACK_PROPAGATE);
  f.ip = 1;
  CHECK(!unwindtrail_push_frame(&s, &f) && r.count == 0);
  CHECK(unwindtrail_push_finish(&s, true) == UNWINDTRAIL_FATAL_PHASE1_ERROR);
  s = state(&r, 0, 2, UNWINDTRAIL_CALLBACK_PROPAGATE);
  CHECK(!unwindtrail_push_frame(&s, NULL) && r.count == 0);
  // A call through a null function pointer, interrupted by its signal.
  f = (unwindtrail_context){.ip = 0, .ip_before_instruction = true};
  s = state(&r, 0, 2, UNWINDTRAIL_CALLBACK_PROPAGATE);
  CHECK(!unwindtrail_push_frame(&s, &f) && r.count == 0);
  CHECK(unwindtrail_push_finish(&s, true) == UNWINDTRAIL_FATAL_PHASE1_ERROR);
}

int main(void) {
  // What is tested: unwindtrail_push_frame() and unwindtrail_push_finish(),
  //   with which a backend whose unwinder calls back delivers its frames.
  // Success criteria: the hidden entry frame is skipped, a stop or an error
  //   is final and is reported by the chosen policy, no frame follows a stop,
  //   and the limit ends the walk with an error, as does a walk without any
  //   frame.
  // Why it matters: some unwinders call back again after a stop or lose the
  //   result; the state has to keep it.
  test_sequence();
  test_stops();
  test_limit();
  test_errors();
  return 0;
}
