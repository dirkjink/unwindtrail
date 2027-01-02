// SPDX-FileCopyrightText: 2026 unwindtrail contributors
//
// SPDX-License-Identifier: MIT

#include <libunwindtrail/libunwindtrail.h>

#include <support/check.h>
#include <support/meeting.h>
#include <windows/fixture.h>

#include <Windows.h>
#include <excpt.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <unwind.h>

enum { TRACE_CAPACITY = 256 };
typedef struct trace {
  uintptr_t ip[TRACE_CAPACITY];
  uintptr_t region[TRACE_CAPACITY];
  bool before[TRACE_CAPACITY];
  uintptr_t last_sp;
  size_t count;
  size_t stop_at;
  bool saw_fixture;
  HMODULE fixture_module;
  uintptr_t capture_region;
  test_meeting *meeting;  // if set, the first frame waits for the others
} trace;

static _Unwind_Reason_Code collect(struct _Unwind_Context *context,
                                   void *data) {
  trace *result = data;
  if (result->meeting && result->count == 0) {
    test_meet(result->meeting);
  }
  int before = -1;
  const uintptr_t ip = _Unwind_GetIPInfo(context, &before);
  const uintptr_t sp = _Unwind_GetCFA(context);
  CHECK(ip != 0 && (before == 0 || before == 1) && sp > result->last_sp);
  const uintptr_t lookup = ip - (before == 0 ? 1U : 0U);
  CHECK(ip == _Unwind_GetIP(context));
  CHECK(_Unwind_GetGR(context, UNWINDTRAIL_X64_RIP) == ip);
  CHECK(_Unwind_GetGR(context, UNWINDTRAIL_X64_RSP) == sp);
  uintptr_t value = 99;
  CHECK(!unwindtrail_try_get_gr(context, UNWINDTRAIL_X64_RAX, &value) &&
        value == 0);
  CHECK(unwindtrail_try_get_gr(context, UNWINDTRAIL_X64_RBX, &value));
  const uintptr_t start = _Unwind_GetRegionStart(context);
  if (start) {
    CHECK(start <= lookup);
    CHECK((uintptr_t)_Unwind_FindEnclosingFunction((void *)lookup) == start);
  }
  result->last_sp = sp;
  CHECK(result->count < TRACE_CAPACITY);
  result->region[result->count] = start;
  result->before[result->count] = before != 0;
  result->ip[result->count++] = ip;
  if (result->fixture_module) {
    MEMORY_BASIC_INFORMATION memory = {0};
    if (VirtualQuery((void *)lookup, &memory, sizeof memory) &&
        memory.AllocationBase == (void *)result->fixture_module) {
      result->saw_fixture = true;
    }
  }
  if (result->count == TRACE_CAPACITY ||
      (result->stop_at && result->count == result->stop_at)) {
    return _URC_NORMAL_STOP;
  }
  return _URC_NO_REASON;
}

__declspec(noinline) static _Unwind_Reason_Code capture(trace *out) {
  CONTEXT here;
  RtlCaptureContext(&here);
  out->capture_region =
      (uintptr_t)_Unwind_FindEnclosingFunction((void *)here.Rip);
  volatile _Unwind_Reason_Code result = _Unwind_Backtrace(collect, out);
  return result;
}

static void test_basic(void) {
  const uint32_t caps = unwindtrail_get_capabilities();
  const uint32_t required = UNWINDTRAIL_CAP_CFA | UNWINDTRAIL_CAP_REGION_START |
                            UNWINDTRAIL_CAP_LSDA |
                            UNWINDTRAIL_CAP_FIND_ENCLOSING |
                            UNWINDTRAIL_CAP_X64_GR;
  CHECK((caps & required) == required);
  CHECK(((caps & UNWINDTRAIL_CAP_IP_INFO) != 0) ==
        (GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "RtlVirtualUnwind2") !=
         NULL));
  trace t = {0};
  const _Unwind_Reason_Code result = capture(&t);
  CHECK(result == _URC_END_OF_STACK);
  CHECK(t.count >= 2);
  // The first reported frame is the capture() caller of _Unwind_Backtrace.
  // Its runtime function range must contain the capture function address.
  const void *first = _Unwind_FindEnclosingFunction((void *)(t.ip[0] - 1));
  CHECK(first != NULL);
  CHECK((uintptr_t)first == t.capture_region);
  CHECK(_Unwind_FindEnclosingFunction(NULL) == NULL);
  CHECK(_Unwind_Backtrace(NULL, NULL) == _URC_FATAL_PHASE1_ERROR);
}

