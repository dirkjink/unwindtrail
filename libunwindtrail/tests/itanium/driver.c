// SPDX-FileCopyrightText: 2026 unwindtrail contributors
//
// SPDX-License-Identifier: MIT

#include <libunwindtrail/details/platform_config.h>
#include <libunwindtrail/libunwindtrail.h>

#include <itanium/fixture.h>
#include <itanium/without_tables.h>
#include <support/check.h>
#include <support/itanium_system.h>
#include <support/meeting.h>

#include <stddef.h>
#include <stdint.h>
#if !LIBUNWINDTRAIL_IS(OS_WINDOWS) && !defined(TEST_WITHOUT_SIGNAL)
#  define TEST_SIGNAL 1
#  include <setjmp.h>
#  include <signal.h>
#  include <stdio.h>
#  include <string.h>
#endif
#if LIBUNWINDTRAIL_IS(CPU_PPC64LE)
#  include <pthread.h>
#  include <sys/mman.h>
#endif

enum { CAPACITY = 128 };

typedef struct trace {
  uintptr_t ip[CAPACITY], lookup[CAPACITY], region[CAPACITY], cfa[CAPACITY];
  size_t count;
  bool before[CAPACITY];
  size_t stop_at;
  unwindtrail_reason_code stop_reason;
  bool gcc;
  test_meeting *meeting;  // if set, the first frame waits for the others
} trace;

static unwindtrail_reason_code collect(unwindtrail_context *ctx, void *opaque) {
  trace *r = opaque;
  CHECK(r->count < CAPACITY);
  if (r->meeting && r->count == 0) {
    test_meet(r->meeting);
  }
  int before = -1;
  const uintptr_t ip = unwindtrail_get_ip_info(ctx, &before);
  CHECK(ip && (before == 0 || before == 1));
  CHECK(ip == unwindtrail_get_ip(ctx));
  CHECK(unwindtrail_get_ip_info(ctx, nullptr) == ip);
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
  r->before[r->count] = before != 0;
  r->cfa[r->count] = unwindtrail_get_cfa(ctx);
  r->region[r->count++] = unwindtrail_get_region_start(ctx);
  return r->count == r->stop_at || r->count == CAPACITY ? r->stop_reason
                                                        : UNWINDTRAIL_NO_REASON;
}

typedef unwindtrail_reason_code (*capture_fn)(trace *);

