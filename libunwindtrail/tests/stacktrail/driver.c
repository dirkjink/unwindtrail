/* SPDX-License-Identifier: MIT */
#include "check.h"
#include <libstacktrail/private/internal.h>
#include <unwindtrail/unwind.h>
#if defined(_WIN32)
# include <Windows.h>
# define UT_NOINLINE __declspec(noinline)
static uintptr_t ut_test_region(uintptr_t pc)
{
    return (uintptr_t)unwindtrail_find_enclosing_function((void *)pc);
}
#else
# include "unix_test_support.h"
# define UT_NOINLINE __attribute__((noinline))
#endif
#include <limits.h>
#include <string.h>

typedef struct result {
    uintptr_t inner, outer, first;
    unsigned count, errors;
} result;

static int receive(void *opaque, uintptr_t pc)
{
    result *r = opaque;
    CHECK(pc != 0 && r->count == 0);
    r->first = pc;
    ++r->count;
    return 47;
}

static int receive_full(void *opaque, uintptr_t pc, const char *file,
                        int line, const char *name)
{
    (void)file;
    (void)line;
    (void)name;
    return receive(opaque, pc);
}

static void error(void *opaque, const char *message, int code)
{
    result *r = opaque;
    CHECK(message != NULL && code == 0);
    ++r->errors;
}

typedef int (*call_fn)(bool, int, result *);

UT_NOINLINE
int call_api(bool full, int skip, result *r)
{
#if defined(_WIN32)
    CONTEXT context;
    RtlCaptureContext(&context);
    r->inner = ut_test_region((uintptr_t)context.Rip);
#else
    r->inner = ut_test_region(UT_TEST_ADDRESS(call_fn, call_api));
#endif
    struct stacktrail_state state = {0};
    volatile int ret = full
        ? stacktrail_full(&state, skip, receive_full, error, r)
        : stacktrail_simple(&state, skip, receive, error, r);
    return ret;
}

UT_NOINLINE
int call_outer(bool full, int skip, result *r)
{
#if defined(_WIN32)
    CONTEXT context;
    RtlCaptureContext(&context);
    r->outer = ut_test_region((uintptr_t)context.Rip);
#else
    r->outer = ut_test_region(UT_TEST_ADDRESS(call_fn, call_outer));
#endif
    volatile int ret = call_api(full, skip, r);
    return ret;
}

int main(int argc, char **argv)
{
    CHECK(argc == 2);
    const bool full = strcmp(argv[1], "full") == 0;
    CHECK(full || strcmp(argv[1], "simple") == 0);

    result r = {0};
    CHECK(call_outer(full, 0, &r) == 47);
    CHECK(r.inner && r.outer && r.inner != r.outer);
    CHECK(r.count == 1 && r.errors == 0);
    CHECK(ut_test_region(r.first) == r.inner);

    r = (result){0};
    CHECK(call_outer(full, 1, &r) == 47);
    CHECK(r.count == 1 && r.errors == 0);
    CHECK(ut_test_region(r.first) == r.outer);

    r = (result){0};
    CHECK(call_outer(full, INT_MAX, &r) == 0);
    CHECK(r.count == 0 && r.errors == 1);
    return 0;
}
