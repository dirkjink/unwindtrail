# ABI audit

## Unix (since 0.3.0)

The historical Windows-specific audit below applies to winunwind 0.2.0;
its native backend is retained. The Unix backend uses the actual native
compiler-runtime header and functions rather than implementing a second
exception runtime. Required Backtrace/GetIP must link. IPInfo, CFA,
region start, LSDA and enclosing-function lookup are probed independently;
optional unsupported queries report absence and a clear capability bit.
On x86-64, RIP is returned as the raw IP, but arbitrary historical GRs
are not read: availability cannot safely be inferred from a native
_Unwind_GetGR symbol. On AArch64 no x64 register IDs are supported.
Native CFA is not necessarily SP. The compatibility header defines no
relative-base aliases on Unix.

GCC's [unwind-dw2.c](https://github.com/gcc-mirror/gcc/blob/master/libgcc/unwind-dw2.c)
uses return-PC attribution for _Unwind_FindEnclosingFunction, whereas
native providers may differ. The exact-PC API calibrates against the
selected runtime at configure time; cross builds without a known mode
report absence instead of assuming vendor semantics. The full exception,
context mutation and registration interfaces remain out of scope. See
[README](https://github.com/dirkjink/unwindtrail#readme) for the current function inventory and
[validation](validation.md) for executed tests.

## Historical Windows audit: winunwind 0.2.0

Scope: native Windows x64, MSVC 19.44 (VS 2022 17.14), current-thread
read-only tracing. This is a specification-based review of 0.1.0 and
the resulting 0.2.0 source, not a Windows runtime certification.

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

| Interface | 0.1.0 | 0.2.0 | Contract / limitations |
|---|---|---|---|
| _Unwind_RaiseException | Absent | Out of scope | Two-phase exception machinery, foreign exception object |
| _Unwind_Resume | Absent | Out of scope | Nonlocal transfer/cleanup |
| _Unwind_DeleteException | Absent | Out of scope | Exception lifetime/cleanup callback |
| _Unwind_ForcedUnwind | Absent | Out of scope | Stop callback and actual unwind |
| _Unwind_GetGR | Partial | Partial | DWARF x64 integer indices; nonvolatile registers, RSP/RIP; unavailable values return 0; try_get_gr distinguishes them |
| _Unwind_SetGR | Absent | Out of scope | Mutates real transfer context |
| _Unwind_GetIP | Present | Present | Preserves raw recovered IP |
| _Unwind_SetIP | Absent | Out of scope | Mutates real transfer context |
| _Unwind_GetRegionStart | Partial | Improved | PE runtime-function fragment; lookup PC separated from actual control PC, unknown = 0 |
| _Unwind_GetLanguageSpecificData | Missing | Native equivalent | Windows handler data; not Itanium/DWARF data. Zero if unavailable; handler not executed |
| _Unwind_Backtrace (LSB/GCC) | Present | Improved | LLVM-style callback result by default, GCC SEH variant explicitly selected |
| _Unwind_GetCFA (extension) | Present | Present with qualification | Cursor RSP, as in LLVM/GCC SEH backtrace; not full SysV DWARF CFA evaluation |
| _Unwind_GetIPInfo (LSB/GCC) | Partial | Improved | Real machine-frame flag when RtlVirtualUnwind2 reports it; legacy fallback 0 |
| _Unwind_FindEnclosingFunction (LSB/GCC) | Partial | Improved | Exact PC in a valid runtime-function range; no symbols/leaf function extent |
| _Unwind_Resume_or_Rethrow (LSB/GCC) | Absent | Out of scope | Real exception continuation |
| _Unwind_GetTextRelBase (GCC extension) | Missing | GCC SEH equivalent | Runtime-function image base; zero without metadata, GCC source mode only for alias |
| _Unwind_GetDataRelBase (GCC extension) | Missing | GCC SEH absence convention | Zero in opt-in GCC shim, as GCC SEH does; LLVM does not implement these relative-base operations generically |
| _Unwind_Find_FDE / _Unwind_Find_registered_FDE / __register_frame family | Absent | Out of scope | DWARF FDE structure/registration; PE runtime-function entries are not FDEs |
| _Unwind_Exception / _Unwind_Action / _Unwind_Stop_Fn / personality / __cxa_* | Absent | Out of scope | Actual EH types and protocols |

The four read-only Level I functions plus four commonly used LSB/GCC
tracing functions now have native counterparts. All are **source** adapters
(not reserved DLL exports); several are inherently partial cross-ABI
equivalents. The other six original Level I functions and the LSB
exception-resume extension cannot be honestly offered as read-only
operations. Full Itanium Level I conformance is neither claimed nor a
goal. `unwindtrail_get_text_rel_base` is an additional PE-oriented query.
The GCC mode is not a binary shim or a complete behavior clone.

## Findings and resolutions

The tests are named as they were then. `core.*` is now in
`walk.test.c`, `native_step.*` in `windows/step.test.c`, `native.*` in
`tests/windows/`, and `native.compat_*` in `tests/itanium/`.

| Finding in 0.1.0 | Resolution / test |
|---|---|
| LSDA query absent | Lazy query on current cursor copy; separately request E/U handler data, require non-null handler and data; portable handler_data and native_step.metadata |
| GCC and LLVM differ on nonzero callback return | Preserve existing LLVM convention; public GCC entry maps nonzero to fatal; no extra captured frame; core.gcc_stop, native.callbacks and native.compat_gcc |
| GCC/LSB scalar aliases missing; const getter signatures not source-identical | Pointer-sized scalar aliases, non-const inline shim signatures, explicit source-mode LSDA type; native.compat_llvm/gcc |
| pc-1 could be passed as instruction to virtual unwinder at a runtime-function boundary | Separate attribution from actual control PC; deliver attributable frame, refuse further unwind at unsupported range boundary; core.pc_range, native_step.boundary |
| Lookup attempted before executable-address check | Validate attribution PC first, reject invalid/overflowing ranges; core.pc_range and native_step.invalid_return |
| Legacy unwind had no status/bounds | Optional modern backend with OS status/stack limits; do not retry failed steps using weaker backend; native_step.unwind2_failure |
| IP-before flag always 0 | Respect modern machine-frame indication; use unadjusted interrupted IP; core.accessors, native_step.machine_frame (injected OS result) |
| Leaf slot could touch guard page | Check slot protection and range before read; native_step.guard, unreadable |
| Failed unwind changed cursor | Commit only after validated new state; invalid_return, boundary and unwind2_failure verify no partial update |
| Relative-base extension absent | GCC SEH metadata image base and zero data-base sentinel; native_step.metadata, native.compat_gcc |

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
  invocation, stack mutation, remote unwind, Windows x86/ARM64 support, or symbol
  resolution. Stacktrail integration against its actual current source
  is still outstanding for the complete MSVC build. See
  [Stacktrail integration audit](stacktrail.md) for the subsequent
  source review and isolated consumer regression tests in 0.2.1.

## Verification

See [validation](validation.md) for what was actually executed and the
native tests awaiting MSVC 17.14. Source-level review and portable unit
tests are not substitutes for compiling and running on Windows.