__declspec(noinline) static _Unwind_Reason_Code capture_gcc(trace *out) {
  CONTEXT here;
  RtlCaptureContext(&here);
  out->capture_region =
      (uintptr_t)_Unwind_FindEnclosingFunction((void *)here.Rip);
  volatile _Unwind_Reason_Code result = unwindtrail_backtrace_gcc(collect, out);
  return result;
}

static void test_callbacks(void) {
  trace t = {0};
  t.stop_at = 1;
  CHECK(capture(&t) == _URC_NORMAL_STOP && t.count == 1);
  t = (trace){0};
  t.stop_at = 2;
  CHECK(capture(&t) == _URC_NORMAL_STOP && t.count == 2);
  t = (trace){0};
  t.stop_at = 1;
  CHECK(capture_gcc(&t) == _URC_FATAL_PHASE1_ERROR && t.count == 1);
  CHECK((uintptr_t)_Unwind_FindEnclosingFunction((void *)(t.ip[0] - 1)) ==
        t.capture_region);
  CHECK(unwindtrail_backtrace_gcc(NULL, NULL) == _URC_FATAL_PHASE1_ERROR);
}

// A nested walk must not change the outer callback's borrowed context.
static _Unwind_Reason_Code nested_callback(struct _Unwind_Context *ctx,
                                           void *data) {
  size_t *calls = data;
  const uintptr_t before = _Unwind_GetIP(ctx);
  trace inner = {0};
  inner.stop_at = 2;
  CHECK(capture(&inner) == _URC_NORMAL_STOP);
  CHECK(inner.count == 2 && before == _Unwind_GetIP(ctx));
  ++*calls;
  return _URC_NORMAL_STOP;
}

static void test_reentrant(void) {
  size_t calls = 0;
  CHECK(_Unwind_Backtrace(nested_callback, &calls) == _URC_NORMAL_STOP);
  CHECK(calls == 1);
}

static _Unwind_Reason_Code raising_callback(struct _Unwind_Context *ctx,
                                            void *data) {
  (void)ctx;
  const DWORD *code = data;
  RaiseException(*code, 0, 0, NULL);
  return _URC_NORMAL_STOP;
}

static void test_callback_exception(void) {
  // One of its own, and those that the library catches while it reads the
  // stack: from a callback, they have to pass as well.
  DWORD codes[] = {0xe1234567U, EXCEPTION_ACCESS_VIOLATION,
                   EXCEPTION_IN_PAGE_ERROR};
  for (size_t i = 0; i < sizeof codes / sizeof codes[0]; ++i) {
    volatile bool handled = false;
    __try {
      (void)_Unwind_Backtrace(raising_callback, &codes[i]);
    } __except (GetExceptionCode() == codes[i] ? EXCEPTION_EXECUTE_HANDLER
                                               : EXCEPTION_CONTINUE_SEARCH) {
      handled = true;
    }
    CHECK(handled);
  }
}

// Written before the access that fails; read by the test.
static uintptr_t interrupted_region;
static int *volatile invalid_address;

__declspec(noinline) static void interrupted(void) {
  CONTEXT here;
  RtlCaptureContext(&here);
  interrupted_region =
      (uintptr_t)_Unwind_FindEnclosingFunction((void *)here.Rip);
  *(volatile int *)invalid_address = 1;
}

static int capture_in_filter(trace *t) {
  (void)capture(t);
  return EXCEPTION_EXECUTE_HANDLER;
}

static void test_interrupted(void) {
  trace t = {0};
  __try {
    interrupted();
  } __except (capture_in_filter(&t)) {
  }
  CHECK(interrupted_region != 0);
  size_t at = 0;
  while (at < t.count && t.region[at] != interrupted_region) {
    ++at;
  }
  // The caller follows, so the walk crossed the frame.
  CHECK(at + 1 < t.count);
  const bool marked =
      (unwindtrail_get_capabilities() & UNWINDTRAIL_CAP_IP_INFO) != 0;
  for (size_t i = 0; i < t.count; ++i) {
    CHECK(t.before[i] == (marked && i == at));
  }
}

