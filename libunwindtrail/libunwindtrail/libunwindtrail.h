// SPDX-FileCopyrightText: 2026 unwindtrail contributors
//
// SPDX-License-Identifier: MIT

#pragma once

/// \file
/// \brief Backtraces of the current thread, and what is known of each frame.
///
/// "Windows" in this file means MSVC and clang-cl; with MinGW the library uses
/// the unwinder of the compiler, as on Unix.
///
/// Each function names its original in `<unwind.h>`, with a link to the Linux
/// Standard Base (LSB), which specifies it, and the differences from it. All
/// functions that take a context accept null, which the originals do not. All
/// differences on one page:
/// [Differences from
/// unwind.h](https://dirkjink.github.io/unwindtrail/differences/).

#include <libunwindtrail/export.h>

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/// \brief Result of a callback or of a walk, with the values of the Itanium
/// C++ ABI and GCC.
typedef enum unwindtrail_reason_code {
  /// Continue the walk.
  UNWINDTRAIL_NO_REASON = 0,
  /// Defined by the ABI, never returned by the library itself.
  UNWINDTRAIL_FOREIGN_EXCEPTION_CAUGHT = 1,
  /// Defined by the ABI, never returned by the library itself.
  UNWINDTRAIL_FATAL_PHASE2_ERROR = 2,
  /// The walk failed, or its arguments are not valid.
  UNWINDTRAIL_FATAL_PHASE1_ERROR = 3,
  /// For a callback that stops the walk.
  UNWINDTRAIL_NORMAL_STOP = 4,
  /// The walk reached the end of the stack.
  UNWINDTRAIL_END_OF_STACK = 5,
  /// Defined by the ABI, never returned by the library itself.
  UNWINDTRAIL_HANDLER_FOUND = 6,
  /// Defined by the ABI, never returned by the library itself.
  UNWINDTRAIL_INSTALL_CONTEXT = 7,
  /// Defined by the ABI, never returned by the library itself.
  UNWINDTRAIL_CONTINUE_UNWIND = 8
} unwindtrail_reason_code;

/// \brief Address, as wide as a pointer.
typedef uintptr_t unwindtrail_ptr;
/// \brief Unsigned register value, as wide as a pointer.
typedef uintptr_t unwindtrail_word;
/// \brief Signed register value, as wide as a pointer.
typedef intptr_t unwindtrail_sword;

struct unwindtrail_context;
/// \brief One frame. Valid only during the callback that receives it.
typedef struct unwindtrail_context unwindtrail_context;

/// \brief Receives each frame, the innermost first. Any result other than
/// ::UNWINDTRAIL_NO_REASON stops the walk.
typedef unwindtrail_reason_code (*unwindtrail_trace_fn)(
    unwindtrail_context *context, void *user_data);

/// \brief Registers of x86-64 with their DWARF numbers.
///
/// Windows reports the registers it can recover. Unix reports only
/// ::UNWINDTRAIL_X64_RIP, and on other processors none.
typedef enum unwindtrail_x64_register {
  /// Register RAX.
  UNWINDTRAIL_X64_RAX = 0,
  /// Register RDX.
  UNWINDTRAIL_X64_RDX = 1,
  /// Register RCX.
  UNWINDTRAIL_X64_RCX = 2,
  /// Register RBX.
  UNWINDTRAIL_X64_RBX = 3,
  /// Register RSI.
  UNWINDTRAIL_X64_RSI = 4,
  /// Register RDI.
  UNWINDTRAIL_X64_RDI = 5,
  /// Register RBP.
  UNWINDTRAIL_X64_RBP = 6,
  /// Register RSP.
  UNWINDTRAIL_X64_RSP = 7,
  /// Register R8.
  UNWINDTRAIL_X64_R8 = 8,
  /// Register R9.
  UNWINDTRAIL_X64_R9 = 9,
  /// Register R10.
  UNWINDTRAIL_X64_R10 = 10,
  /// Register R11.
  UNWINDTRAIL_X64_R11 = 11,
  /// Register R12.
  UNWINDTRAIL_X64_R12 = 12,
  /// Register R13.
  UNWINDTRAIL_X64_R13 = 13,
  /// Register R14.
  UNWINDTRAIL_X64_R14 = 14,
  /// Register R15.
  UNWINDTRAIL_X64_R15 = 15,
  /// Register RIP.
  UNWINDTRAIL_X64_RIP = 16
} unwindtrail_x64_register;

