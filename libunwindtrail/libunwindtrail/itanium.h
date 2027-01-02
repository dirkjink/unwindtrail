// SPDX-FileCopyrightText: 2026 unwindtrail contributors
//
// SPDX-License-Identifier: MIT

#pragma once

/// \file
/// \brief The read-only part of `<unwind.h>` of GCC and LLVM, as macros for
/// the functions of libunwindtrail.
///
/// The name stands for the
/// [Itanium C++ ABI](https://itanium-cxx-abi.github.io/cxx-abi/abi-eh.html),
/// which describes the core of `<unwind.h>`, not for the processor Itanium.
///
/// For programs written for `<unwind.h>`: the CMake target
/// `unwindtrail::itanium` makes `#include <unwind.h>` find this header. The
/// library defines no function with a reserved name. Do not include the
/// header together with the compiler's own `<unwind.h>`.
///
/// Such programs compile unchanged, unless they rely on the `void *` that GCC
/// declares as the result of `_Unwind_GetLanguageSpecificData()`. Some
/// functions behave differently: [Differences from
/// unwind.h](https://dirkjink.github.io/unwindtrail/differences/).

#include <libunwindtrail/libunwindtrail.h>

// The macros have the reserved names of <unwind.h>; that is the purpose of
// this header.
// NOLINTBEGIN(bugprone-reserved-identifier,readability-identifier-naming)
/// \brief Result of a callback or of a walk: ::unwindtrail_reason_code.
#define _Unwind_Reason_Code unwindtrail_reason_code
/// \brief One frame: ::unwindtrail_context.
#define _Unwind_Context unwindtrail_context
/// \brief The callback of a walk: ::unwindtrail_trace_fn.
#define _Unwind_Trace_Fn unwindtrail_trace_fn
/// \brief Address: ::unwindtrail_ptr.
#define _Unwind_Ptr unwindtrail_ptr
/// \brief Unsigned register value: ::unwindtrail_word.
#define _Unwind_Word unwindtrail_word
/// \brief Signed register value: ::unwindtrail_sword.
#define _Unwind_Sword unwindtrail_sword
/// \brief Reason code ::UNWINDTRAIL_NO_REASON.
#define _URC_NO_REASON UNWINDTRAIL_NO_REASON
/// \brief Another name of #_URC_NO_REASON: ::UNWINDTRAIL_NO_REASON.
#define _URC_OK UNWINDTRAIL_NO_REASON
/// \brief Reason code ::UNWINDTRAIL_FOREIGN_EXCEPTION_CAUGHT.
#define _URC_FOREIGN_EXCEPTION_CAUGHT UNWINDTRAIL_FOREIGN_EXCEPTION_CAUGHT
/// \brief Reason code ::UNWINDTRAIL_FATAL_PHASE2_ERROR.
#define _URC_FATAL_PHASE2_ERROR UNWINDTRAIL_FATAL_PHASE2_ERROR
/// \brief Reason code ::UNWINDTRAIL_FATAL_PHASE1_ERROR.
#define _URC_FATAL_PHASE1_ERROR UNWINDTRAIL_FATAL_PHASE1_ERROR
/// \brief Reason code ::UNWINDTRAIL_NORMAL_STOP.
#define _URC_NORMAL_STOP UNWINDTRAIL_NORMAL_STOP
/// \brief Reason code ::UNWINDTRAIL_END_OF_STACK.
#define _URC_END_OF_STACK UNWINDTRAIL_END_OF_STACK
/// \brief Reason code ::UNWINDTRAIL_HANDLER_FOUND.
#define _URC_HANDLER_FOUND UNWINDTRAIL_HANDLER_FOUND
/// \brief Reason code ::UNWINDTRAIL_INSTALL_CONTEXT.
#define _URC_INSTALL_CONTEXT UNWINDTRAIL_INSTALL_CONTEXT
/// \brief Reason code ::UNWINDTRAIL_CONTINUE_UNWIND.
#define _URC_CONTINUE_UNWIND UNWINDTRAIL_CONTINUE_UNWIND

/// \cond INTERNAL
// The functions behind the macros: with the parameter types of the originals,
// which have no const, so that pointers to them fit as well.
#ifdef __cplusplus
extern "C" {
#endif
static inline _Unwind_Ptr unwindtrail_itanium_lsda(
    unwindtrail_context *context) {
  return unwindtrail_get_language_specific_data(context);
}
static inline _Unwind_Ptr unwindtrail_itanium_ip(unwindtrail_context *context) {
  return unwindtrail_get_ip(context);
}
static inline _Unwind_Ptr unwindtrail_itanium_ip_info(
    unwindtrail_context *context, int *before) {
  return unwindtrail_get_ip_info(context, before);
}
static inline _Unwind_Word unwindtrail_itanium_cfa(
    unwindtrail_context *context) {
  return unwindtrail_get_cfa(context);
}
static inline _Unwind_Word unwindtrail_itanium_gr(unwindtrail_context *context,
                                                  int reg) {
  return unwindtrail_get_gr(context, reg);
}
static inline _Unwind_Ptr unwindtrail_itanium_region(
    unwindtrail_context *context) {
  return unwindtrail_get_region_start(context);
}
static inline void *unwindtrail_itanium_enclosing(void *pc) {
  return unwindtrail_find_enclosing_function(pc);
}
#ifdef __cplusplus
}
#endif
/// \endcond

/// \brief Walks the stack: unwindtrail_backtrace(). If the callback stops the
/// walk, its result is returned, unlike in GCC.
#define _Unwind_Backtrace unwindtrail_backtrace
/// \brief Language-specific data of a frame:
/// unwindtrail_get_language_specific_data(). The result is an `_Unwind_Ptr`, an
/// integer; GCC declares a `void *`.
#define _Unwind_GetLanguageSpecificData unwindtrail_itanium_lsda
/// \brief Instruction address of a frame: unwindtrail_get_ip().
#define _Unwind_GetIP unwindtrail_itanium_ip
/// \brief Instruction address of a frame, and whether that instruction has not
/// run yet: unwindtrail_get_ip_info().
#define _Unwind_GetIPInfo unwindtrail_itanium_ip_info
/// \brief Canonical frame address: unwindtrail_get_cfa().
#define _Unwind_GetCFA unwindtrail_itanium_cfa
/// \brief Register of a frame: unwindtrail_get_gr().
#define _Unwind_GetGR unwindtrail_itanium_gr
/// \brief Start of the code region of a frame: unwindtrail_get_region_start().
#define _Unwind_GetRegionStart unwindtrail_itanium_region
/// \brief Code region that contains an address, which is a `void *` here:
/// unwindtrail_find_enclosing_function().
#define _Unwind_FindEnclosingFunction unwindtrail_itanium_enclosing
// NOLINTEND(bugprone-reserved-identifier,readability-identifier-naming)
