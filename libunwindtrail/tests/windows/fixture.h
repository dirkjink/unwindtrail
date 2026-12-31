// SPDX-FileCopyrightText: 2026 unwindtrail contributors
//
// SPDX-License-Identifier: MIT

#pragma once

typedef int (*fixture_callback)(void *);
#ifdef TEST_FIXTURE_BUILD
#  define TEST_FIXTURE_API __declspec(dllexport)
#else
#  define TEST_FIXTURE_API __declspec(dllimport)
#endif
TEST_FIXTURE_API int fixture_invoke(fixture_callback cb, void *data);
