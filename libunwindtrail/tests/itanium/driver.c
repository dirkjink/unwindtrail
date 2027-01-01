// SPDX-FileCopyrightText: 2026 unwindtrail contributors
//
// SPDX-License-Identifier: MIT

#include <libunwindtrail/details/platform_config.h>
#include <libunwindtrail/libunwindtrail.h>

#include <support/check.h>
#include <support/itanium_system.h>

#include <stddef.h>
#include <stdint.h>

enum { CAPACITY = 128 };

typedef struct trace {
  uintptr_t ip[CAPACITY], lookup[CAPACITY], region[CAPACITY], cfa[CAPACITY];
  size_t count;
  size_t stop_at;
  unwindtrail_reason_code stop_reason;
  bool gcc;
} trace;

static unwindtrail_reason_code collect(unwindtrail_context *ctx, void *opaque) {
  trace *r = opaque;
  CHECK(r->count < CAPACITY);
  int before = -1;
  const uintptr_t ip = unwindtrail_get_ip_info(ctx, &before);
  CHECK(ip && (before == 0 || before == 1));
  CHECK(ip == unwindtrail_get_ip(ctx));
  CHECK(unwindtrail_get_ip_info(ctx, NULL) == ip);
  const uintptr_t pc = before ? ip : ip - 1;
  CHECK(pc != 0);
  const uint32_t caps = unwindtrail_get_capabilities();
  if (!(caps & UNWINDTRAIL_CAP_IP_INFO)) {
    CHECK(before == 0);
  }
  if (!(caps & UNWINDTRAIL_CAP_CFA)) {
    CHECK(unwindtrail_get_cfa(ctx) == 0);
  }
  if (!(caps & UNWINDTRAIL_CAP_REGION_START)) {
    CHECK(unwindtrail_get_region_start(ctx) == 0);
  }
  if (!(caps & UNWINDTRAIL_CAP_LSDA)) {
    CHECK(unwindtrail_get_language_specific_data(ctx) == 0);
  }
  CHECK(unwindtrail_get_text_rel_base(ctx) == 0);
  uintptr_t value = 99;
  CHECK(!unwindtrail_try_get_gr(ctx, UNWINDTRAIL_X64_RSP, &value) &&
        value == 0);
  CHECK(!unwindtrail_try_get_gr(ctx, -1, &value) && value == 0);
  CHECK(!unwindtrail_try_get_gr(ctx, 99, &value) && value == 0);
  if (caps & UNWINDTRAIL_CAP_X64_GR) {
    CHECK(unwindtrail_try_get_gr(ctx, UNWINDTRAIL_X64_RIP, &value));
    CHECK(value == ip);
  } else {
    CHECK(!unwindtrail_try_get_gr(ctx, UNWINDTRAIL_X64_RIP, &value));
  }
  r->ip[r->count] = ip;
  r->lookup[r->count] = pc;
  r->cfa[r->count] = unwindtrail_get_cfa(ctx);
  r->region[r->count++] = unwindtrail_get_region_start(ctx);
  return r->count == r->stop_at || r->count == CAPACITY ? r->stop_reason
                                                        : UNWINDTRAIL_NO_REASON;
}

typedef unwindtrail_reason_code (*capture_fn)(trace *);
__attribute__((noinline)) unwindtrail_reason_code capture_site(trace *r) {
  volatile unwindtrail_reason_code ret =
      r->gcc ? unwindtrail_backtrace_gcc(collect, r)
             : unwindtrail_backtrace(collect, r);
  return ret;
}

__attribute__((noinline)) unwindtrail_reason_code capture_outer(trace *r) {
  volatile unwindtrail_reason_code ret = capture_site(r);
  return ret;
}

