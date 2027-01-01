// SPDX-FileCopyrightText: 2026 unwindtrail contributors
//
// SPDX-License-Identifier: MIT

#include <libunwindtrail/details/platform_config.h>
#include <libunwindtrail/libunwindtrail.h>

#include <support/check.h>

#include <stdint.h>
#include <unwind.h>

_Static_assert(sizeof(_Unwind_Ptr) == sizeof(void *), "pointer width");
_Static_assert(sizeof(_Unwind_Word) == sizeof(void *), "word width");
_Static_assert(_URC_FATAL_PHASE1_ERROR == 3 && _URC_END_OF_STACK == 5,
               "ABI reason codes");

static _Unwind_Reason_Code stop(struct _Unwind_Context *context, void *data) {
  unsigned *count = data;
  ++*count;
  // Explicit non-const ABI function pointer signatures.
  _Unwind_Ptr (*get_ip)(struct _Unwind_Context *) = _Unwind_GetIP;
  _Unwind_Ptr (*get_ip_info)(struct _Unwind_Context *, int *) =
      _Unwind_GetIPInfo;
  _Unwind_Word (*get_cfa)(struct _Unwind_Context *) = _Unwind_GetCFA;
  _Unwind_Word (*get_gr)(struct _Unwind_Context *, int) = _Unwind_GetGR;
  _Unwind_Ptr (*get_region)(struct _Unwind_Context *) = _Unwind_GetRegionStart;
  void *(*find)(void *) = _Unwind_FindEnclosingFunction;
  _Unwind_Ptr ip = get_ip(context);
  _Unwind_Word sp = get_cfa(context);
  CHECK(get_ip_info(context, NULL) == ip);
  CHECK(get_region(context) == unwindtrail_get_region_start(context));
  CHECK(ip);
  CHECK(find((void *)ip) == unwindtrail_find_enclosing_function((void *)ip));
  CHECK(sp == unwindtrail_get_cfa(context));
#if LIBUNWINDTRAIL_IS(OS_WINDOWS) && LIBUNWINDTRAIL_IS(ABI_MSVC)
  CHECK(get_gr(context, UNWINDTRAIL_X64_RSP) == sp);
#else
  // Native CFA is not necessarily the architectural SP.
  CHECK(get_gr(context, UNWINDTRAIL_X64_RSP) == 0);
#endif
#if defined(LIBUNWINDTRAIL_ITANIUM_GCC)
  void *(*get_lsda)(struct _Unwind_Context *) = _Unwind_GetLanguageSpecificData;
  void *lsda = get_lsda(context);
#  if LIBUNWINDTRAIL_IS(OS_WINDOWS) && LIBUNWINDTRAIL_IS(ABI_MSVC)
  CHECK(_Unwind_GetDataRelBase(context) == 0);
#  endif
  CHECK((uintptr_t)lsda == unwindtrail_get_language_specific_data(context));
#else
  _Unwind_Ptr (*get_lsda)(struct _Unwind_Context *) =
      _Unwind_GetLanguageSpecificData;
  _Unwind_Ptr lsda = get_lsda(context);
  CHECK(lsda == unwindtrail_get_language_specific_data(context));
#endif
  return _URC_NORMAL_STOP;
}

int main(void) {
  // What is tested: the names of <unwind.h> through unwindtrail::itanium,
  //   with the types that LLVM and, with LIBUNWINDTRAIL_ITANIUM_GCC, GCC on
  //   Windows declare.
  // Success criteria: function pointers of the documented types accept every
  //   function, the values equal those of the library's own functions, and a
  //   stopped walk returns what the chosen compiler documents.
  // Why it matters: programs written for <unwind.h> must compile unchanged;
  //   a different type or result breaks them.
  unsigned count = 0;
  _Unwind_Trace_Fn fn = stop;
  enum _Unwind_Reason_Code result = _Unwind_Backtrace(fn, &count);
#if defined(LIBUNWINDTRAIL_ITANIUM_GCC)
  CHECK(result == _URC_FATAL_PHASE1_ERROR);
#else
  CHECK(result == _URC_NORMAL_STOP);
#endif
  CHECK(count == 1);
  return 0;
}
