/* SPDX-License-Identifier: MIT */
#ifndef UNWINDTRAIL_ITANIUM_COMPAT_H
#define UNWINDTRAIL_ITANIUM_COMPAT_H

/* Opt-in SOURCE compatibility for the read-only API. No reserved external
 * symbols are exported. Do not mix with a real GCC/LLVM unwind.h in a TU. */
#if !(defined(_WIN32) && defined(_MSC_VER)) && \
    !defined(__linux__) && !defined(__APPLE__) && \
    !defined(__FreeBSD__) && !defined(__OpenBSD__)
# error "Unsupported unwindtrail source-compatibility platform"
#endif

#include <unwindtrail/unwind.h>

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
/* Select the GCC SEH source conventions before including this header.
 * Default: LLVM/LSB conventions and direct callback-code propagation. */
#if defined(UNWINDTRAIL_COMPAT_GCC_SEH)
# define _Unwind_Backtrace unwindtrail_backtrace_gcc
/* GCC's SEH backend supplies an image base and no data-relative base.
 * These Windows-only extensions are intentionally not emulated on Unix. */
#if defined(_WIN32)
static inline _Unwind_Ptr unwindtrail_compat_text_base(unwindtrail_context *context)
{
    return unwindtrail_get_text_rel_base(context);
}
static inline _Unwind_Ptr unwindtrail_compat_data_base(unwindtrail_context *context)
{
    (void)context;
    return 0;
}
# define _Unwind_GetTextRelBase unwindtrail_compat_text_base
# define _Unwind_GetDataRelBase unwindtrail_compat_data_base
#endif
static inline void *unwindtrail_compat_gcc_lsda(unwindtrail_context *context)
{
    return (void *)unwindtrail_get_language_specific_data(context);
}
# define _Unwind_GetLanguageSpecificData unwindtrail_compat_gcc_lsda
#else
# define _Unwind_Backtrace unwindtrail_backtrace
static inline _Unwind_Ptr unwindtrail_compat_lsda(unwindtrail_context *context)
{
    return unwindtrail_get_language_specific_data(context);
}
# define _Unwind_GetLanguageSpecificData unwindtrail_compat_lsda
#endif
static inline _Unwind_Ptr unwindtrail_compat_ip(unwindtrail_context *context)
{
    return unwindtrail_get_ip(context);
}
static inline _Unwind_Ptr unwindtrail_compat_ip_info(unwindtrail_context *context, int *before)
{
    return unwindtrail_get_ip_info(context, before);
}
static inline _Unwind_Word unwindtrail_compat_cfa(unwindtrail_context *context)
{
    return unwindtrail_get_cfa(context);
}
static inline _Unwind_Word unwindtrail_compat_gr(unwindtrail_context *context, int reg)
{
    return unwindtrail_get_gr(context, reg);
}
static inline _Unwind_Ptr unwindtrail_compat_region(unwindtrail_context *context)
{
    return unwindtrail_get_region_start(context);
}
#define _Unwind_GetIP unwindtrail_compat_ip
#define _Unwind_GetIPInfo unwindtrail_compat_ip_info
#define _Unwind_GetCFA unwindtrail_compat_cfa
#define _Unwind_GetGR unwindtrail_compat_gr
#define _Unwind_GetRegionStart unwindtrail_compat_region
#define _Unwind_FindEnclosingFunction unwindtrail_find_enclosing_function

#endif
