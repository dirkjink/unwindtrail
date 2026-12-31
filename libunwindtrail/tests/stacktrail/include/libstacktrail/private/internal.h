// SPDX-FileCopyrightText: 2026 unwindtrail contributors
//
// SPDX-License-Identifier: MIT

#pragma once
#include <libstacktrail/stacktrail.h>  // IWYU pragma: export

/* Narrow, test-only substitutes for the non-unwind dependencies of the
 * two upstream entry points. Not an ABI-compatible Stacktrail state. */
typedef int (*fileline)(struct stacktrail_state *, uintptr_t,
                        stacktrail_full_callback, stacktrail_error_callback,
                        void *);

struct stacktrail_state {
  int file_only;
  int moredata;
  fileline fileline_fn;
  int allocation_available;
  uintptr_t inline_pc;
  uintptr_t missing_pc;
  unsigned symbol_calls;
};

static inline fileline stacktrail_load_fileline_fn(struct stacktrail_state *s) {
  return s->fileline_fn;
}

static inline void stacktrail_init_own_data(struct stacktrail_moredata *own) {
  *own = (struct stacktrail_moredata){.stacktrail_version = 4,
                                      .stacktrail_data = own};
}

static inline void *stacktrail_own_data(void *data) {
  return ((struct stacktrail_moredata *)data)->stacktrail_data;
}

void *stacktrail_alloc(struct stacktrail_state *state, size_t size,
                       stacktrail_error_callback error, void *data);
void stacktrail_free(struct stacktrail_state *state, void *mem, size_t size,
                     stacktrail_error_callback error, void *data);
void stacktrail_ignore_error(void *data, const char *msg, int errnum);
int stacktrail_report_frame(const struct stacktrail_state *state,
                            stacktrail_full_callback cb, void *data,
                            uintptr_t pc, const char *file, int line,
                            const char *name, unsigned int discriminator,
                            int declaration);