/// \brief Bits of unwindtrail_get_capabilities(). A bit says that the
/// unwinder answers the query, not that it has data for every frame.
typedef enum unwindtrail_capability {
  /// unwindtrail_get_ip_info() recognizes interrupted instructions, as far
  /// as the unwinder does.
  UNWINDTRAIL_CAP_IP_INFO = 1U << 0,
  /// unwindtrail_get_cfa()
  UNWINDTRAIL_CAP_CFA = 1U << 1,
  /// unwindtrail_get_region_start()
  UNWINDTRAIL_CAP_REGION_START = 1U << 2,
  /// unwindtrail_get_language_specific_data()
  UNWINDTRAIL_CAP_LSDA = 1U << 3,
  /// unwindtrail_find_enclosing_function()
  UNWINDTRAIL_CAP_FIND_ENCLOSING = 1U << 4,
  /// unwindtrail_get_gr() knows at least one register of x86-64.
  UNWINDTRAIL_CAP_X64_GR = 1U << 5
} unwindtrail_capability;

/// \brief Tells which queries the unwinder of this system answers.
/// \return a combination of the bits of ::unwindtrail_capability
/// \par Original
/// None: `<unwind.h>` has no such query.
LIBUNWINDTRAIL_EXPORT uint32_t unwindtrail_get_capabilities(void);

/// \brief Walks the stack of the current thread. The first frame is the
/// caller of this function.
///
/// On Unix, the library itself allocates no memory and takes no lock, in this
/// and in every other function. So whether it can be called in a signal handler
/// depends only on the unwinder of the system and on the callback. On Windows,
/// also with MinGW, do not call it there.
/// \param callback receives each frame
/// \param user_data is passed to the callback unchanged
/// \return the result with which the callback stopped the walk,
///   ::UNWINDTRAIL_END_OF_STACK at the end of the stack, or
///   ::UNWINDTRAIL_FATAL_PHASE1_ERROR if the walk failed, reported no frame,
///   reached the limit of 4096 frames, or has no callback. The frames reported
///   before an error are valid. A callback that stops the walk at frame 4096
///   still determines the result: the limit counts only if it asks for
///   another frame. On Unix, ::UNWINDTRAIL_END_OF_STACK does not
///   prove that the backtrace is complete: unwinders also report it at code
///   without unwind data, and that of LLVM after an error.
/// \par Original
/// [_Unwind_Backtrace()](https://refspecs.linuxfoundation.org/LSB_5.0.0/LSB-Core-generic/LSB-Core-generic/baselib--unwind-backtrace.html)
/// \par Differences
/// - The result of a callback that stops the walk is returned on every system.
///   The original does so in LLVM; in GCC it returns
///   `_URC_FATAL_PHASE1_ERROR`, see unwindtrail_backtrace_gcc().
/// - The walk ends with an error if the callback continues after 4096 frames;
///   the original has no limit.
/// - A frame with the address 0 ends the walk and is not reported. GCC can
///   report one at the end of the stack. If it is an interrupted frame, as
///   after a call through a null function pointer, the result is an error, as
///   far as the unwinder tells the two apart.
/// - Without a callback the result is an error; the original would call it.
/// - On Windows the library walks the stack itself, with the unwind data of
///   Windows, and reports a damaged stack as an error.
LIBUNWINDTRAIL_EXPORT unwindtrail_reason_code
unwindtrail_backtrace(unwindtrail_trace_fn callback, void *user_data);

