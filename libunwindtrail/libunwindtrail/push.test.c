/* SPDX-License-Identifier: MIT */
#include "check.h"
#include "walk.h"
#include <string.h>

typedef struct result {
    size_t count;
    size_t stop_at;
    unwindtrail_reason_code stop_reason;
    uintptr_t last_ip;
    bool last_before;
} result;

static unwindtrail_reason_code collect(unwindtrail_context *c, void *data)
{
    result *r = data;
    int before = -1;
    r->last_ip = unwindtrail_get_ip_info(c, &before);
    r->last_before = before != 0;
    ++r->count;
    return r->count == r->stop_at ? r->stop_reason : UNWINDTRAIL_NO_REASON;
}

static ut_push_state state(result *r, size_t skip, size_t limit,
                           ut_callback_policy policy)
{
    return (ut_push_state){.callback = collect, .data = r, .policy = policy,
                          .skip = skip, .limit = limit};
}

static void test_sequence(void)
{
    result r = {0};
    ut_push_state s = state(&r, 1, 10, UT_CALLBACK_PROPAGATE);
    unwindtrail_context f = {.ip = 0x101}; /* CFA unavailable; don't invent SP. */
    CHECK(ut_push_frame(&s, &f) && r.count == 0);
    f.ip = 0x200;
    f.ip_before_instruction = true;
    CHECK(ut_push_frame(&s, &f) && r.count == 1 && r.last_before);
    CHECK(r.last_ip == 0x200);
    /* Equal CFA/IP can be legitimate; provider owns progression. */
    CHECK(ut_push_frame(&s, &f) && r.count == 2);
    f.ip = 0;
    CHECK(!ut_push_frame(&s, &f) && r.count == 2);
    CHECK(ut_push_finish(&s, false) == UNWINDTRAIL_END_OF_STACK);
    CHECK(!ut_push_frame(&s, &f));
}

static void test_stops(void)
{
    const ut_callback_policy policies[] = {UT_CALLBACK_PROPAGATE, UT_CALLBACK_GCC_SEH};
    for (size_t i = 0; i < sizeof policies / sizeof policies[0]; ++i) {
        result r = {.stop_at = 1, .stop_reason = UNWINDTRAIL_NORMAL_STOP};
        ut_push_state s = state(&r, 0, 1, policies[i]);
        unwindtrail_context f = {.ip = 0x101};
        CHECK(!ut_push_frame(&s, &f) && r.count == 1);
        CHECK(ut_push_finish(&s, false) == (i == 0
            ? UNWINDTRAIL_NORMAL_STOP : UNWINDTRAIL_FATAL_PHASE1_ERROR));
        CHECK(!ut_push_frame(&s, &f) && r.count == 1);
    }
}

static void test_limit(void)
{
    result r = {0};
    ut_push_state s = state(&r, 1, 2, UT_CALLBACK_PROPAGATE);
    unwindtrail_context f = {.ip = 0x101};
    CHECK(ut_push_frame(&s, &f) && r.count == 0);
    CHECK(ut_push_frame(&s, &f) && r.count == 1);
    CHECK(!ut_push_frame(&s, &f) && r.count == 2);
    CHECK(ut_push_finish(&s, true) == UNWINDTRAIL_FATAL_PHASE1_ERROR);
}

static void test_errors(void)
{
    result r = {0};
    ut_push_state s = state(&r, 0, 5, UT_CALLBACK_PROPAGATE);
    CHECK(ut_push_finish(&s, true) == UNWINDTRAIL_END_OF_STACK);
    CHECK(ut_push_finish(&s, false) == UNWINDTRAIL_FATAL_PHASE1_ERROR);
    unwindtrail_context f = {.ip = 1};
    CHECK(!ut_push_frame(&s, &f) && r.count == 0);
    CHECK(ut_push_finish(&s, true) == UNWINDTRAIL_FATAL_PHASE1_ERROR);
    s = state(&r, 0, 0, UT_CALLBACK_PROPAGATE);
    f.ip = 42;
    CHECK(!ut_push_frame(&s, &f) && r.count == 0);
    s = state(&r, 0, 2, UT_CALLBACK_PROPAGATE);
    CHECK(!ut_push_frame(&s, NULL) && r.count == 0);
    CHECK(!ut_push_frame(NULL, &f));
}

int main(int argc, char **argv)
{
    CHECK(argc == 2);
    if (!strcmp(argv[1], "sequence")) test_sequence();
    else if (!strcmp(argv[1], "stops")) test_stops();
    else if (!strcmp(argv[1], "limit")) test_limit();
    else if (!strcmp(argv[1], "errors")) test_errors();
    else CHECK(false);
    return 0;
}