static void test_basic(void) {
  trace r = {.stop_at = 2, .stop_reason = UNWINDTRAIL_NORMAL_STOP};
  CHECK(capture_outer(&r) == UNWINDTRAIL_NORMAL_STOP);
  CHECK(r.count == 2);
  const uintptr_t a =
      test_region(TEST_FUNCTION_ADDRESS(capture_fn, capture_site));
  const uintptr_t b =
      test_region(TEST_FUNCTION_ADDRESS(capture_fn, capture_outer));
  CHECK(a && b && a != b);
  const uintptr_t entry = TEST_FUNCTION_ADDRESS(capture_fn, capture_site);
  if (unwindtrail_get_capabilities() & UNWINDTRAIL_CAP_FIND_ENCLOSING) {
    const uintptr_t start =
        (uintptr_t)unwindtrail_find_enclosing_function((void *)entry);
    CHECK(start != 0 && start <= entry);
    CHECK((uintptr_t)unwindtrail_find_enclosing_function((void *)(entry + 1)) ==
          start);
#if !LIBUNWINDTRAIL_IS(OS_MACOS)
    CHECK(start == entry);
#endif
  } else {
    CHECK(unwindtrail_find_enclosing_function((void *)entry) == NULL);
  }
  CHECK(test_region(r.lookup[0]) == a);
  CHECK(test_region(r.lookup[1]) == b);
  const uint32_t caps = unwindtrail_get_capabilities();
  if (caps & UNWINDTRAIL_CAP_REGION_START) {
    // A region contains the frame's code, so it starts at or before it.
    CHECK(r.region[0] != 0 && r.region[0] <= r.lookup[0]);
    CHECK(r.region[1] != 0 && r.region[1] <= r.lookup[1]);
#if !LIBUNWINDTRAIL_IS(OS_MACOS) && !LIBUNWINDTRAIL_IS(CPU_ARM)
    // Apple's linker, and every linker for ARM, merges neighboring functions
    // with equal unwind data into one region, which then starts at the first
    // of them.
    CHECK(r.region[0] == a && r.region[1] == b);
#endif
  }
  if (caps & UNWINDTRAIL_CAP_CFA) {
    CHECK(r.cfa[0] != 0 && r.cfa[1] != 0);
    // The stack grows down, and the two frames are neighbors: the caller's
    // address is higher, but not by much. An unwinder that does not keep the
    // address up to date gives the same one for both.
    CHECK(r.cfa[1] > r.cfa[0] && r.cfa[1] - r.cfa[0] < 0x10000);
  }

  r = (trace){
      .stop_at = 2, .stop_reason = UNWINDTRAIL_NORMAL_STOP, .gcc = true};
  CHECK(capture_outer(&r) == UNWINDTRAIL_FATAL_PHASE1_ERROR);
  CHECK(r.count == 2 && test_region(r.lookup[0]) == a &&
        test_region(r.lookup[1]) == b);

  r = (trace){.stop_reason = UNWINDTRAIL_NORMAL_STOP};
  CHECK(capture_outer(&r) == UNWINDTRAIL_END_OF_STACK);
  CHECK(r.count >= 2 && r.count < CAPACITY);
  CHECK(unwindtrail_find_enclosing_function(NULL) == NULL);
  CHECK(unwindtrail_backtrace(NULL, NULL) == UNWINDTRAIL_FATAL_PHASE1_ERROR);
}

static void test_callbacks(void) {
  const unwindtrail_reason_code reasons[] = {
      UNWINDTRAIL_END_OF_STACK, UNWINDTRAIL_NORMAL_STOP,
      UNWINDTRAIL_FATAL_PHASE2_ERROR, UNWINDTRAIL_HANDLER_FOUND};
  for (size_t i = 0; i < sizeof reasons / sizeof reasons[0]; ++i) {
    trace r = {.stop_at = 1, .stop_reason = reasons[i]};
    CHECK(capture_site(&r) == reasons[i] && r.count == 1);
    r = (trace){.stop_at = 1, .stop_reason = reasons[i], .gcc = true};
    CHECK(capture_site(&r) == UNWINDTRAIL_FATAL_PHASE1_ERROR && r.count == 1);
  }
}

