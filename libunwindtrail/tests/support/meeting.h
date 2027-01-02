// SPDX-FileCopyrightText: 2026 unwindtrail contributors
//
// SPDX-License-Identifier: MIT

#pragma once

// A point where the threads of a test wait for each other, so that they are
// certainly inside a walk at the same time. MSVC compiles this file as well.

#include <libunwindtrail/details/platform_config.h>

#include <support/check.h>

#if LIBUNWINDTRAIL_IS(OS_WINDOWS)
#  include <windows.h>
#else
#  include <pthread.h>
#endif

enum { TEST_THREADS = 4 };

typedef struct test_meeting {
  unsigned waiting;
  unsigned round;
#if LIBUNWINDTRAIL_IS(OS_WINDOWS)
  SRWLOCK lock;
  CONDITION_VARIABLE complete;
#else
  // glibc defines these types in a header that programs must not include.
  // NOLINTBEGIN(misc-include-cleaner)
  pthread_mutex_t lock;
  pthread_cond_t complete;
  // NOLINTEND(misc-include-cleaner)
#endif
} test_meeting;

#if LIBUNWINDTRAIL_IS(OS_WINDOWS)
#  define TEST_MEETING_INIT \
    {.lock = SRWLOCK_INIT, .complete = CONDITION_VARIABLE_INIT}
#else
#  define TEST_MEETING_INIT \
    {.lock = PTHREAD_MUTEX_INITIALIZER, .complete = PTHREAD_COND_INITIALIZER}
#endif

// What a thread gets: its number, from 0, and the meeting of all.
typedef struct test_worker {
  unsigned number;
  test_meeting *meeting;
} test_worker;

// Returns when all TEST_THREADS threads have called it. If one never does, the
// time limit of the test in CTest ends the program.
static inline void test_meet(test_meeting *meeting) {
#if LIBUNWINDTRAIL_IS(OS_WINDOWS)
  AcquireSRWLockExclusive(&meeting->lock);
#else
  CHECK(pthread_mutex_lock(&meeting->lock) == 0);
#endif
  const unsigned round = meeting->round;
  if (++meeting->waiting == TEST_THREADS) {
    meeting->waiting = 0;
    ++meeting->round;
#if LIBUNWINDTRAIL_IS(OS_WINDOWS)
    WakeAllConditionVariable(&meeting->complete);
#else
    CHECK(pthread_cond_broadcast(&meeting->complete) == 0);
#endif
  }
  while (round == meeting->round) {
#if LIBUNWINDTRAIL_IS(OS_WINDOWS)
    CHECK(SleepConditionVariableSRW(&meeting->complete, &meeting->lock,
                                    INFINITE, 0));
#else
    CHECK(pthread_cond_wait(&meeting->complete, &meeting->lock) == 0);
#endif
  }
#if LIBUNWINDTRAIL_IS(OS_WINDOWS)
  ReleaseSRWLockExclusive(&meeting->lock);
#else
  CHECK(pthread_mutex_unlock(&meeting->lock) == 0);
#endif
}
