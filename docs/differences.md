# Differences from `<unwind.h>`

Programs written for `<unwind.h>` compile with the CMake target
`unwindtrail::itanium`, as long as they only read the stack; only a program that
follows [GCC](#programs-written-for-gcc) can need a small change. In some points they
behave differently. This page lists them, for the functions of both headers.

"Windows" means MSVC and clang-cl. With MinGW the library uses the unwinder of
the compiler, as on Unix. The originals are specified in the Linux Standard Base
(LSB), to which the names link. What GCC and LLVM do beyond it was read in the
source of GCC 14.2 ([unwind.inc](https://gcc.gnu.org/git/?p=gcc.git;a=blob;f=libgcc/unwind.inc;hb=refs/tags/releases/gcc-14.2.0),
[unwind-dw2.c](https://gcc.gnu.org/git/?p=gcc.git;a=blob;f=libgcc/unwind-dw2.c;hb=refs/tags/releases/gcc-14.2.0),
[unwind-seh.c](https://gcc.gnu.org/git/?p=gcc.git;a=blob;f=libgcc/unwind-seh.c;hb=refs/tags/releases/gcc-14.2.0) for Windows)
and LLVM 19.1.7 ([UnwindLevel1.c](https://github.com/llvm/llvm-project/blob/llvmorg-19.1.7/libunwind/src/UnwindLevel1.c),
[UnwindLevel1-gcc-ext.c](https://github.com/llvm/llvm-project/blob/llvmorg-19.1.7/libunwind/src/UnwindLevel1-gcc-ext.c)).

## The most important ones

- A walk returns the result with which the callback stopped it. GCC returns
  `_URC_FATAL_PHASE1_ERROR` instead.
- A walk ends with an error if the callback continues after 4096 frames.
- `_Unwind_GetGR` knows few registers, and gives 0 for all others.
- `_Unwind_GetLanguageSpecificData` gives data in another format on Windows, and
  0 with MinGW and on 32-bit ARM.

## Function by function

| Original | GCC and LLVM | This library |
| --- | --- | --- |
| [`_Unwind_Backtrace`](https://refspecs.linuxfoundation.org/LSB_5.0.0/LSB-Core-generic/LSB-Core-generic/baselib--unwind-backtrace.html): result of a callback that stops the walk | GCC: `_URC_FATAL_PHASE1_ERROR`; LLVM: that of the callback | that of the callback |
| `_Unwind_Backtrace`: length | no limit | an error if the callback continues after 4096 frames; if it stops at the last one, its result counts |
| `_Unwind_Backtrace`: end of the stack | GCC can report a last frame with the address 0 | such a frame is not reported; an error if it was interrupted, as after a call through a null function pointer |
| `_Unwind_Backtrace`: no frame, because the caller has no unwind data | LLVM: `_URC_END_OF_STACK` | an error |
| `_Unwind_Backtrace`: a later frame has no unwind data | `_URC_END_OF_STACK`; GCC on ppc64le: `_URC_NORMAL_STOP` | on Unix `_URC_END_OF_STACK`, on ppc64le with GCC an error |
| `_Unwind_Backtrace` on 32-bit ARM: result at the end of the stack | GCC: `_URC_FAILURE` (9), as for every other end | `_URC_END_OF_STACK` if there was at least one frame, else `_URC_FATAL_PHASE1_ERROR` |
| `_Unwind_Backtrace`: no callback | is called, and crashes | an error |
| [`_Unwind_GetIP`](https://refspecs.linuxfoundation.org/LSB_5.0.0/LSB-Core-generic/LSB-Core-generic/baselib--unwind-getip.html) | | no difference |
| [`_Unwind_GetIPInfo`](https://refspecs.linuxfoundation.org/LSB_5.0.0/LSB-Core-generic/LSB-Core-generic/baselib--unwind-getipinfo.html) | GCC for Windows always sets the flag to 0 | on Windows, 1 for an interrupted frame if the system has `RtlVirtualUnwind2`, else 0; the pointer to the flag may be null |
| [`_Unwind_GetCFA`](https://refspecs.linuxfoundation.org/LSB_5.0.0/LSB-Core-generic/LSB-Core-generic/baselib--unwind-getcfa.html) | GCC: the CFA from DWARF data, on Windows the stack pointer; LLVM: the stack pointer; GCC on 32-bit ARM: no valid value during a backtrace | on Windows and on 32-bit ARM the stack pointer, elsewhere the answer of the unwinder |
| [`_Unwind_GetGR`](https://refspecs.linuxfoundation.org/LSB_5.0.0/LSB-Core-generic/LSB-Core-generic/baselib--unwind-getgr.html) | every register that was saved; for others the result is undefined, or the program ends | on Windows RBX, RBP, RSI, RDI, RSP, R12 to R15 and RIP; elsewhere RIP, only on x86-64; 0 for others |
| [`_Unwind_GetLanguageSpecificData`](https://refspecs.linuxfoundation.org/LSB_5.0.0/LSB-Core-generic/LSB-Core-generic/baselib--unwind-getlanguagespecificdata-1.html) | the LSDA; GCC declares a `void *`, LLVM an integer; GCC for Windows answers for the frame before this one during a backtrace; GCC on 32-bit ARM gives an address for frames without an LSDA as well | on Windows the data of the exception handler, which is no LSDA; 0 with MinGW and on 32-bit ARM; always an integer |
| [`_Unwind_GetRegionStart`](https://refspecs.linuxfoundation.org/LSB_5.0.0/LSB-Core-generic/LSB-Core-generic/baselib--unwind-getregionstart.html) | GCC answers for the frame before this one during a backtrace: on Windows always, on Unix if the frame has no unwind data | the frame itself, or 0 |
| [`_Unwind_FindEnclosingFunction`](https://refspecs.linuxfoundation.org/LSB_5.0.0/LSB-Core-generic/LSB-Core-generic/baselib--unwind-findenclosingfunction.html) | GCC on Unix looks up the address minus 1; LLVM, and GCC for Windows, the address itself | the address itself; `unwindtrail_find_enclosing_function()` takes a `const void *` |

All functions that take a context accept null and then give 0.
`unwindtrail_get_capabilities()` and `unwindtrail_try_get_gr()` have no original:
the first tells which queries the unwinder answers, the second whether a
register is available.

## Programs written for GCC

Two of these differences can need a change in a program that only GCC compiled so
far:

- **The callback stops the walk:** with GCC, `_Unwind_Backtrace` returns
  `_URC_FATAL_PHASE1_ERROR` then, whatever the callback returned. Here it returns the
  result of the callback, as with LLVM. So a program can tell its own stop from an
  error, but must not expect the error for a stop.
- **Language-specific data:** GCC declares `void *` as the result of
  `_Unwind_GetLanguageSpecificData`, LLVM and this library an integer. Assigned to a
  pointer, it needs a cast, which GCC accepts as well.

## What is missing

Everything that throws, catches or continues exceptions, or that changes a
context; and `_Unwind_GetTextRelBase` and `_Unwind_GetDataRelBase`
([decision 0002](decisions/0002-extent-of-the-api.md)). The [ABI audit](abi-audit.md) lists those functions.
