# ABI audit

What a user of `<unwind.h>` has to know today is on the page
[Differences from `<unwind.h>`](differences.md).

## Unix and MinGW

The backend for Unix and MinGW uses the actual native
compiler-runtime header and functions rather than implementing a second
exception runtime. Required Backtrace/GetIP must link. IPInfo, CFA,
region start, LSDA and enclosing-function lookup are probed independently;
optional unsupported queries report absence and a clear capability bit.
On x86-64, RIP is returned as the raw IP, but arbitrary historical GRs
are not read: availability cannot safely be inferred from a native
_Unwind_GetGR symbol. On AArch64 no x64 register IDs are supported.
Native CFA is not necessarily SP. The compatibility header defines no
relative-base aliases on Unix or with MinGW.

GCC's [unwind-dw2.c](https://github.com/gcc-mirror/gcc/blob/master/libgcc/unwind-dw2.c)
uses return-PC attribution for _Unwind_FindEnclosingFunction, whereas
native providers may differ. The exact-PC API calibrates against the
selected runtime at configure time; cross builds without a known mode
report absence instead of assuming vendor semantics. The full exception,
context mutation and registration interfaces remain out of scope. See
[validation](validation.md) for executed tests.

## Specifications and source references

1. [Itanium C++ ABI, exception handling, Level I (sections 1.1–1.6)](https://itanium-cxx-abi.github.io/cxx-abi/abi-eh.html)
2. [LSB Core Generic 5.0, libgcc interface / unwind.h (section 14.13)](https://refspecs.linuxfoundation.org/LSB_5.0.0/LSB-Core-generic/LSB-Core-generic.pdf)
3. [AMD64 System V psABI (DWARF register mapping and stack unwind)](https://gitlab.com/x86-psABIs/x86-64-ABI)
4. [GCC SEH implementation: pinned source snapshot](https://gnu.googlesource.com/gcc/+/54c239848c9afa0291d4aaf6df9de0109ccd68fa/libgcc/unwind-seh.c)
5. [GCC SEH accessor implementation: pinned source snapshot](https://gnu.googlesource.com/gcc/+/53fcd3bdbc9104a8acdc79134d8d272d7eead0fd/libgcc/unwind-seh.c)
6. [LLVM libunwind GCC extensions](https://codebrowser.dev/llvm/libunwind/src/UnwindLevel1-gcc-ext.c.html)
7. [LLVM libunwind public header](https://codebrowser.dev/llvm/libunwind/include/unwind.h.html)
8. [Microsoft x64 exception handling (PE runtime functions and unwind data)](https://learn.microsoft.com/en-us/cpp/build/exception-handling-x64?view=msvc-170)
9. [Microsoft RtlVirtualUnwind](https://learn.microsoft.com/en-us/windows/win32/api/winnt/nf-winnt-rtlvirtualunwind)
10. [Microsoft RtlVirtualUnwind2, detailed contract](https://learn.microsoft.com/en-us/windows/win32/devnotes/rtlvirtualunwind2)
11. [Microsoft RtlLookupFunctionEntry](https://learn.microsoft.com/en-us/windows/win32/api/winnt/nf-winnt-rtllookupfunctionentry)
12. [Microsoft GetCurrentThreadStackLimits](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-getcurrentthreadstacklimits)

LSB/SysV describe Unix/ELF conventions, not Microsoft's x64 ABI.
GCC SEH and LLVM libunwind are implementation references, not additional
normative requirements for a Microsoft implementation. Windows x64
documentation governs the native virtual-unwind operation. This project
implements original code; no GCC/LLVM source or licensed binary is copied.

## Function inventory

Status and contract are those of the Windows backend (MSVC, clang-cl). With
`<unwind.h>` (Unix, MinGW), the same functions are offered as far as the
unwinder has them; where they behave differently is on the page
[Differences from `<unwind.h>`](differences.md).

| Interface | Status | Contract / limitations |
|---|---|---|
| _Unwind_RaiseException | Not offered | Two-phase exception machinery, foreign exception object |
| _Unwind_Resume | Not offered | Nonlocal transfer/cleanup |
| _Unwind_DeleteException | Not offered | Exception lifetime/cleanup callback |
| _Unwind_ForcedUnwind | Not offered | Stop callback and actual unwind |
| _Unwind_GetGR | Partial | DWARF x64 integer indices; nonvolatile registers, RSP/RIP; unavailable values return 0; try_get_gr distinguishes them |
| _Unwind_SetGR | Not offered | Mutates real transfer context |
| _Unwind_GetIP | Available | Preserves raw recovered IP |
| _Unwind_SetIP | Not offered | Mutates real transfer context |
| _Unwind_GetRegionStart | Available | PE runtime-function fragment; lookup PC separated from actual control PC, unknown = 0 |
| _Unwind_GetLanguageSpecificData | Native equivalent | Windows handler data; not Itanium/DWARF data. Zero if unavailable; handler not executed |
| _Unwind_Backtrace (LSB/GCC) | Available | LLVM-style callback result by default, GCC SEH variant explicitly selected |
| _Unwind_GetCFA (extension) | Available, as stack pointer | Cursor RSP, as in LLVM/GCC SEH backtrace; not full SysV DWARF CFA evaluation |
| _Unwind_GetIPInfo (LSB/GCC) | Available | Real machine-frame flag when RtlVirtualUnwind2 reports it; legacy fallback 0 |
| _Unwind_FindEnclosingFunction (LSB/GCC) | Available | Exact PC in a valid runtime-function range; no symbols/leaf function extent |
| _Unwind_Resume_or_Rethrow (LSB/GCC) | Not offered | Real exception continuation |
| _Unwind_GetTextRelBase (GCC extension) | As in GCC SEH | Runtime-function image base; zero without metadata, GCC source mode only for alias |
| _Unwind_GetDataRelBase (GCC extension) | Always 0, as in GCC SEH | Zero in opt-in GCC shim, as GCC SEH does; LLVM does not implement these relative-base operations generically |
| _Unwind_Find_FDE / _Unwind_Find_registered_FDE / __register_frame family | Not offered | DWARF FDE structure/registration; PE runtime-function entries are not FDEs |
| _Unwind_Exception / _Unwind_Action / _Unwind_Stop_Fn / personality / __cxa_* | Not offered | Actual EH types and protocols |

The four read-only Level I functions plus four commonly used LSB/GCC
tracing functions have native counterparts. All are **source** adapters
(not reserved DLL exports); several are inherently partial cross-ABI
equivalents. The other six original Level I functions and the LSB
exception-resume extension cannot be honestly offered as read-only
operations. Full Itanium Level I conformance is neither claimed nor a
goal. `unwindtrail_get_text_rel_base` is an additional PE-oriented query.
The GCC mode is not a binary shim or a complete behavior clone.

## Deliberate incompatibilities and known limits

- AMD64 SysV DWARF CFA is conceptually the caller's stack pointer at call
  site, expressed by unwind rules; Windows establisher-frame semantics
  differ. This adapter returns cursor RSP, matching the relevant LLVM/GCC
  SEH trace accessors, rather than inventing a DWARF evaluation.
- The Windows register-preservation set differs from SysV. Historical
  volatile registers are not generally recoverable. GCC SEH's exception
  accessor in the reviewed source only supports its two scratch
  registers; our GCC mode does not imitate that restriction.
- GCC SEH in the reviewed snapshot stops when there is no function-table
  entry and can call the callback with IP=0 at the end. This project
  attempts a bounded leaf fallback and suppresses the zero-IP callback.
  Its region and handler data belong to the reported frame, not the
  previous frame's descriptor. GCC mode only selects the specified
  callback-result/LSDA/relative-base conventions.
- RtlVirtualUnwind2 is resolved dynamically (Win11/Server2022+ per Microsoft);
  if absent, older OS support uses RtlVirtualUnwind with weaker safety
  checks and no machine-frame flag. Neither path bypasses the project's
  current-stack bounds or monotonic progress rule. A machine-frame flag
  does not imply support for arbitrary stack switching.
- Leaf fallback is best effort. Code can be executable without valid
  unwind metadata, especially JIT or injected code. The library cannot
  guarantee a correct trace from arbitrary corrupt input.
- Valid stack return addresses at an exclusive function-range end are
  reported, but walking further is intentionally conservative: Windows
  requires an in-range control PC. A trace can terminate early there.
- A zero language-specific-data address may mean no handler, unavailable
  data, or failed lookup/virtual unwind; it does not prove no handler
  exists. Callers must not parse Windows native data as DWARF or rely on
  its lifetime after module unmapping.
- No SEH/catch interaction, cross-module exception propagation, handler
  invocation, stack mutation, remote unwind, support for Windows x86, or symbol
  resolution; Windows on ARM only with MinGW. Stacktrail integration against its actual current source
  is still outstanding for the complete MSVC build. See
  [Stacktrail integration audit](stacktrail.md) for the
  source review and the isolated consumer regression tests.

## Verification

See [validation](validation.md) for what was actually executed. Source-level review and portable unit
tests are not substitutes for compiling and running on Windows.
