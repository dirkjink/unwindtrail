// SPDX-FileCopyrightText: 2026 unwindtrail contributors
//
// SPDX-License-Identifier: MIT

#include <libunwindtrail/private/walk.h>

#include <libunwindtrail/libunwindtrail.h>

#include <support/check.h>

#include <stddef.h>
#include <stdint.h>
#include <string.h>

typedef struct fixture {
  const unwindtrail_context *frames;
  size_t count;
  size_t index;
  unwindtrail_step_result terminal;
} fixture;

typedef struct collector {
  size_t count;
  size_t stop_at;
  unwindtrail_reason_code stop_reason;
  uintptr_t last_sp;
} collector;

static const unwindtrail_limits bounds = {0x1000, 0x9000};
static const uintptr_t initial_sp = 0x1000;

static unwindtrail_context frame(uintptr_t ip, uintptr_t sp) {
  unwindtrail_context result = {0};
  result.ip = ip;
  result.sp = sp;
  result.region_start = 0x200;
  result.image_base = 0x100;
  result.registers[UNWINDTRAIL_X64_RIP] = ip;
  result.registers[UNWINDTRAIL_X64_RSP] = sp;
  result.registers[UNWINDTRAIL_X64_RBX] = 0;
  result.valid_registers = (UINT32_C(1) << UNWINDTRAIL_X64_RIP) |
                           (UINT32_C(1) << UNWINDTRAIL_X64_RSP) |
                           (UINT32_C(1) << UNWINDTRAIL_X64_RBX);
  return result;
}

static unwindtrail_step_result mock_step(void *opaque,
                                         unwindtrail_context *output) {
  fixture *f = opaque;
  if (f->index >= f->count) {
    return f->terminal;
  }
  *output = f->frames[f->index++];
  return UNWINDTRAIL_STEP_OK;
}

static unwindtrail_reason_code collect(unwindtrail_context *ctx, void *opaque) {
  collector *c = opaque;
  CHECK(unwindtrail_get_ip(ctx) != 0);
  CHECK(unwindtrail_get_cfa(ctx) > c->last_sp);
  c->last_sp = unwindtrail_get_cfa(ctx);
  ++c->count;
  return c->stop_at == c->count ? c->stop_reason : UNWINDTRAIL_NO_REASON;
}

static void test_complete(void) {
  unwindtrail_context frames[] = {frame(0x301, 0x1010), frame(0x401, 0x1020),
                                  frame(0x501, 0x1030)};
  fixture f = {frames, 3, 0, UNWINDTRAIL_STEP_END};
  collector c = {0};
  CHECK(unwindtrail_walk(mock_step, &f, initial_sp, bounds, 10, collect, &c,
                         UNWINDTRAIL_CALLBACK_PROPAGATE) ==
        UNWINDTRAIL_END_OF_STACK);
  CHECK(c.count == 3 && f.index == 3);
}
static void test_stop(void) {
  unwindtrail_context frames[] = {frame(0x301, 0x1010), frame(0x401, 0x1020)};
  fixture f = {frames, 2, 0, UNWINDTRAIL_STEP_END};
  collector c = {0, 1, UNWINDTRAIL_NORMAL_STOP, 0};
  CHECK(unwindtrail_walk(mock_step, &f, initial_sp, bounds, 10, collect, &c,
                         UNWINDTRAIL_CALLBACK_PROPAGATE) ==
        UNWINDTRAIL_NORMAL_STOP);
  CHECK(c.count == 1 && f.index == 1);
  /* Also preserve END_OF_STACK returned by a libbacktrace-style callback. */
  f.index = 0;
  c = (collector){0, 1, UNWINDTRAIL_END_OF_STACK, 0};
  CHECK(unwindtrail_walk(mock_step, &f, initial_sp, bounds, 10, collect, &c,
                         UNWINDTRAIL_CALLBACK_PROPAGATE) ==
        UNWINDTRAIL_END_OF_STACK);
  CHECK(f.index == 1);
}
static void test_gcc_stop(void) {
  unwindtrail_context frames[] = {frame(0x301, 0x1010), frame(0x401, 0x1020)};
  const unwindtrail_reason_code reasons[] = {UNWINDTRAIL_NORMAL_STOP,
                                             UNWINDTRAIL_END_OF_STACK,
                                             UNWINDTRAIL_FATAL_PHASE2_ERROR};
  for (size_t i = 0; i < sizeof reasons / sizeof reasons[0]; ++i) {
    fixture f = {frames, 2, 0, UNWINDTRAIL_STEP_END};
    collector c = {0, 1, reasons[i], 0};
    CHECK(unwindtrail_walk(mock_step, &f, initial_sp, bounds, 10, collect, &c,
                           UNWINDTRAIL_CALLBACK_GCC_SEH) ==
          UNWINDTRAIL_FATAL_PHASE1_ERROR);
    CHECK(c.count == 1 && f.index == 1);
  }
  fixture f = {frames, 2, 0, UNWINDTRAIL_STEP_END};
  collector c = {0};
  CHECK(unwindtrail_walk(mock_step, &f, initial_sp, bounds, 10, collect, &c,
                         UNWINDTRAIL_CALLBACK_GCC_SEH) ==
        UNWINDTRAIL_END_OF_STACK);
  CHECK(c.count == 2);
  // A value outside the enum on purpose.
  // NOLINTNEXTLINE(clang-analyzer-optin.core.EnumCastOutOfRange)
  CHECK(unwindtrail_walk(mock_step, &f, initial_sp, bounds, 10, collect, &c,
                         (unwindtrail_callback_policy)99) ==
        UNWINDTRAIL_FATAL_PHASE1_ERROR);
}

