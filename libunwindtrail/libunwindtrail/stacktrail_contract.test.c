/* SPDX-License-Identifier: MIT */
#include "check.h"
#include "walk.h"
#include <libstacktrail/private/internal.h>
#include <limits.h>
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
    {0x101, false}, {0x201, true}, {0x301, false}
};
static const input_frame invalid[] = {
    {0x101, false}, {1, false}, {0x301, false}
};
static const input_frame zero[] = {
    {0x101, false}, {0, false}, {0x301, false}
};

static const input_frame *inputs;
static size_t input_count, index, attempts;
static ut_step_result terminal;
static unwindtrail_reason_code last_reason;

static void reset(const input_frame *frames, size_t count, ut_step_result end)
{
    inputs = frames;
    input_count = count;
    index = attempts = 0;
    terminal = end;
    last_reason = UNWINDTRAIL_NO_REASON;
}

#define RESET(frames, end) reset(frames, sizeof(frames) / sizeof((frames)[0]), end)

static ut_step_result step(void *opaque, unwindtrail_context *out)
{
    (void)opaque;
    ++attempts;
    if (index == input_count) {
        return terminal;
    }
    const input_frame *current = &inputs[index++];
    out->ip = current->ip;
    out->ip_before_instruction = current->before;
    out->sp = (uintptr_t)0x1000 + index * sizeof(uintptr_t);
    return UT_STEP_OK;
}

static unwindtrail_reason_code capture(unwindtrail_trace_fn callback, void *data,
                                     ut_callback_policy policy)
{
    last_reason = ut_walk(step, NULL, 0x1000, (ut_limits){0x1000, 0x2000},
                          UT_MAX_FRAMES, callback, data, policy);
    return last_reason;
}

unwindtrail_reason_code unwindtrail_backtrace(unwindtrail_trace_fn cb, void *data)
{
    return capture(cb, data, UT_CALLBACK_PROPAGATE);
}

unwindtrail_reason_code unwindtrail_backtrace_gcc(unwindtrail_trace_fn cb, void *data)
{
    return capture(cb, data, UT_CALLBACK_GCC_SEH);
}

typedef struct result {
    uintptr_t pc[8];
    size_t count, errors;
    size_t stop_at;
    int stop_value;
    int error_code;
} result;

static int receive(void *opaque, uintptr_t pc)
{
    result *r = opaque;
    CHECK(r->count < sizeof r->pc / sizeof r->pc[0]);
    CHECK(pc != 0);
    r->pc[r->count++] = pc;
    return r->count == r->stop_at ? r->stop_value : 0;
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
    CHECK(message != NULL);
    ++r->errors;
    r->error_code = code;
}

static void check_stop(void)
{
#if defined(UNWINDTRAIL_COMPAT_GCC_SEH)
    CHECK(last_reason == UNWINDTRAIL_FATAL_PHASE1_ERROR);
#else
    CHECK(last_reason == UNWINDTRAIL_END_OF_STACK);
#endif
}

static void test_simple(void)
{
    RESET(normal, UT_STEP_END);
    result r = {0};
    CHECK(stacktrail_simple(NULL, 0, receive, error, &r) == 0);
    CHECK(r.count == 3 && r.errors == 0);
    CHECK(r.pc[0] == 0x200 && r.pc[1] == 0x300 && r.pc[2] == 0x300);
    CHECK(last_reason == UNWINDTRAIL_END_OF_STACK && attempts == 5);

    RESET(normal, UT_STEP_END);
    r = (result){0};
    CHECK(stacktrail_simple(NULL, 1, receive, error, &r) == 0);
    CHECK(r.count == 2 && r.pc[0] == 0x300 && r.pc[1] == 0x300);

    RESET(normal, UT_STEP_END);
    r = (result){0};
    CHECK(stacktrail_simple(NULL, -1, receive, error, &r) == 0);
    CHECK(r.count == 4 && r.pc[0] == 0x100);

    RESET(normal, UT_STEP_END);
    r = (result){.stop_at = 1, .stop_value = -17};
    CHECK(stacktrail_simple(NULL, 0, receive, error, &r) == -17);
    CHECK(r.count == 1 && attempts == 2 && r.errors == 0);
    check_stop();

    RESET(normal, UT_STEP_END);
    r = (result){0};
    CHECK(stacktrail_simple(NULL, INT_MAX, receive, error, &r) == 0);
    CHECK(r.count == 0 && r.errors == 1 && r.error_code == 0);
}

