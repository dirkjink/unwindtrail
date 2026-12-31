/* SPDX-License-Identifier: MIT */
#ifndef UNWINDTRAIL_UNWIND_H
#define UNWINDTRAIL_UNWIND_H

#include <stdbool.h>
#include <stdint.h>

#if defined(_WIN32) && !defined(UNWINDTRAIL_STATIC)
# if defined(UNWINDTRAIL_BUILD_DLL)
#  define UNWINDTRAIL_API __declspec(dllexport)
# else
#  define UNWINDTRAIL_API __declspec(dllimport)
# endif
#elif defined(__GNUC__) || defined(__clang__)
# define UNWINDTRAIL_API __attribute__((visibility("default")))
#else
# define UNWINDTRAIL_API
#endif

#ifdef __cplusplus
extern "C" {
#endif

/* Numeric values match the Itanium/GCC unwind reason codes. */
typedef enum unwindtrail_reason_code {
    UNWINDTRAIL_NO_REASON = 0,
    UNWINDTRAIL_FOREIGN_EXCEPTION_CAUGHT = 1,
    UNWINDTRAIL_FATAL_PHASE2_ERROR = 2,
    UNWINDTRAIL_FATAL_PHASE1_ERROR = 3,
    UNWINDTRAIL_NORMAL_STOP = 4,
    UNWINDTRAIL_END_OF_STACK = 5,
    UNWINDTRAIL_HANDLER_FOUND = 6,
    UNWINDTRAIL_INSTALL_CONTEXT = 7,
    UNWINDTRAIL_CONTINUE_UNWIND = 8
} unwindtrail_reason_code;

/* Pointer-sized ABI scalar types (LP64 or LLP64). */
typedef uintptr_t unwindtrail_ptr;
typedef uintptr_t unwindtrail_word;
typedef intptr_t unwindtrail_sword;

struct unwindtrail_context;
typedef struct unwindtrail_context unwindtrail_context;
typedef unwindtrail_reason_code (*unwindtrail_trace_fn)(unwindtrail_context *, void *);

/* x86-64 DWARF register numbering. Windows exposes its recoverable
 * integer registers. On Unix/x86-64 only RIP is exposed; on other Unix
 * architectures none of these x64 register IDs represents a register. */
typedef enum unwindtrail_x64_register {
    UNWINDTRAIL_X64_RAX = 0, UNWINDTRAIL_X64_RDX = 1,
    UNWINDTRAIL_X64_RCX = 2, UNWINDTRAIL_X64_RBX = 3,
    UNWINDTRAIL_X64_RSI = 4, UNWINDTRAIL_X64_RDI = 5,
    UNWINDTRAIL_X64_RBP = 6, UNWINDTRAIL_X64_RSP = 7,
    UNWINDTRAIL_X64_R8 = 8, UNWINDTRAIL_X64_R9 = 9,
    UNWINDTRAIL_X64_R10 = 10, UNWINDTRAIL_X64_R11 = 11,
    UNWINDTRAIL_X64_R12 = 12, UNWINDTRAIL_X64_R13 = 13,
    UNWINDTRAIL_X64_R14 = 14, UNWINDTRAIL_X64_R15 = 15,
    UNWINDTRAIL_X64_RIP = 16
} unwindtrail_x64_register;

/* Backend capabilities. A set bit means the corresponding query is
 * implemented by the provider; it does not guarantee data for every frame.
 * IP_INFO means the backend has an instruction-before flag, not that it
 * detects all possible signal/machine frames. */
typedef enum unwindtrail_capability {
    UNWINDTRAIL_CAP_IP_INFO = 1u << 0,
    UNWINDTRAIL_CAP_CFA = 1u << 1,
    UNWINDTRAIL_CAP_REGION_START = 1u << 2,
    UNWINDTRAIL_CAP_LSDA = 1u << 3,
    UNWINDTRAIL_CAP_FIND_ENCLOSING = 1u << 4,
    UNWINDTRAIL_CAP_X64_GR = 1u << 5,
    UNWINDTRAIL_CAP_TEXT_REL_BASE = 1u << 6
} unwindtrail_capability;

UNWINDTRAIL_API uint32_t unwindtrail_get_capabilities(void);

/* Walk the current thread. The first callback describes this function's
 * caller. Context pointers are borrowed and valid only during that callback.
 * A nonzero callback result is returned unchanged. */
UNWINDTRAIL_API unwindtrail_reason_code unwindtrail_backtrace(
    unwindtrail_trace_fn callback, void *user_data);

/* GCC SEH-style result policy on every backend: stop on any nonzero
 * callback result and return
 * UNWINDTRAIL_FATAL_PHASE1_ERROR instead of propagating the result. */
UNWINDTRAIL_API unwindtrail_reason_code unwindtrail_backtrace_gcc(
    unwindtrail_trace_fn callback, void *user_data);

/* NULL context returns zero; non-NULL context must be a live callback context.
 * IP is normally a return address; IPInfo passes through an available
 * native instruction-before flag (otherwise zero). */
UNWINDTRAIL_API uintptr_t unwindtrail_get_ip(const unwindtrail_context *context);
UNWINDTRAIL_API uintptr_t unwindtrail_get_ip_info(
    const unwindtrail_context *context, int *ip_before_instruction);

/* Windows: virtual cursor SP. Unix: native _Unwind_GetCFA result
 * when available, otherwise zero. CFA is not necessarily the CPU SP. */
UNWINDTRAIL_API uintptr_t unwindtrail_get_cfa(const unwindtrail_context *context);

/* Registers that cannot be recovered reliably are not reported as valid.
 * try_get_gr returns false and sets *value to zero on failure if non-NULL. */
UNWINDTRAIL_API bool unwindtrail_try_get_gr(
    const unwindtrail_context *context, int reg, uintptr_t *value);
UNWINDTRAIL_API uintptr_t unwindtrail_get_gr(
    const unwindtrail_context *context, int reg);

/* Unix: native language-specific data address (LSDA), if available.
 * Windows: opaque native handler data, NOT a DWARF/Itanium LSDA.
 * Zero if unavailable; never parsed by unwindtrail.
 * Validity is limited to the live callback and loaded module lifetime.
 * This query does not invoke any exception handler. */
UNWINDTRAIL_API unwindtrail_ptr unwindtrail_get_language_specific_data(
    const unwindtrail_context *context);

/* Native region start, or Windows runtime-function range start.
 * Zero/NULL means unavailable (including frames without metadata).
 * Not necessarily the beginning of a source function (e.g. split code). */
UNWINDTRAIL_API uintptr_t unwindtrail_get_region_start(
    const unwindtrail_context *context);
UNWINDTRAIL_API void *unwindtrail_find_enclosing_function(void *pc);

/* GCC SEH extension: image base associated with the function-table entry.
 * Zero when no entry is available or on Unix. Not a generic DWARF
 * text-relative base. Native LLVM implementations can abort for this query. */
UNWINDTRAIL_API unwindtrail_ptr unwindtrail_get_text_rel_base(
    const unwindtrail_context *context);

#ifdef __cplusplus
}
#endif
#endif
