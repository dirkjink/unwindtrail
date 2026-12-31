# Stacktrail source integration audit (unwindtrail 0.3.0)

This document retains the previous winunwind 0.2.1 source assessment
against the pinned upstream revision. In 0.3.0 the package is renamed
and the native Unix backend added. The same three required interfaces
are provided on every supported platform. Unix requires a linked native
Backtrace/GetIP; IPInfo forwards the provider flag when available and
otherwise returns 0. Thus the shim's link-time IPInfo probe is not a
guarantee of actual interrupted-PC detection. Use
UNWINDTRAIL_REQUIRE_IP_INFO=ON when configuring unwindtrail on Unix to
require native IPInfo availability. The native integration cases now run
on Unix as well as Windows, including actual Linux x86-64 test results.
The source snapshot itself is byte-identical to the one already audited.


## Reviewed revision

Repository: https://github.com/dirkjink/stacktrail

- Branch: master (remote HEAD and master both resolved to this commit).
- Commit: [b079a266a0a901ea0219b25bc4b904f0753d475c](https://github.com/dirkjink/stacktrail/commit/b079a266a0a901ea0219b25bc4b904f0753d475c)
- Commit date: 2026-12-28 21:48:12 +01:00.
- libstacktrail version: 1.1.0; workspace version: 1.2.0.
- Checked by fetching the actual current master on 2026-12-31,
  searching all tracked production sources/build scripts for the unwind API,
  and examining the caller and build logic. No GitHub writes performed.

## Required interfaces

Only these three functions are called by the production library. The
first two also occur in its mandatory link check. The third is probed
separately. No C++ exception-related unwind operation is called.

| Interface | Use | winunwind 0.2.0 assessment | 0.2.1 |
|---|---|---|---|
| _Unwind_Backtrace | simple.c:91, stacktrail.c:177 | Available, intended first-frame and callback-stop contract matches | Explicit consumer regressions |
| _Unwind_GetIP | simple.c:49, stacktrail.c:97 | Available, raw return IP (consumer adjusts) | Tests fallback path and shared validity guard |
| _Unwind_GetIPInfo | simple.c:47, stacktrail.c:95 | Available, raw IP with before-instruction flag; actual machine-frame flag only with modern OS API | Tests both flag values and fallback; legacy limitation remains |
| struct _Unwind_Context | Both callbacks | Opaque type alias is sufficient | Unmodified source compiled against shim |
| _Unwind_Reason_Code, _URC_NO_REASON, _URC_END_OF_STACK | Both callbacks | Correct values and type alias | Both callback policies tested |

The additional APIs in unwindtrail (GR, CFA, region/handler data, relative
bases, enclosing-function lookup) are not needed by these Stacktrail
entry points. No missing function was found. The C++ layer consumes the C
library; the repository scan found no additional unwind API calls there.

### Source references

All paths are relative to the repository at the pinned commit:

- [simple.c:40–95](https://github.com/dirkjink/stacktrail/blob/b079a266a0a901ea0219b25bc4b904f0753d475c/libstacktrail/libstacktrail/simple.c#L40-L95):
  obtains raw IP, skips its own frame plus the requested number, adjusts
  return IP by one, stops on nonzero user return value.
- [stacktrail.c:88–181](https://github.com/dirkjink/stacktrail/blob/b079a266a0a901ea0219b25bc4b904f0753d475c/libstacktrail/libstacktrail/stacktrail.c#L88-L181):
  same address convention; skips reported inline frames, not just
  physical frames, with a special path when allocation is unavailable.
- [libstacktrail-unwind.cmake:12–48](https://github.com/dirkjink/stacktrail/blob/b079a266a0a901ea0219b25bc4b904f0753d475c/libstacktrail/cmake/libstacktrail-unwind.cmake#L12-L48):
  actual compile/link probes and selected libraries.
- [libstacktrail-configure-checks.cmake:35–57](https://github.com/dirkjink/stacktrail/blob/b079a266a0a901ea0219b25bc4b904f0753d475c/libstacktrail/cmake/libstacktrail-configure-checks.cmake#L35-L57):
  source selection and required compiler atomic builtins.
- [platform_config.h:26–36](https://github.com/dirkjink/stacktrail/blob/b079a266a0a901ea0219b25bc4b904f0753d475c/libstacktrail/libstacktrail/private/platform_config.h#L26-L36):
  deliberate rejection of MSVC/clang-cl.

## Semantics

1. **First frame:** Stacktrail itself must be the first callback frame.
   unwindtrail captures in its public backtrace entry and steps over it
   before any callback. This is the intended behavior, not an extra
   wrapper. Deterministic fixtures verify consumer skip semantics;
   native tests verify real function ranges on Windows and Unix.
2. **IP correction:** Stacktrail subtracts one from a normal raw return
   IP itself. The adapter must not subtract again. For an interrupted
   instruction IP, the before flag is 1, so Stacktrail uses the exact
   address. If its CMake check does not enable HAVE_GETIPINFO, it always
   subtracts one, losing that distinction. On the legacy Windows
   unwinder, the flag is best effort (0). The preferred integration
   therefore requires GetIPInfo at link time and a modern OS for exact
   detected machine-frame PCs.
3. **Early stop:** Stacktrail returns the user callback's nonzero result
   through its own saved state; the unwind callback returns END_OF_STACK.
   It does not inspect the return value of _Unwind_Backtrace. Both the
   LLVM-style propagation and GCC SEH error-result policy therefore
   work for this consumer; default LLVM behavior is sufficient.
4. **No zero-IP frame:** Stacktrail decrements without an explicit
   zero check after skipping. A zero marker must not be delivered.
   In 0.2.0 the common walker already rejected IP=0, but permitted a
   backend-reported normal return IP=1. The native Windows lookup also
   rejected that value; this was a gap in the shared backend contract,
   not a demonstrated production Windows failure. 0.2.1 reuses the
   shared PC attribution validator in the core. The new consumer test
   fails reproducibly with the original 0.2.0 core (pc != 0 assertion)
   and passes with 0.2.1.
5. **Partial trace:** If the unwinder returns a fatal error after a valid
   reported frame, current Stacktrail ignores that return code; absent
   a user callback error it returns 0. The backend still stops safely,
   but the public Stacktrail result does not distinguish an incomplete
   trace from a complete one. This is a separate consumer API issue,
   tested and documented rather than silently changing upstream behavior.
6. **Inlined frames:** unwindtrail yields physical frames. Stacktrail's
   own symbolization reports inline frames and applies its reported
   frame skip logic. No additional unwinder function is required.

## CMake integration: necessary but insufficient for native MSVC

The current probe tries the compiler default and the libraries gcc_s,
unwind, c++abi, or c++abi plus pthread. It overwrites CMAKE_REQUIRED_LIBRARIES
on each iteration; simply linking unwindtrail after creating the target does
not fix the earlier configure-time checks.

The separate patch under integration/stacktrail/ adds an opt-in
LIBSTACKTRAIL_USE_UNWINDTRAIL option, finds an **installed** unwindtrail
package, runs the existing real-link checks with its imported
unwindtrail::itanium target, requires IPInfo in that mode, respects the
existing explicit unwind opt-out, and adds a package dependency for
installed Stacktrail consumers. The default paths are unchanged. This
patch was checked against the exact upstream revision with git apply,
and its original selection tests plus real host link probes passed.
It was not committed or pushed to the upstream repository.

Other independent blockers remain:

- Explicit MSVC/clang-cl rejection by platform_config.h.
- Required GCC/Clang __sync_* and __atomic_* builtins (the configure
  check is fatal); platform predefined macros and GNU attributes also
  need adaptation for MSVC. Other POSIX/Windows CRT differences must be
  audited as part of a complete port.
- The PE/COFF reader does not support MSVC PDB debug information; MSVC
  stack address collection alone does not provide file/line or inline
  symbolization. That requires an additional symbolization solution.

No attempt was made to remove these guards, fake atomic semantics, claim
MSVC support for the whole library, or change user-facing skip behavior.

## Regression strategy

The unmodified upstream simple.c, stacktrail.c and stacktrail.h are stored
under tests/stacktrail/upstream/libstacktrail/ with hashes and the
original BSD-3-Clause license. The two upstream CMake probe files are also
pinned. Test-only substitute internal headers and allocation/symbolization
implementations isolate the actual unwind-consuming translation units.
On MSVC a narrowly scoped test config translates their single
__attribute__((noinline)) syntax to __declspec(noinline). This does
not bypass the real Stacktrail platform header in a production build.

- 12 portable contract cases: simple/PC/full × LLVM/GCC SEH callback
  policy × IPInfo/GetIP. Actual production walk core, getter and shim
  are used with a deterministic step provider.
- The existing core.bad_frames case now rejects normal raw IP=1.
- Two CMake host tests: existing upstream selection suite against the
  patched detection module; real compile/link probes using a test-only
  static archive and imported target. No Windows behavior is claimed.
- Four native cases: real unwindtrail backend + original simple/full
  sources × LLVM/GCC modes, checking first-frame region, skip 1, early
  stop and skip exhaustion. Linux x86-64 passed; MSVC/macOS/BSD compilation/run pending.
- The native CI workflows also configure the detection probe against the
  genuinely installed unwindtrail static/shared package. Both actual Linux
  linkages passed; other platforms remain unrun here.

The original snapshot's sources retain their original license. The
test-only copy of the changed CMake probe is likewise BSD-3-Clause.
unwindtrail's production sources remain under MIT. See VALIDATION.md for
executed test results and outstanding native validation.
