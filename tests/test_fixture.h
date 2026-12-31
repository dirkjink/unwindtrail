/* SPDX-License-Identifier: MIT */
#ifndef UNWINDTRAIL_TEST_FIXTURE_H
#define UNWINDTRAIL_TEST_FIXTURE_H
typedef int (*ut_fixture_callback)(void *);
#ifdef UT_FIXTURE_BUILD
#define UT_FIXTURE_API __declspec(dllexport)
#else
#define UT_FIXTURE_API __declspec(dllimport)
#endif
UT_FIXTURE_API int ut_fixture_invoke(ut_fixture_callback cb, void *data);
#endif
