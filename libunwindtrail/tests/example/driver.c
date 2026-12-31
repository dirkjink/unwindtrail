/* SPDX-License-Identifier: MIT */
#include <unwind.h>
#include <inttypes.h>
#include <stddef.h>
#include <stdio.h>

static _Unwind_Reason_Code print_frame(struct _Unwind_Context *context, void *data)
{
    size_t *count = data;
    int before = 0;
    const uintptr_t ip = _Unwind_GetIPInfo(context, &before);
    const uintptr_t address = before || !ip ? ip : ip - 1;
    printf("%zu: IP=0x%" PRIxPTR " lookup=0x%" PRIxPTR "\n",
           (*count)++, ip, address);
    return *count == 64 ? _URC_NORMAL_STOP : _URC_NO_REASON;
}

int main(void)
{
    size_t count = 0;
    const _Unwind_Reason_Code result = _Unwind_Backtrace(print_frame, &count);
    return count && (result == _URC_END_OF_STACK || result == _URC_NORMAL_STOP)
        ? 0 : 1;
}
