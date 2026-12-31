// SPDX-FileCopyrightText: 2026 unwindtrail contributors
//
// SPDX-License-Identifier: MIT

#include <libstacktrail/private/internal.h>

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

void *stacktrail_alloc(struct stacktrail_state *state, size_t size,
                       stacktrail_error_callback error, void *data) {
  (void)error;
  (void)data;
  return state->allocation_available ? malloc(size) : NULL;
}

void stacktrail_free(struct stacktrail_state *state, void *mem, size_t size,
                     stacktrail_error_callback error, void *data) {
  (void)state;
  (void)size;
  (void)error;
  (void)data;
  free(mem);
}

void stacktrail_ignore_error(void *data, const char *msg, int errnum) {
  (void)data;
  (void)msg;
  (void)errnum;
}

int stacktrail_report_frame(const struct stacktrail_state *state,
                            stacktrail_full_callback cb, void *data,
                            uintptr_t pc, const char *file, int line,
                            const char *name, unsigned int discriminator,
                            int declaration) {
  if (state->moredata) {
    struct stacktrail_moredata more = {
        .stacktrail_version = 4,
        .stacktrail_data = data,
        .stacktrail_discriminator = discriminator,
        .stacktrail_decl_lineno = declaration};
    return cb(&more, pc, file, line, name);
  }
  return cb(data, pc, file, line, name);
}

/* Deterministic symbolizer substitute, deliberately not a DWARF/PDB test. */
int stacktrail_pcinfo(struct stacktrail_state *state, uintptr_t pc,
                      stacktrail_full_callback callback,
                      stacktrail_error_callback error_callback, void *data) {
  ++state->symbol_calls;
  if (state->missing_pc && pc == state->missing_pc) {
    error_callback(data, "fixture: no debug info", -1);
    return 0;
  }
  int result = stacktrail_report_frame(state, callback, data, pc, "fixture.c",
                                       10, "frame", 0, 10);
  if (!result && state->inline_pc && pc == state->inline_pc) {
    result = stacktrail_report_frame(state, callback, data, pc, "fixture.c", 20,
                                     "inline_frame", 0, 20);
  }
  return result;
}