/// \brief Like unwindtrail_backtrace(), but returns
/// ::UNWINDTRAIL_FATAL_PHASE1_ERROR if the callback stops the walk, as GCC
/// does.
/// \param callback receives each frame
/// \param user_data is passed to the callback unchanged
/// \return ::UNWINDTRAIL_END_OF_STACK or ::UNWINDTRAIL_FATAL_PHASE1_ERROR; at
///   the limit of 4096 frames the latter, whether the callback stops or not
/// \par Original
/// [_Unwind_Backtrace()](https://refspecs.linuxfoundation.org/LSB_5.0.0/LSB-Core-generic/LSB-Core-generic/baselib--unwind-backtrace.html)
/// \par Differences
/// Those of unwindtrail_backtrace(), except for the result of a callback that
/// stops the walk: it is the one of GCC.
LIBUNWINDTRAIL_EXPORT unwindtrail_reason_code
unwindtrail_backtrace_gcc(unwindtrail_trace_fn callback, void *user_data);

/// \brief Gives the instruction address of a frame, normally the return
/// address. To look up the function or line, use the address minus 1; see
/// unwindtrail_get_ip_info() for the exception.
/// \param context the frame, or null
/// \return the address; 0 for null
/// \par Original
/// [_Unwind_GetIP()](https://refspecs.linuxfoundation.org/LSB_5.0.0/LSB-Core-generic/LSB-Core-generic/baselib--unwind-getip.html)
/// \par Differences
/// None, apart from null.
LIBUNWINDTRAIL_EXPORT uintptr_t
unwindtrail_get_ip(const unwindtrail_context *context);

/// \brief Gives the instruction address of a frame and tells whether that
/// instruction has not run yet, as in a frame that a signal interrupted.
/// \param context the frame, or null
/// \param ip_before_instruction receives 1 if the address itself is to be
///   looked up, and 0 if it is a return address or the unwinder cannot tell;
///   may be null
/// \return the address; 0 for null
/// \par Original
/// [_Unwind_GetIPInfo()](https://refspecs.linuxfoundation.org/LSB_5.0.0/LSB-Core-generic/LSB-Core-generic/baselib--unwind-getipinfo.html)
/// \par Differences
/// - `ip_before_instruction` may be null.
/// - On Windows it is 1 for an interrupted frame if the system has
///   `RtlVirtualUnwind2()` (::UNWINDTRAIL_CAP_IP_INFO), otherwise 0. The
///   original of GCC for Windows always gives 0.
LIBUNWINDTRAIL_EXPORT uintptr_t unwindtrail_get_ip_info(
    const unwindtrail_context *context, int *ip_before_instruction);

/// \brief Gives the canonical frame address (CFA). On Windows this is the
/// stack pointer of the frame; on Unix it is not necessarily.
/// \param context the frame, or null
/// \return the address; 0 if it is not available
/// \par Original
/// [_Unwind_GetCFA()](https://refspecs.linuxfoundation.org/LSB_5.0.0/LSB-Core-generic/LSB-Core-generic/baselib--unwind-getcfa.html)
/// \par Differences
/// On Windows and on 32-bit ARM the result is the stack pointer, and not a CFA
/// computed from DWARF data. GCC for Windows does the same; for ARM, its
/// original gives no valid value during a backtrace.
LIBUNWINDTRAIL_EXPORT uintptr_t
unwindtrail_get_cfa(const unwindtrail_context *context);

/// \brief Reads a register of a frame, if it can be recovered reliably.
/// \param context the frame, or null
/// \param reg a value of ::unwindtrail_x64_register
/// \param value receives the register, or 0 if it is not available; if null,
///   the function returns false
/// \return whether the register is available
/// \par Original
/// None. It is unwindtrail_get_gr() with a result that tells whether the
/// register is available.
LIBUNWINDTRAIL_EXPORT bool unwindtrail_try_get_gr(
    const unwindtrail_context *context, int reg, uintptr_t *value);