__declspec(noinline) static unsigned recursive(unsigned depth, trace *t) {
  if (!depth) {
    CHECK(capture(t) == (t->stop_at ? _URC_NORMAL_STOP : _URC_END_OF_STACK));
    return 0;
  }
  volatile unsigned result = recursive(depth - 1, t);
  return result + 1;
}

static void test_recursion(void) {
  trace t = {0};
  CHECK(recursive(12, &t) == 12);
  CHECK(t.count >= 13);
  size_t repetitions = 0;
  for (size_t i = 1; i < t.count; ++i) {
    if (t.ip[i] == t.ip[i - 1]) {
      ++repetitions;
    }
  }
  CHECK(repetitions >= 8);
}

// Each thread stops at another frame. In every round, all are inside a walk at
// the same time.
static DWORD WINAPI thread_entry(void *data) {
  const test_worker *worker = data;
  for (unsigned i = 0; i < 32; ++i) {
    trace t = {0};
    t.stop_at = 2 + worker->number;
    t.meeting = worker->meeting;
    CHECK(recursive(TEST_THREADS, &t) == TEST_THREADS);
    CHECK(t.count == t.stop_at);
    CHECK((uintptr_t)_Unwind_FindEnclosingFunction((void *)(t.ip[0] - 1)) ==
          t.capture_region);
  }
  return 0;
}

static void test_threads(void) {
  test_meeting meeting = TEST_MEETING_INIT;
  test_worker workers[TEST_THREADS];
  HANDLE handles[TEST_THREADS];
  for (unsigned i = 0; i < TEST_THREADS; ++i) {
    workers[i] = (test_worker){.number = i, .meeting = &meeting};
    handles[i] = CreateThread(NULL, 0, thread_entry, &workers[i], 0, NULL);
    CHECK(handles[i] != NULL);
  }
  CHECK(WaitForMultipleObjects(TEST_THREADS, handles, TRUE, 10000) ==
        WAIT_OBJECT_0);
  for (size_t i = 0; i < TEST_THREADS; ++i) {
    DWORD code = 1;
    CHECK(GetExitCodeThread(handles[i], &code) && code == 0);
    CHECK(CloseHandle(handles[i]));
  }
}

static int capture_fixture(void *data) { return (int)capture(data); }
static void test_dll(void) {
  trace t = {0};
  t.fixture_module = GetModuleHandleW(L"libunwindtrail-tests-fixture.dll");
  CHECK(t.fixture_module != NULL);
  CHECK(fixture_invoke(capture_fixture, &t) == _URC_END_OF_STACK);
  CHECK(t.saw_fixture);
}

__declspec(noinline) static void compare_reference(void) {
  trace t = {0};
  void *reference[TRACE_CAPACITY] = {0};
  CHECK(capture(&t) == _URC_END_OF_STACK);
  const USHORT count =
      CaptureStackBackTrace(0, TRACE_CAPACITY, reference, NULL);
  // Both reached the outermost frame, and not the end of their array.
  CHECK(t.count < TRACE_CAPACITY && count < TRACE_CAPACITY);
  // Different capture call sites change leading frames. From the outermost
  // frame on, at least two return addresses must be the same in both.
  size_t common = 0;
  while (common < t.count && common < count &&
         t.ip[t.count - 1 - common] ==
             (uintptr_t)reference[count - 1 - common]) {
    ++common;
  }
  CHECK(common >= 2);
}

int main(void) {
  // What is tested: backtraces on the real stack of Windows: the first
  //   frame, results of the callback, recursion, threads inside a walk at once,
  //   a walk within a callback, an exception from a callback, a walk in an
  //   exception filter, a frame in a DLL, and the comparison with
  //   CaptureStackBackTrace().
  // Success criteria: only the instruction that raised the exception is marked
  //   as interrupted; the first frame is the caller of the library, frames
  //   rise on the stack, the exception reaches the test, and both ways to
  //   capture the stack share their outermost frames.
  // Why it matters: the library drives the unwind functions of Windows
  //   itself; a mistake there shows only on a real stack.
  test_basic();
  test_callbacks();
  test_recursion();
  test_threads();
  test_reentrant();
  test_callback_exception();
  test_interrupted();
  test_dll();
  compare_reference();
  return 0;
}