static void test_pc_range(void) {
  uintptr_t pc = 0;
  uintptr_t begin = 0;
  uintptr_t end = 0;
  CHECK(unwindtrail_lookup_pc(0x1100, true, &pc) && pc == 0x10ff);
  CHECK(unwindtrail_lookup_pc(0x1100, false, &pc) && pc == 0x1100);
  CHECK(!unwindtrail_lookup_pc(0, false, &pc) && pc == 0);
  CHECK(!unwindtrail_lookup_pc(1, true, &pc) && pc == 0);
  CHECK(!unwindtrail_lookup_pc(0x1100, true, NULL));
  CHECK(unwindtrail_function_range(0x1000, 0x10, 0x100, 0x10ff, &begin, &end));
  CHECK(begin == 0x1010 && end == 0x1100);
  CHECK(!unwindtrail_function_range(0x1000, 0x10, 0x100, 0x1100, &begin, &end));
  CHECK(!unwindtrail_function_range(0x1000, 0x10, 0x100, 0x100f, &begin, &end));
  CHECK(
      !unwindtrail_function_range(0x1000, 0x100, 0x100, 0x1100, &begin, &end));
  CHECK(
      !unwindtrail_function_range(0x1000, 0x200, 0x100, 0x1100, &begin, &end));
  CHECK(!unwindtrail_function_range(UINTPTR_MAX - 0x10, 1, 0x20, UINTPTR_MAX,
                                    &begin, &end));
  CHECK(!unwindtrail_function_range(0x1000, 0x10, 0x100, 0x1010, NULL, &end));
}

typedef struct handler_fixture {
  unwindtrail_ptr address;
  unsigned calls;
} handler_fixture;
static unwindtrail_ptr mock_handler_data(const void *opaque) {
  /* The fixture is mutable; the context itself remains read-only. */
  handler_fixture *fixture = (handler_fixture *)opaque;
  ++fixture->calls;
  return fixture->address;
}
static void test_handler_data(void) {
  handler_fixture provider = {0x1234, 0};
  unwindtrail_context ctx = frame(0x301, 0x1010);
  CHECK(unwindtrail_get_language_specific_data(NULL) == 0);
  CHECK(unwindtrail_get_language_specific_data(&ctx) == 0);
  CHECK(provider.calls == 0);
  ctx.handler_data = mock_handler_data;
  ctx.handler_state = &provider;
  CHECK(unwindtrail_get_language_specific_data(&ctx) == 0x1234);
  provider.address = 0;
  CHECK(unwindtrail_get_language_specific_data(&ctx) == 0);
  CHECK(provider.calls == 2);
}

