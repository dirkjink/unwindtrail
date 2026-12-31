/* SPDX-License-Identifier: MIT */
#include "check.h"
#include <unwind.h>

#if defined(_MSC_VER)
# define UT_STATIC_ASSERT _Static_assert
#else
# define UT_STATIC_ASSERT static_assert
#endif
UT_STATIC_ASSERT(sizeof(_Unwind_Ptr) == 8, "pointer width on x64");
UT_STATIC_ASSERT(sizeof(_Unwind_Word) == 8, "word width on x64");
UT_STATIC_ASSERT(_URC_FATAL_PHASE1_ERROR == 3 && _URC_END_OF_STACK == 5,
               "ABI reason codes");

static _Unwind_Reason_Code stop(struct _Unwind_Context *context, void *data)
{
    unsigned *count = data;
    ++*count;
    /* Explicit non-const ABI function pointer signatures. */
    _Unwind_Ptr (*get_ip)(struct _Unwind_Context *) = _Unwind_GetIP;
    _Unwind_Ptr (*get_ip_info)(struct _Unwind_Context *, int *) = _Unwind_GetIPInfo;
    _Unwind_Word (*get_cfa)(struct _Unwind_Context *) = _Unwind_GetCFA;
    _Unwind_Word (*get_gr)(struct _Unwind_Context *, int) = _Unwind_GetGR;
    _Unwind_Ptr (*get_region)(struct _Unwind_Context *) = _Unwind_GetRegionStart;
    _Unwind_Ptr ip = get_ip(context);
    _Unwind_Word sp = get_cfa(context);
    CHECK(get_ip_info(context, NULL) == ip);
    CHECK(get_region(context) == unwindtrail_get_region_start(context));
    CHECK(ip);
    CHECK(sp == unwindtrail_get_cfa(context));
#if defined(_WIN32)
    CHECK(get_gr(context, UNWINDTRAIL_X64_RSP) == sp);
#else
    /* Native CFA is not necessarily the architectural SP. */
    CHECK(get_gr(context, UNWINDTRAIL_X64_RSP) == 0);
#endif
#if defined(UNWINDTRAIL_COMPAT_GCC_SEH)
    void *(*get_lsda)(struct _Unwind_Context *) = _Unwind_GetLanguageSpecificData;
    void *lsda = get_lsda(context);
#if defined(_WIN32)
    CHECK(_Unwind_GetTextRelBase(context) == unwindtrail_get_text_rel_base(context));
    CHECK(_Unwind_GetDataRelBase(context) == 0);
#endif
    CHECK((uintptr_t)lsda == unwindtrail_get_language_specific_data(context));
#else
    _Unwind_Ptr (*get_lsda)(struct _Unwind_Context *) = _Unwind_GetLanguageSpecificData;
    _Unwind_Ptr lsda = get_lsda(context);
    CHECK(lsda == unwindtrail_get_language_specific_data(context));
#endif
    return _URC_NORMAL_STOP;
}

int main(void)
{
    unsigned count = 0;
    _Unwind_Trace_Fn fn = stop;
    enum _Unwind_Reason_Code result = _Unwind_Backtrace(fn, &count);
#if defined(UNWINDTRAIL_COMPAT_GCC_SEH)
    CHECK(result == _URC_FATAL_PHASE1_ERROR);
#else
    CHECK(result == _URC_NORMAL_STOP);
#endif
    CHECK(count == 1);
    return 0;
}
