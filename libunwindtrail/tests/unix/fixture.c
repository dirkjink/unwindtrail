/* SPDX-License-Identifier: MIT */
typedef int (*ut_fixture_fn)(void *);

__attribute__((noinline, visibility("default")))
int ut_unix_fixture_invoke(ut_fixture_fn callback, void *data)
{
    volatile int result = callback(data);
    return result;
}