// Recursion is what the test needs.
// NOLINTNEXTLINE(misc-no-recursion)
__attribute__((noinline)) static unsigned recursive(unsigned depth, trace *r) {
  if (!depth) {
    CHECK(capture_site(r) == UNWINDTRAIL_NORMAL_STOP);
    return 0;
  }
  volatile unsigned result = recursive(depth - 1, r);
  return result + 1;
}

static void test_recursion(void) {
  trace r = {.stop_at = 10, .stop_reason = UNWINDTRAIL_NORMAL_STOP};
  CHECK(recursive(15, &r) == 15 && r.count == 10);
  size_t repeat = 0;
  for (size_t i = 1; i < r.count; ++i) {
    if (r.ip[i] == r.ip[i - 1]) {
      ++repeat;
    }
  }
  CHECK(repeat >= 6);
}

static unwindtrail_reason_code nested(unwindtrail_context *ctx, void *opaque) {
  unsigned *count = opaque;
  const uintptr_t ip = unwindtrail_get_ip(ctx);
  const uintptr_t cfa = unwindtrail_get_cfa(ctx);
  const uintptr_t data = unwindtrail_get_language_specific_data(ctx);
  trace inner = {.stop_at = 2, .stop_reason = UNWINDTRAIL_NORMAL_STOP};
  CHECK(capture_site(&inner) == UNWINDTRAIL_NORMAL_STOP && inner.count == 2);
  CHECK(unwindtrail_get_ip(ctx) == ip && unwindtrail_get_cfa(ctx) == cfa);
  CHECK(unwindtrail_get_language_specific_data(ctx) == data);
  ++*count;
  return UNWINDTRAIL_NORMAL_STOP;
}

static void test_reentrant(void) {
  unsigned count = 0;
  CHECK(unwindtrail_backtrace(nested, &count) == UNWINDTRAIL_NORMAL_STOP);
  CHECK(count == 1);
}

static test_thread_result TEST_THREAD_CALL thread_entry(void *arg) {
  (void)arg;
  for (unsigned i = 0; i < 32; ++i) {
    trace r = {.stop_at = 2, .stop_reason = UNWINDTRAIL_NORMAL_STOP};
    CHECK(capture_site(&r) == UNWINDTRAIL_NORMAL_STOP && r.count == 2);
  }
  return 0;
}

static void test_threads(void) { test_run_threads(thread_entry); }

typedef int (*fixture_cb)(void *);
extern int fixture_invoke(fixture_cb, void *);

__attribute__((noinline)) static int capture_fixture(void *data) {
  volatile int ret = (int)capture_site(data);
  return ret;
}

static void test_dso(void) {
  trace r = {.stop_at = 4, .stop_reason = UNWINDTRAIL_NORMAL_STOP};
  CHECK(fixture_invoke(capture_fixture, &r) == UNWINDTRAIL_NORMAL_STOP);
  // Of a frame, not of &fixture_invoke: in a program for Windows, that can be
  // the address of a jump into the library.
  const uintptr_t program =
      test_module(TEST_FUNCTION_ADDRESS(capture_fn, capture_site));
  CHECK(program != 0);
  bool seen = false;
  for (size_t i = 0; i < r.count; ++i) {
    const uintptr_t module = test_module(r.lookup[i]);
    if (module != 0 && module != program) {
      seen = true;
    }
  }
  CHECK(seen);
}

int main(void) {
  // What is tested: backtraces with the real unwinder of the system: the
  //   first frame, results of the callback, recursion, a walk within a
  //   callback, several threads, and a frame in a shared library.
  // Success criteria: the first frame is the caller of the library, each
  //   function appears where the test called it, and every query agrees with
  //   the capability bits.
  // Why it matters: unwinders differ between systems and compilers; only a
  //   real stack shows that the first frame and the optional queries are
  //   right.
  test_basic();
  test_callbacks();
  test_recursion();
  test_reentrant();
  test_threads();
  test_dso();
  return 0;
}
