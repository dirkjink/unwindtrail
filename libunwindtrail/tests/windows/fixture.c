/* SPDX-License-Identifier: MIT */
#define UT_FIXTURE_BUILD
#include "test_fixture.h"

__declspec(noinline)
int ut_fixture_invoke(ut_fixture_callback cb, void *data)
{
    volatile int result = cb(data); /* prevents tail-call elimination */
    return result;
}