// Not static: dladdr() finds only exported functions.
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
    CHECK(unwindtrail_find_enclosing_function((void *)entry) == nullptr);
  }
  CHECK(test_region(r.lookup[0]) == a);
  CHECK(test_region(r.lookup[1]) == b);
  const uint32_t caps = unwindtrail_get_capabilities();
  if (caps & UNWINDTRAIL_CAP_REGION_START) {
    // A region contains the frame's code, so it starts at or before it. If two
    // neighbors share one, the second needs the lookup.
    const bool lookup = (caps & UNWINDTRAIL_CAP_FIND_ENCLOSING) != 0;
    for (size_t i = 0; i < r.count; ++i) {
      CHECK(r.region[i] != 0 || !lookup);
      CHECK(r.region[i] <= r.lookup[i]);
    }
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
  CHECK(unwindtrail_find_enclosing_function(nullptr) == nullptr);
  CHECK(unwindtrail_backtrace(nullptr, nullptr) ==
        UNWINDTRAIL_FATAL_PHASE1_ERROR);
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
  // The same region again is that of a recursive call: the lookup tells it
  // from a frame without unwind data.
  const uint32_t needed =
      UNWINDTRAIL_CAP_REGION_START | UNWINDTRAIL_CAP_FIND_ENCLOSING;
  if ((unwindtrail_get_capabilities() & needed) == needed) {
    for (size_t i = 0; i < r.count; ++i) {
      CHECK(r.region[i] != 0);
    }
  }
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

// Each thread stops at another frame. In every round, all are inside a walk at
// the same time.
static test_thread_result TEST_THREAD_CALL thread_entry(void *arg) {
  const test_worker *worker = arg;
  const uintptr_t site =
      test_region(TEST_FUNCTION_ADDRESS(capture_fn, capture_site));
  for (unsigned i = 0; i < 32; ++i) {
    trace r = {.stop_at = 2 + worker->number,
               .stop_reason = UNWINDTRAIL_NORMAL_STOP,
               .meeting = worker->meeting};
    CHECK(recursive(TEST_THREADS, &r) == TEST_THREADS);
    CHECK(r.count == r.stop_at);
    CHECK(test_region(r.lookup[0]) == site);
  }
  return 0;
}

static void test_threads(void) { test_run_threads(thread_entry); }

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

#if defined(TEST_SIGNAL)
typedef void (*signal_fn)(void);

// Written by the signal handler, which has no other way to the test.
// NOLINTBEGIN(cppcoreguidelines-avoid-non-const-global-variables)
static trace signal_trace;
static unwindtrail_reason_code signal_result;
static sigjmp_buf signal_return;
static struct sigaction signal_previous[3];
// NOLINTEND(cppcoreguidelines-avoid-non-const-global-variables)

static void on_trap(int number) {
  (void)number;
  signal_result = capture_site(&signal_trace);
  siglongjmp(signal_return, 1);
}

// Not static, like capture_site(). Nothing but the trap: in an optimized build
// it is the first instruction, and the address minus 1 is in another function.
__attribute__((noinline)) void interrupted(void) { __builtin_trap(); }

__attribute__((noinline)) void interrupted_outer(void) { interrupted(); }

static void test_signal(void) {
  // Processors differ in the signal of a trap.
  static const int signals[] = {SIGILL, SIGTRAP, SIGABRT};
  struct sigaction action;
  memset(&action, 0, sizeof action);
  action.sa_handler = on_trap;
  CHECK(sigemptyset(&action.sa_mask) == 0);
  static_assert(sizeof signal_previous / sizeof signal_previous[0] ==
                sizeof signals / sizeof signals[0]);
  // The handler jumps back into this function, so it is installed only while
  // the target of the jump is valid.
  if (sigsetjmp(signal_return, 1) == 0) {
    for (size_t i = 0; i < sizeof signals / sizeof signals[0]; ++i) {
      CHECK(sigaction(signals[i], &action, &signal_previous[i]) == 0);
    }
    interrupted_outer();
  }
  for (size_t i = 0; i < sizeof signals / sizeof signals[0]; ++i) {
    CHECK(sigaction(signals[i], &signal_previous[i], nullptr) == 0);
  }
  const uintptr_t inner =
      test_region(TEST_FUNCTION_ADDRESS(signal_fn, interrupted));
  const uintptr_t outer =
      test_region(TEST_FUNCTION_ADDRESS(signal_fn, interrupted_outer));
  CHECK(inner && outer && inner != outer);
  CHECK(signal_trace.count >= 2);
  // By the address itself: if the unwinder does not mark it, the address minus
  // 1 can be in another function.
  size_t at = 0;
  while (at < signal_trace.count && test_region(signal_trace.ip[at]) != inner) {
    ++at;
  }
#  if LIBUNWINDTRAIL_IS(OS_MACOS) || LIBUNWINDTRAIL_IS(OS_OPENBSD) || \
      LIBUNWINDTRAIL_IS(CPU_ARM)
  // These unwinders can end at the handler: nothing describes the frame that
  // the system puts below it.
  if (at == signal_trace.count) {
    printf("note: the unwinder ends at the signal handler\n");
    return;
  }
#  endif
  CHECK(at + 1 < signal_trace.count);
  CHECK(test_region(signal_trace.lookup[at + 1]) == outer);
  CHECK(signal_result == UNWINDTRAIL_END_OF_STACK);
#  if !LIBUNWINDTRAIL_IS(OS_MACOS) && !LIBUNWINDTRAIL_IS(CPU_ARM)
  if (unwindtrail_get_capabilities() & UNWINDTRAIL_CAP_IP_INFO) {
    for (size_t i = 0; i < signal_trace.count; ++i) {
      CHECK(signal_trace.before[i] == (i == at));
    }
  }
#  endif
}
#endif

static void test_without_tables(void) {
  trace r = {.stop_reason = UNWINDTRAIL_NORMAL_STOP};
  const unwindtrail_reason_code result = capture_without_tables(collect, &r);
  if (r.count == 0) {
    CHECK(result == UNWINDTRAIL_FATAL_PHASE1_ERROR);
    return;
  }
  // The unwinder of GCC reports the function and ends there. Some compilers
  // write tables in spite of the options; then the walk is a normal one.
  CHECK(!LIBUNWINDTRAIL_IS(CPU_ARM));
  // Only GCC for POWER tells such an end from that of the stack.
  CHECK(result == UNWINDTRAIL_END_OF_STACK ||
        (LIBUNWINDTRAIL_IS(CPU_PPC64LE) &&
         result == UNWINDTRAIL_FATAL_PHASE1_ERROR));
  if ((unwindtrail_get_capabilities() & UNWINDTRAIL_CAP_FIND_ENCLOSING) &&
      !unwindtrail_find_enclosing_function((void *)r.lookup[0])) {
    CHECK(r.count == 1);
  }
  // A walk that ends at the function found no tables for it. That does not
  // depend on the lookup, which the library may not have.
  if (r.count == 1) {
    CHECK(r.region[0] == 0);
  }
}

#if LIBUNWINDTRAIL_IS(CPU_PPC64LE)
// At a frame without unwind data, GCC for POWER takes the state of the walk for
// a structure of glibc and writes through its first word if the third equals
// the CFA of the frame. Bytes that the library forgot to set can be the upper
// half of an address: then this happens at a CFA that is a multiple of 4 GiB.
// So this stack contains such an address, and its old contents are that
// address.
static const uintptr_t stack_boundary = UINT64_C(64) << 32;
enum { STACK_BELOW = 1 << 20, STACK_ABOVE = 1 << 18, STACK_OLD_WORDS = 1024 };

__attribute__((noinline)) static void fill_stack(void) {
  volatile uintptr_t old[STACK_OLD_WORDS];
  for (size_t i = 0; i < STACK_OLD_WORDS; ++i) {
    old[i] = stack_boundary;
  }
  CHECK(old[0] == stack_boundary);
}

static unwindtrail_reason_code count_frame(unwindtrail_context *ctx,
                                           void *opaque) {
  (void)ctx;
  ++*(size_t *)opaque;
  return UNWINDTRAIL_NO_REASON;
}

// Walks with the stack pointer lowered by size bytes.
__attribute__((noinline)) static void capture_below(size_t size) {
  volatile char *gap = __builtin_alloca(size);
  gap[0] = 0;
  size_t count = 0;
  fill_stack();
  const unwindtrail_reason_code result =
      capture_without_tables(count_frame, &count);
  CHECK(result == UNWINDTRAIL_END_OF_STACK ||
        result == UNWINDTRAIL_FATAL_PHASE1_ERROR);
  CHECK(count != 0 || result == UNWINDTRAIL_FATAL_PHASE1_ERROR);
  gap[0] = 1;
}

static void *walk_at_boundary(void *unused) {
  const uintptr_t here = (uintptr_t)__builtin_frame_address(0);
  CHECK(here > stack_boundary + 4096);
  // The size of the frames in between depends on the compiler, so try every
  // aligned position around the boundary.
  const size_t distance = here - stack_boundary;
  for (size_t size = distance - 2048; size <= distance + 512; size += 16) {
    capture_below(size);
  }
  return unused;
}

static void test_stack_boundary(void) {
  const size_t size = (size_t)STACK_BELOW + STACK_ABOVE;
  void *const wanted = (void *)(stack_boundary - STACK_BELOW);
  // Without MAP_FIXED, the address is only a wish, but nothing is replaced.
  void *stack = mmap(wanted, size, PROT_READ | PROT_WRITE,
                     MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  CHECK(stack == wanted);
  pthread_attr_t attributes;
  CHECK(pthread_attr_init(&attributes) == 0);
  CHECK(pthread_attr_setstack(&attributes, stack, size) == 0);
  pthread_t thread;
  CHECK(pthread_create(&thread, &attributes, walk_at_boundary, nullptr) == 0);
  CHECK(pthread_join(thread, nullptr) == 0);
  CHECK(pthread_attr_destroy(&attributes) == 0);
  CHECK(munmap(stack, size) == 0);
}
#endif

int main(void) {
  // What is tested: backtraces with the real unwinder of the system: the
  //   first frame, results of the callback, recursion, a walk within a
  //   callback, several threads inside a walk at once, a frame in a shared
  //   library, a walk in a signal handler, and a caller without unwind tables,
  //   on POWER also at a stack address that is a multiple of 4 GiB.
  // Success criteria: the first frame is the caller of the library, each
  //   function appears where the test called it, and every query agrees with
  //   the capability bits. Only the address of the interrupted function is
  //   reported as one before the instruction, and its caller follows. A
  //   walk without any frame is an error, and a frame without tables has no
  //   region.
  // Why it matters: unwinders differ between systems and compilers; only a
  //   real stack shows that the first frame and the optional queries are
  //   right. With a wrong mark on an interrupted address, a crash report names
  //   the wrong line; with a wrong result, an empty trace counts as complete.
  test_basic();
  test_callbacks();
  test_recursion();
  test_reentrant();
  test_threads();
  test_dso();
#if defined(TEST_SIGNAL)
  test_signal();
#endif
  test_without_tables();
#if LIBUNWINDTRAIL_IS(CPU_PPC64LE)
  test_stack_boundary();
#endif
  return 0;
}