/// \brief Reads a register of a frame. unwindtrail_try_get_gr() tells a
/// register that is 0 from one that is not available.
/// \param context the frame, or null
/// \param reg a value of ::unwindtrail_x64_register
/// \return the register; 0 if it is not available
/// \par Original
/// [_Unwind_GetGR()](https://refspecs.linuxfoundation.org/LSB_5.0.0/LSB-Core-generic/LSB-Core-generic/baselib--unwind-getgr.html)
/// \par Differences
/// - Only registers of x86-64 that can be recovered reliably are available: on
///   Windows RBX, RBP, RSI, RDI, RSP, R12 to R15 and RIP, elsewhere RIP.
/// - Any other number gives 0. The original can end the program for a number
///   that it does not know.
LIBUNWINDTRAIL_EXPORT uintptr_t
unwindtrail_get_gr(const unwindtrail_context *context, int reg);

/// \brief Gives the address of the language-specific data of a frame.
///
/// On Unix this is the data of the Itanium C++ ABI (LSDA). The library neither
/// reads the data nor calls a handler. The address is valid during the
/// callback and while the module is loaded.
/// \param context the frame, or null
/// \return the address; 0 if there is none or it is not available
/// \par Original
/// [_Unwind_GetLanguageSpecificData()](https://refspecs.linuxfoundation.org/LSB_5.0.0/LSB-Core-generic/LSB-Core-generic/baselib--unwind-getlanguagespecificdata-1.html)
/// \par Differences
/// - On Windows it is the data of the exception handler of Windows, in another
///   format than the LSDA.
/// - With MinGW the result is always 0: there, during a backtrace, the original
///   of GCC answers for the frame before this one.
/// - On 32-bit ARM the result is always 0: the original gives an address for
///   frames without such data as well.
/// - The result is an integer, as in the LSB; GCC declares a `void *`.
LIBUNWINDTRAIL_EXPORT uintptr_t
unwindtrail_get_language_specific_data(const unwindtrail_context *context);

/// \brief Gives the start of the code region of a frame, as the unwind data
/// describe it. A function can have several regions, and on macOS and 32-bit
/// ARM a region can cover several functions: the address need not be the start
/// of the function.
/// \param context the frame, or null
/// \return the address; 0 if it is not available
/// \par Original
/// [_Unwind_GetRegionStart()](https://refspecs.linuxfoundation.org/LSB_5.0.0/LSB-Core-generic/LSB-Core-generic/baselib--unwind-getregionstart.html)
/// \par Differences
/// - On Windows, and with MinGW, it is the start of the entry in the function
///   table of Windows that contains the call.
/// - With MinGW the original of GCC answers, during a backtrace, for the frame
///   before this one; this function answers for the frame itself.
/// - For a frame without unwind data the result is 0; the original of GCC gives
///   the region of the frame before it.
LIBUNWINDTRAIL_EXPORT uintptr_t
unwindtrail_get_region_start(const unwindtrail_context *context);

/// \brief Finds the code region that contains an address.
/// \param pc the address itself, not a return address
/// \return the start of the region, on macOS and 32-bit ARM not necessarily
/// that of the function (see unwindtrail_get_region_start()); null if it is not
/// known
/// \par Original
/// [_Unwind_FindEnclosingFunction()](https://refspecs.linuxfoundation.org/LSB_5.0.0/LSB-Core-generic/LSB-Core-generic/baselib--unwind-findenclosingfunction.html)
/// \par Differences
/// - The address is always looked up itself. The original of GCC on Unix looks
///   up the address minus 1, so there the first byte of a function does not
///   belong to it.
/// - The parameter points to `const`; the original takes a `void *`.
LIBUNWINDTRAIL_EXPORT void *unwindtrail_find_enclosing_function(const void *pc);

#ifdef __cplusplus
}
#endif
