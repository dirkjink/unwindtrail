// SPDX-FileCopyrightText: 2026 unwindtrail contributors
//
// SPDX-License-Identifier: MIT

#include <libunwindtrail/details/platform_config.h>
#include <libunwindtrail/libunwindtrail.h>
#include <libunwindtrail/private/itanium_features.h>
#include <libunwindtrail/private/walk.h>

#include <stdint.h>

/* This is the actual compiler/runtime header, NOT the project shim.
 * The compat include path belongs exclusively to consumer targets. */
#include <unwind.h>

#if LIBUNWINDTRAIL_IS(OS_WINDOWS) && !LIBUNWINDTRAIL_IS(ABI_MINGW)
#  error "libunwindtrail: on Windows, this directory is for MinGW"
#endif
#if LIBUNWINDTRAIL_IS(ABI_MINGW)
#  include <windows.h>
#endif

// In C23 enumerators have the type of their enum: without the casts GCC warns
// about comparing two enums. clang-tidy still takes them for int.
// NOLINTBEGIN(readability-redundant-casting)
static_assert((int)_URC_NO_REASON == (int)UNWINDTRAIL_NO_REASON &&
                  (int)_URC_END_OF_STACK == (int)UNWINDTRAIL_END_OF_STACK,
              "Unexpected native unwind reason codes");
#if !LIBUNWINDTRAIL_IS(CPU_ARM)
// The ARM EHABI has only _URC_FAILURE.
static_assert((int)_URC_FATAL_PHASE1_ERROR ==
                  (int)UNWINDTRAIL_FATAL_PHASE1_ERROR,
              "Unexpected native unwind reason codes");
#endif
// NOLINTEND(readability-redundant-casting)

#if LIBUNWINDTRAIL_HAVE_LSDA
static unwindtrail_ptr native_handler_data(const void *opaque) {
  /* The pointer refers to a borrowed native context that remains live
   * only inside this callback, including during a nested capture. */
  return (unwindtrail_ptr)_Unwind_GetLanguageSpecificData(
      (struct _Unwind_Context *)opaque);
}
#endif

#if LIBUNWINDTRAIL_HAVE_REGION_START
// The region that contains lookup, an address in the code of the frame.
static uintptr_t region_start(struct _Unwind_Context *native,
                              uintptr_t lookup) {
#  if LIBUNWINDTRAIL_IS(ABI_MINGW)
  // During a backtrace, _Unwind_GetRegionStart() of GCC for MinGW answers for
  // the frame before this one: it still has the table entry with which it
  // found this frame. So ask Windows.
  (void)native;
  DWORD64 base = 0;
  const RUNTIME_FUNCTION *entry =
      RtlLookupFunctionEntry(lookup, &base, nullptr);
  return entry ? (uintptr_t)(base + entry->BeginAddress) : 0;
#  else
  (void)lookup;
  return (uintptr_t)_Unwind_GetRegionStart(native);
#  endif
}
#endif

#if LIBUNWINDTRAIL_HAVE_CFA
static uintptr_t frame_address(struct _Unwind_Context *native) {
#  if LIBUNWINDTRAIL_IS(CPU_ARM)
  // _Unwind_GetCFA() of GCC for ARM works only while an exception is thrown;
  // during a backtrace it reads a variable that was never set. Elsewhere its
  // answer is the stack pointer that the frame had at the call: register 13.
  return (uintptr_t)_Unwind_GetGR(native, 13);
#  else
  return (uintptr_t)_Unwind_GetCFA(native);
#  endif
}
#endif

// Whether the unwinder ended the walk because the stack ended.
static bool native_end(const unwindtrail_push_state *state,
                       _Unwind_Reason_Code result) {
#if LIBUNWINDTRAIL_IS(CPU_ARM)
  // GCC for ARM has one result for the end of the stack, a function without
  // unwind tables and a real error: _URC_FAILURE. The first two are the end
  // on other processors as well. Only a walk without any frame is an error:
  // then the caller of the library has no tables.
  return result == _URC_END_OF_STACK ||
         (result == _URC_FAILURE && state->delivered != 0);
#else
  (void)state;
  return result == _URC_END_OF_STACK;
#endif
}