static void test_ip(void)
{
    RESET(interrupted, UT_STEP_END);
    result r = {0};
    CHECK(stacktrail_simple(NULL, 0, receive, error, &r) == 0);
    CHECK(r.count == 2 && r.pc[1] == 0x300);
#if defined(UT_TEST_GETIPINFO)
    CHECK(r.pc[0] == 0x201); /* interrupted PC must not be decremented */
#else
    CHECK(r.pc[0] == 0x200); /* upstream fallback cannot distinguish it */
#endif
    RESET(invalid, UT_STEP_END);
    r = (result){0};
    CHECK(stacktrail_simple(NULL, 0, receive, error, &r) == 0);
    CHECK(r.count == 0 && r.errors == 1 && attempts == 2);
    CHECK(last_reason == UNWINDTRAIL_FATAL_PHASE1_ERROR);

    RESET(zero, UT_STEP_END);
    r = (result){0};
    CHECK(stacktrail_simple(NULL, 0, receive, error, &r) == 0);
    CHECK(r.count == 0 && r.errors == 1 && attempts == 2);

    RESET(normal, UT_STEP_ERROR);
    r = (result){0};
    CHECK(stacktrail_simple(NULL, 0, receive, error, &r) == 0);
    /* Upstream ignores the backend's final error when frames exist. */
    CHECK(last_reason == UNWINDTRAIL_FATAL_PHASE1_ERROR && r.count == 3 && r.errors == 0);
}

static void test_full(void)
{
    struct stacktrail_state state = {0};
    result r = {0};
    RESET(normal, UT_STEP_END);
    CHECK(stacktrail_full(&state, 0, receive_full, error, &r) == 0);
    CHECK(r.count == 3 && r.pc[0] == 0x200 && r.pc[2] == 0x300);
    CHECK(r.errors == 0 && state.symbol_calls == 0);

    RESET(normal, UT_STEP_END);
    r = (result){.stop_at = 1, .stop_value = 23};
    CHECK(stacktrail_full(&state, 1, receive_full, error, &r) == 23);
    CHECK(r.count == 1 && r.pc[0] == 0x300 && attempts == 3);
    check_stop();

    RESET(interrupted, UT_STEP_END);
    r = (result){0};
    CHECK(stacktrail_full(&state, 0, receive_full, error, &r) == 0);
#if defined(UT_TEST_GETIPINFO)
    CHECK(r.pc[0] == 0x201);
#else
    CHECK(r.pc[0] == 0x200);
#endif

    RESET(invalid, UT_STEP_END);
    r = (result){0};
    CHECK(stacktrail_full(&state, 0, receive_full, error, &r) == 0);
    CHECK(r.count == 0 && r.errors == 1 && attempts == 2);
    CHECK(last_reason == UNWINDTRAIL_FATAL_PHASE1_ERROR);

    RESET(zero, UT_STEP_END);
    r = (result){0};
    CHECK(stacktrail_full(&state, 0, receive_full, error, &r) == 0);
    CHECK(r.count == 0 && r.errors == 1 && attempts == 2);

    RESET(normal, UT_STEP_ERROR);
    r = (result){0};
    CHECK(stacktrail_full(&state, 0, receive_full, error, &r) == 0);
    CHECK(r.count == 3 && r.errors == 0);
    CHECK(last_reason == UNWINDTRAIL_FATAL_PHASE1_ERROR);

    RESET(normal, UT_STEP_END);
    r = (result){0};
    CHECK(stacktrail_full(&state, INT_MAX, receive_full, error, &r) == 0);
    CHECK(r.count == 0 && r.errors == 1);

    RESET(normal, UT_STEP_END);
    state.allocation_available = 1;
    state.inline_pc = 0x200;
    r = (result){.stop_at = 1, .stop_value = 9};
    CHECK(stacktrail_full(&state, 1, receive_full, error, &r) == 9);
    /* Two reports for one physical frame: skip the first inline report,
     * retain the second; the walker must not advance another frame. */
    CHECK(r.count == 1 && r.pc[0] == 0x200 && attempts == 2);
    CHECK(state.symbol_calls == 1 && r.errors == 0);
    check_stop();

    RESET(normal, UT_STEP_END);
    state.inline_pc = 0;
    state.missing_pc = 0x200;
    r = (result){0};
    CHECK(stacktrail_full(&state, 1, receive_full, error, &r) == 0);
    CHECK(r.count == 2 && r.pc[0] == 0x300 && r.errors == 0);

    RESET(normal, UT_STEP_END);
    state.file_only = 1;
    r = (result){0};
    CHECK(stacktrail_full(&state, 0, receive_full, error, &r) == 0);
    CHECK(r.count == 0 && r.errors == 1 && attempts == 0);
}

int main(int argc, char **argv)
{
    CHECK(argc == 2);
    if (!strcmp(argv[1], "simple")) test_simple();
    else if (!strcmp(argv[1], "ip")) test_ip();
    else if (!strcmp(argv[1], "full")) test_full();
    else CHECK(false);
    return 0;
}
