// SPDX-FileCopyrightText: 2026 unwindtrail contributors
//
// SPDX-License-Identifier: MIT

#include <libunwindtrail/private/walk.h>

#include <libunwindtrail/libunwindtrail.h>

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

// libFuzzer's entry point; the name is fixed by libFuzzer.
// NOLINTNEXTLINE(readability-identifier-naming)
int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

// The rest of the input, read in values of fixed size.
struct reader {
  const uint8_t *data;
  size_t size;
};

struct walk {
  struct reader input;
  unwindtrail_limits limits;
  uintptr_t last_sp;
  size_t delivered;
  size_t limit;
  bool ordered;
};

static bool read_bytes(struct reader *input, void *value, size_t size) {
  if (input->size < size) {
    return false;
  }
  memcpy(value, input->data, size);
  input->data += size;
  input->size -= size;
  return true;
}

// An address takes 8 bytes of the input on every processor, so that the corpus
// means the same with 32-bit pointers; those take the lower half.
static bool read_address(struct reader *input, uintptr_t *address) {
  uint64_t value = 0;
  if (!read_bytes(input, &value, sizeof value)) {
    return false;
  }
  *address = (uintptr_t)value;
  return true;
}

static void require(bool condition) {
  if (!condition) {
    abort();
  }
}

// A backend that reports whatever the input says.
static unwindtrail_step_result step(void *state, unwindtrail_context *frame) {
  struct walk *walk = state;
  uint8_t kind = 0;
  if (!read_bytes(&walk->input, &kind, sizeof kind)) {
    return UNWINDTRAIL_STEP_END;
  }
  if (kind == UINT8_MAX) {
    return UNWINDTRAIL_STEP_ERROR;
  }
  frame->ip_before_instruction = (kind & 1U) != 0;
  if (!read_address(&walk->input, &frame->ip) ||
      !read_address(&walk->input, &frame->sp)) {
    return UNWINDTRAIL_STEP_END;
  }
  // Most stack pointers of a random input are invalid; bring some closer.
  if ((kind & 2U) != 0) {
    frame->sp = walk->last_sp + ((frame->sp % 64) * sizeof(uintptr_t));
  }
  return UNWINDTRAIL_STEP_OK;
}

static unwindtrail_reason_code receive(unwindtrail_context *frame, void *data) {
  struct walk *walk = data;
  const uintptr_t sp = unwindtrail_get_cfa(frame);
  int before = -1;
  const uintptr_t ip = unwindtrail_get_ip_info(frame, &before);
  ++walk->delivered;
  require(walk->delivered <= walk->limit);
  require(ip != 0 && (before == 1 || ip != 1));
  if (walk->ordered) {
    require(sp > walk->last_sp && sp >= walk->limits.low &&
            sp <= walk->limits.high && sp % sizeof(uintptr_t) == 0);
  }
  walk->last_sp = sp;
  return ip % 251 == 0 ? UNWINDTRAIL_NORMAL_STOP : UNWINDTRAIL_NO_REASON;
}

static void check_ranges(struct reader input) {
  uintptr_t base = 0;
  uintptr_t pc = 0;
  uint32_t rva[2] = {0};
  if (!read_address(&input, &base) || !read_address(&input, &pc) ||
      !read_bytes(&input, rva, sizeof rva)) {
    return;
  }
  uintptr_t begin = 0;
  uintptr_t end = 0;
  if (unwindtrail_function_range(base, rva[0], rva[1], pc, &begin, &end)) {
    require(begin >= base && begin <= pc && pc < end);
  }
  const unwindtrail_limits limits = {.low = base, .high = pc};
  if (unwindtrail_valid_stack_read(limits, base + rva[0], rva[1])) {
    // The order first: beyond the upper limit, the difference wraps around.
    const uintptr_t address = base + rva[0];
    require(limits.low <= address && address <= limits.high &&
            limits.high - address >= rva[1]);
  }
}

// NOLINTNEXTLINE(readability-identifier-naming)
int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  // What is tested: the platform-independent core (unwindtrail_walk(),
  //   unwindtrail_push_frame() and the range checks) with a backend that
  //   reports arbitrary frames.
  // Success criteria: a program receives only frames with a usable address,
  //   at most as many as the limit; from unwindtrail_walk() with aligned
  //   stack pointers that rise within the stack. A range that the checks
  //   accept lies within its bounds. A walk without any frame is an error.
  // Why it matters: on a damaged stack the frames are arbitrary. These checks
  //   keep the library from reading beyond the stack or looping forever.
  const struct reader input = {.data = data, .size = size};
  check_ranges(input);

  struct walk walk = {
      .input = input,
      .limits = {.low = 0x1000, .high = 0x100000},
      .last_sp = 0x1000,
      .limit = 16,
      .ordered = true,
  };
  const unwindtrail_reason_code result =
      unwindtrail_walk(step, &walk, walk.last_sp, walk.limits, walk.limit,
                       receive, &walk, UNWINDTRAIL_CALLBACK_PROPAGATE);
  require(walk.delivered != 0 || result == UNWINDTRAIL_FATAL_PHASE1_ERROR);

  struct walk pushed = {.input = input, .limit = 16};
  unwindtrail_push_state state = {.callback = receive,
                                  .data = &pushed,
                                  .policy = UNWINDTRAIL_CALLBACK_GCC,
                                  .skip = 1,
                                  .limit = pushed.limit};
  unwindtrail_context frame = {0};
  while (step(&pushed, &frame) == UNWINDTRAIL_STEP_OK &&
         unwindtrail_push_frame(&state, &frame)) {
    frame = (unwindtrail_context){0};
  }
  require(state.delivered == pushed.delivered);
  return 0;
}