static _Unwind_Reason_Code receive_native_frame(struct _Unwind_Context *native,
                                                void *opaque) {
  unwindtrail_push_state *state = opaque;
  if (state->stopped) {
    return _URC_END_OF_STACK;
  }
  unwindtrail_context frame = {0};
  if (!native) {
    (void)unwindtrail_push_frame(state, nullptr);
    return _URC_END_OF_STACK;
  }
#if LIBUNWINDTRAIL_HAVE_IP_INFO
  int before = 0;
  frame.ip = (uintptr_t)_Unwind_GetIPInfo(native, &before);
  frame.ip_before_instruction = before != 0;
#else
  frame.ip = (uintptr_t)_Unwind_GetIP(native);
#endif

  /* Don't ask a native provider for optional context metadata for the
   * entry frame we hide, its zero-IP end marker, or an invalid PC. */
  uintptr_t lookup = 0;
  if (state->skip == 0 &&
      unwindtrail_lookup_pc(frame.ip, !frame.ip_before_instruction, &lookup)) {
#if LIBUNWINDTRAIL_HAVE_CFA
    frame.sp = frame_address(native);
#endif
#if LIBUNWINDTRAIL_HAVE_REGION_START
    frame.region_start = region_start(native, lookup);
#endif
#if LIBUNWINDTRAIL_HAVE_LSDA
    frame.handler_data = native_handler_data;
    frame.handler_state = native;
#endif
#if LIBUNWINDTRAIL_IS(CPU_X86_64)
    /* Do not call _Unwind_GetGR for arbitrary historical registers:
     * providers may abort/dereference unavailable saved locations.
     * CFA is also NOT necessarily the architectural RSP. */
    frame.registers[UNWINDTRAIL_X64_RIP] = frame.ip;
    frame.valid_registers = UINT32_C(1) << UNWINDTRAIL_X64_RIP;
#endif
  }

  /* Remember the user result in our state. Some native unwinders convert
   * any callback stop into a fatal native return; never depend on that
   * return code to recover the user's reason. */
  return unwindtrail_push_frame(state, &frame) ? _URC_NO_REASON
                                               : _URC_END_OF_STACK;
}

/* Invoke the native unwinder in EACH public entry (no helper frame and
 * no tail call). GCC/LLVM deliver their caller as the first callback.
 * Hide exactly that entry frame, leaving the public caller visible. */
#define LIBUNWINDTRAIL_BACKTRACE_BODY(selected_policy)              \
  if (!callback) {                                                  \
    return UNWINDTRAIL_FATAL_PHASE1_ERROR;                          \
  }                                                                 \
  unwindtrail_push_state state = {.callback = callback,             \
                                  .data = user_data,                \
                                  .policy = (selected_policy),      \
                                  .skip = 1,                        \
                                  .limit = UNWINDTRAIL_MAX_FRAMES}; \
  const _Unwind_Reason_Code native_result =                         \
      _Unwind_Backtrace(receive_native_frame, &state);              \
  return unwindtrail_push_finish(&state, native_end(&state, native_result))

__attribute__((noinline)) unwindtrail_reason_code
unwindtrail_backtrace(unwindtrail_trace_fn callback, void *user_data) {
  LIBUNWINDTRAIL_BACKTRACE_BODY(UNWINDTRAIL_CALLBACK_PROPAGATE);
}

__attribute__((noinline)) unwindtrail_reason_code
unwindtrail_backtrace_gcc(unwindtrail_trace_fn callback, void *user_data) {
  LIBUNWINDTRAIL_BACKTRACE_BODY(UNWINDTRAIL_CALLBACK_GCC_SEH);
}
#undef LIBUNWINDTRAIL_BACKTRACE_BODY

void *unwindtrail_find_enclosing_function(void *pc) {
#if LIBUNWINDTRAIL_HAVE_FIND_ENCLOSING
  const uintptr_t address = (uintptr_t)pc;
  if (address == 0) {
    return nullptr;
  }
#  if LIBUNWINDTRAIL_FIND_PC_BIAS
  if (address > UINTPTR_MAX - LIBUNWINDTRAIL_FIND_PC_BIAS) {
    return nullptr;
  }
#  endif
  return _Unwind_FindEnclosingFunction(
      (void *)(address + LIBUNWINDTRAIL_FIND_PC_BIAS));
#else
  (void)pc;
  return nullptr;
#endif
}

uint32_t unwindtrail_get_capabilities(void) {
  uint32_t caps = 0;
#if LIBUNWINDTRAIL_HAVE_IP_INFO
  caps |= UNWINDTRAIL_CAP_IP_INFO;
#endif
#if LIBUNWINDTRAIL_HAVE_CFA
  caps |= UNWINDTRAIL_CAP_CFA;
#endif
#if LIBUNWINDTRAIL_HAVE_REGION_START
  caps |= UNWINDTRAIL_CAP_REGION_START;
#endif
#if LIBUNWINDTRAIL_HAVE_LSDA
  caps |= UNWINDTRAIL_CAP_LSDA;
#endif
#if LIBUNWINDTRAIL_HAVE_FIND_ENCLOSING
  caps |= UNWINDTRAIL_CAP_FIND_ENCLOSING;
#endif
#if LIBUNWINDTRAIL_IS(CPU_X86_64)
  caps |= UNWINDTRAIL_CAP_X64_GR; /* RIP only */
#endif
  return caps;
}
