// SPDX-FileCopyrightText: 2026 unwindtrail contributors
//
// SPDX-License-Identifier: MIT

#include <libunwindtrail/details/platform_config.h>

#include <libstacktrail/private/internal.h>
#include <support/check.h>

#include <stddef.h>
#include <stdint.h>
#if LIBUNWINDTRAIL_IS(OS_WINDOWS) && LIBUNWINDTRAIL_IS(ABI_MSVC)
#  include <libunwindtrail/libunwindtrail.h>

#  include <Windows.h>
#  define TEST_NOINLINE __declspec(noinline)
static uintptr_t test_region(uintptr_t pc) {
  return (uintptr_t)unwindtrail_find_enclosing_function((void *)pc);
}
#else
#  include <support/itanium_system.h>
#  define TEST_NOINLINE __attribute__((noinline))
#endif
#include <limits.h>

typedef struct result {
  uintptr_t inner, outer, first;
  unsigned count, errors;
} result;

static int receive(void *opaque, uintptr_t pc) {
  result *r = opaque;
  CHECK(pc != 0 && r->count == 0);
  r->first = pc;
  ++r->count;
  return 47;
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
  CHECK(message != NULL && code == 0);
  ++r->errors;
}

typedef int (*call_fn)(bool, int, result *);

// Not static, nor is call_outer(): dladdr() finds only exported functions.
TEST_NOINLINE
int call_api(bool full, int skip, result *r) {
#if LIBUNWINDTRAIL_IS(OS_WINDOWS) && LIBUNWINDTRAIL_IS(ABI_MSVC)
  CONTEXT context;
  RtlCaptureContext(&context);
  r->inner = test_region((uintptr_t)context.Rip);
#else
  r->inner = test_region(TEST_FUNCTION_ADDRESS(call_fn, call_api));
#endif
  struct stacktrail_state state = {0};
  volatile int ret = full
                         ? stacktrail_full(&state, skip, receive_full, error, r)
                         : stacktrail_simple(&state, skip, receive, error, r);
  return ret;
}

TEST_NOINLINE
int call_outer(bool full, int skip, result *r) {
#if LIBUNWINDTRAIL_IS(OS_WINDOWS) && LIBUNWINDTRAIL_IS(ABI_MSVC)
  CONTEXT context;
  RtlCaptureContext(&context);
  r->outer = test_region((uintptr_t)context.Rip);
#else
  r->outer = test_region(TEST_FUNCTION_ADDRESS(call_fn, call_outer));
#endif
  volatile int ret = call_api(full, skip, r);
  return ret;
}

static void test_entry_point(bool full) {
  result r = {0};
  CHECK(call_outer(full, 0, &r) == 47);
  CHECK(r.inner && r.outer && r.inner != r.outer);
  CHECK(r.count == 1 && r.errors == 0);
  CHECK(test_region(r.first) == r.inner);

  r = (result){0};
  CHECK(call_outer(full, 1, &r) == 47);
  CHECK(r.count == 1 && r.errors == 0);
  CHECK(test_region(r.first) == r.outer);

  r = (result){0};
  CHECK(call_outer(full, INT_MAX, &r) == 0);
  CHECK(r.count == 0 && r.errors == 1);
}

int main(void) {
  // What is tested: the unchanged stacktrail_simple() and stacktrail_full()
  //   of stacktrail on the real stack, through unwindtrail::itanium.
  // Success criteria: the first address lies in the function that called
  //   stacktrail, with one frame skipped in its caller; the result of the
  //   callback comes back; skipping every frame reports one error.
  // Why it matters: it shows that a real program written for <unwind.h> works
  //   with the library unchanged, against the build tree and the
  //   installation.
  test_entry_point(false);
  test_entry_point(true);
  return 0;
}