static void test_recursion(void) {
  unwindtrail_context frames[] = {frame(0x301, 0x1010), frame(0x301, 0x1020)};
  fixture f = {frames, 2, 0, UNWINDTRAIL_STEP_END};
  collector c = {0};
  CHECK(unwindtrail_walk(mock_step, &f, initial_sp, bounds, 10, collect, &c,
                         UNWINDTRAIL_CALLBACK_PROPAGATE) ==
        UNWINDTRAIL_END_OF_STACK);
  CHECK(c.count == 2);
}
static void test_bad_frames(void) {
  unwindtrail_context cases[] = {
      frame(0x301, 0x1000), /* nonprogress */
      frame(0x301, 0x0ff8), /* outside low limit */
      frame(0x301, 0x9008), /* outside high limit */
      frame(0x301, 0x1011), /* unaligned */
      frame(1, 0x1010),     /* return address would normalize to zero */
      frame(0, 0x1010)      /* invalid OK step */
  };
  for (size_t i = 0; i < sizeof cases / sizeof cases[0]; ++i) {
    fixture f = {&cases[i], 1, 0, UNWINDTRAIL_STEP_END};
    collector c = {0};
    CHECK(unwindtrail_walk(mock_step, &f, initial_sp, bounds, 10, collect, &c,
                           UNWINDTRAIL_CALLBACK_PROPAGATE) ==
          UNWINDTRAIL_FATAL_PHASE1_ERROR);
    CHECK(c.count == 0);
  }
  /* A backward step after a valid frame is rejected. */
  unwindtrail_context frames[] = {frame(0x301, 0x1020), frame(0x401, 0x1010)};
  fixture f = {frames, 2, 0, UNWINDTRAIL_STEP_END};
  collector c = {0};
  CHECK(unwindtrail_walk(mock_step, &f, initial_sp, bounds, 10, collect, &c,
                         UNWINDTRAIL_CALLBACK_PROPAGATE) ==
        UNWINDTRAIL_FATAL_PHASE1_ERROR);
  CHECK(c.count == 1);
}
static void test_terminal_and_limits(void) {
  fixture f = {NULL, 0, 0, UNWINDTRAIL_STEP_ERROR};
  collector c = {0};
  CHECK(unwindtrail_walk(mock_step, &f, initial_sp, bounds, 10, collect, &c,
                         UNWINDTRAIL_CALLBACK_PROPAGATE) ==
        UNWINDTRAIL_FATAL_PHASE1_ERROR);
  f.terminal = UNWINDTRAIL_STEP_END;
  CHECK(unwindtrail_walk(mock_step, &f, initial_sp, bounds, 10, collect, &c,
                         UNWINDTRAIL_CALLBACK_PROPAGATE) ==
        UNWINDTRAIL_END_OF_STACK);
  unwindtrail_context frames[] = {frame(0x301, 0x1010), frame(0x401, 0x1020)};
  f = (fixture){frames, 2, 0, UNWINDTRAIL_STEP_END};
  CHECK(unwindtrail_walk(mock_step, &f, initial_sp, bounds, 1, collect, &c,
                         UNWINDTRAIL_CALLBACK_PROPAGATE) ==
        UNWINDTRAIL_FATAL_PHASE1_ERROR);
  CHECK(c.count == 1 && f.index == 1);
}
static void test_null_and_bounds(void) {
  fixture f = {NULL, 0, 0, UNWINDTRAIL_STEP_END};
  collector c = {0};
  CHECK(unwindtrail_walk(NULL, &f, initial_sp, bounds, 1, collect, &c,
                         UNWINDTRAIL_CALLBACK_PROPAGATE) ==
        UNWINDTRAIL_FATAL_PHASE1_ERROR);
  CHECK(unwindtrail_walk(mock_step, &f, initial_sp, bounds, 1, NULL, NULL,
                         UNWINDTRAIL_CALLBACK_PROPAGATE) ==
        UNWINDTRAIL_FATAL_PHASE1_ERROR);
  CHECK(unwindtrail_walk(mock_step, &f, 0, bounds, 1, collect, &c,
                         UNWINDTRAIL_CALLBACK_PROPAGATE) ==
        UNWINDTRAIL_FATAL_PHASE1_ERROR);
  CHECK(unwindtrail_walk(mock_step, &f, initial_sp, bounds, 0, collect, &c,
                         UNWINDTRAIL_CALLBACK_PROPAGATE) ==
        UNWINDTRAIL_FATAL_PHASE1_ERROR);
  CHECK(!unwindtrail_valid_sp((unwindtrail_limits){5, 5}, 5));
  CHECK(unwindtrail_valid_sp(bounds, 0x9000));
  CHECK(!unwindtrail_valid_stack_read(bounds, 0x9000, 8));
  CHECK(unwindtrail_valid_stack_read(bounds, 0x8ff8, 8));
  CHECK(!unwindtrail_valid_stack_read(bounds, 0x8ff8, SIZE_MAX));
  CHECK(!unwindtrail_valid_stack_read(bounds, UINTPTR_MAX, 8));
}
static void test_accessors(void) {
  unwindtrail_context ctx = frame(0x301, 0x1010);
  int before = 42;
  CHECK(unwindtrail_get_ip_info(&ctx, &before) == 0x301 && before == 0);
  CHECK(unwindtrail_get_ip_info(&ctx, NULL) == 0x301);
  ctx.ip_before_instruction = true;
  CHECK(unwindtrail_get_ip_info(&ctx, &before) == 0x301 && before == 1);
  CHECK(unwindtrail_get_cfa(&ctx) == 0x1010);
  CHECK(unwindtrail_get_region_start(&ctx) == 0x200);
  CHECK(unwindtrail_get_text_rel_base(&ctx) == 0x100);
  CHECK(unwindtrail_get_text_rel_base(NULL) == 0);
  CHECK(unwindtrail_get_gr(&ctx, UNWINDTRAIL_X64_RIP) == 0x301);
  uintptr_t value = 123;
  CHECK(unwindtrail_try_get_gr(&ctx, UNWINDTRAIL_X64_RBX, &value) &&
        value == 0);
  CHECK(!unwindtrail_try_get_gr(&ctx, UNWINDTRAIL_X64_RAX, &value) &&
        value == 0);
  CHECK(!unwindtrail_try_get_gr(&ctx, -1, &value));
  CHECK(!unwindtrail_try_get_gr(&ctx, UNWINDTRAIL_REGISTER_COUNT, &value));
  CHECK(!unwindtrail_try_get_gr(&ctx, UNWINDTRAIL_X64_RIP, NULL));
  CHECK(!unwindtrail_try_get_gr(NULL, UNWINDTRAIL_X64_RIP, &value));
  CHECK(unwindtrail_get_ip_info(NULL, &before) == 0 && before == 0);
  CHECK(unwindtrail_get_cfa(NULL) == 0 &&
        unwindtrail_get_region_start(NULL) == 0);
}

int main(void) {
  // What is tested: the portable core of a walk: unwindtrail_walk() on
  //   frames of a mock backend, the checks of addresses and stack ranges,
  //   and every accessor of a frame.
  // Success criteria: a program receives every valid frame in order and its
  //   result comes back by the chosen policy; frames that go back, leave the
  //   stack, are unaligned or have no address end the walk with an error;
  //   accessors give zero for what a frame does not hold.
  // Why it matters: every backend relies on these checks. A missing one reads
  //   beyond the stack or loops forever on a damaged stack.
  test_complete();
  test_stop();
  test_gcc_stop();
  test_pc_range();
  test_handler_data();
  test_recursion();
  test_bad_frames();
  test_terminal_and_limits();
  test_null_and_bounds();
  test_accessors();
  return 0;
}
