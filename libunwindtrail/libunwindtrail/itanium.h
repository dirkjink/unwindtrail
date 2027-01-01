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
/// Such programs compile unchanged, but some functions behave differently:
/// [Differences from
/// unwind.h](https://dirkjink.github.io/unwindtrail/differences/).
///
/// Define `LIBUNWINDTRAIL_ITANIUM_GCC_SEH` before the first include for the
/// conventions of GCC: a callback that stops the walk gives
/// `_URC_FATAL_PHASE1_ERROR`, and `_Unwind_GetLanguageSpecificData()` returns
/// a pointer.

#include <libunwindtrail/details/platform_config.h>
#include <libunwindtrail/libunwindtrail.h>

/// \cond INTERNAL
// The macros have the reserved names of <unwind.h>; that is the purpose of
// this header.
// NOLINTBEGIN(bugprone-reserved-identifier,readability-identifier-naming)
#define _Unwind_Reason_Code unwindtrail_reason_code
#define _Unwind_Context unwindtrail_context
#define _Unwind_Trace_Fn unwindtrail_trace_fn
#define _Unwind_Ptr unwindtrail_ptr
#define _Unwind_Word unwindtrail_word
#define _Unwind_Sword unwindtrail_sword
#define _URC_NO_REASON UNWINDTRAIL_NO_REASON
#define _URC_OK UNWINDTRAIL_NO_REASON
#define _URC_FOREIGN_EXCEPTION_CAUGHT UNWINDTRAIL_FOREIGN_EXCEPTION_CAUGHT
#define _URC_FATAL_PHASE2_ERROR UNWINDTRAIL_FATAL_PHASE2_ERROR
#define _URC_FATAL_PHASE1_ERROR UNWINDTRAIL_FATAL_PHASE1_ERROR
#define _URC_NORMAL_STOP UNWINDTRAIL_NORMAL_STOP
#define _URC_END_OF_STACK UNWINDTRAIL_END_OF_STACK
#define _URC_HANDLER_FOUND UNWINDTRAIL_HANDLER_FOUND
#define _URC_INSTALL_CONTEXT UNWINDTRAIL_INSTALL_CONTEXT
#define _URC_CONTINUE_UNWIND UNWINDTRAIL_CONTINUE_UNWIND
#if defined(LIBUNWINDTRAIL_ITANIUM_GCC_SEH)
#  define _Unwind_Backtrace unwindtrail_backtrace_gcc
/* GCC's SEH backend supplies an image base and no data-relative base.
 * Only the library's own backend for Windows offers these extensions; they
 * are intentionally not emulated on top of an <unwind.h>. */
#  if LIBUNWINDTRAIL_IS(OS_WINDOWS) && LIBUNWINDTRAIL_IS(ABI_MSVC)
static inline _Unwind_Ptr unwindtrail_itanium_text_base(
    unwindtrail_context *context) {
  return unwindtrail_get_text_rel_base(context);
}
static inline _Unwind_Ptr unwindtrail_itanium_data_base(
    unwindtrail_context *context) {
  (void)context;
  return 0;
}
#    define _Unwind_GetTextRelBase unwindtrail_itanium_text_base
#    define _Unwind_GetDataRelBase unwindtrail_itanium_data_base
#  endif
static inline void *unwindtrail_itanium_gcc_lsda(unwindtrail_context *context) {
  // A cast that C has as well.
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-cstyle-cast)
  return (void *)unwindtrail_get_language_specific_data(context);
}
#  define _Unwind_GetLanguageSpecificData unwindtrail_itanium_gcc_lsda
#else
#  define _Unwind_Backtrace unwindtrail_backtrace
static inline _Unwind_Ptr unwindtrail_itanium_lsda(
    unwindtrail_context *context) {
  return unwindtrail_get_language_specific_data(context);
}
#  define _Unwind_GetLanguageSpecificData unwindtrail_itanium_lsda
#endif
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
#define _Unwind_GetIP unwindtrail_itanium_ip
#define _Unwind_GetIPInfo unwindtrail_itanium_ip_info
#define _Unwind_GetCFA unwindtrail_itanium_cfa
#define _Unwind_GetGR unwindtrail_itanium_gr
#define _Unwind_GetRegionStart unwindtrail_itanium_region
#define _Unwind_FindEnclosingFunction unwindtrail_find_enclosing_function
// NOLINTEND(bugprone-reserved-identifier,readability-identifier-naming)
/// \endcond
