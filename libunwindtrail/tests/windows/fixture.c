// SPDX-FileCopyrightText: 2026 unwindtrail contributors
//
// SPDX-License-Identifier: MIT

#define TEST_FIXTURE_BUILD
#include <windows/fixture.h>

__declspec(noinline)
int fixture_invoke(fixture_callback cb, void *data)
{
    volatile int result = cb(data); /* prevents tail-call elimination */
    return result;
}
