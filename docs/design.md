# Design and API contract

## Separation of concerns

The prefixed API exposes a borrowed context per frame. `walk.c` owns the
platform-independent progression, callback, bounds and frame-limit logic.
There are two backends, and the system alone does not choose between them:
`windows/` calls the functions of Windows, for MSVC and clang-cl, which have
no `<unwind.h>`. `itanium/` uses the actual platform unwind runtime behind
the `<unwind.h>` of GCC or Clang, on Unix systems and with MinGW, and
shares validation, callback-result policy and accessors with the core. The
optional adapter uses macros and inline read-only functions, deliberately
avoiding exported reserved names and the MSVC exception machinery.

The walker is C code; no C++ exceptions are thrown. Native access-protection
uses a small MSVC SEH boundary around memory/metadata inspection only.
The application's trace callback is outside that boundary. An SEH guard is
not a security sandbox, and access to malformed data can still have
consequences. Metadata registrations and modules must remain valid during
a walk; the library cannot guarantee recovery from arbitrary corruption.

## x64 algorithm

1. Resolve the optional `RtlVirtualUnwind2` entry in the already-loaded
   ntdll; no global mutable resolver state. Get current thread stack limits.
2. Capture the context *inside* the selected public backtrace frame. Do
   not capture in an already-returned helper or introduce a wrapper frame.
3. For function attribution, look up a captured or interrupted PC unchanged
   or the byte immediately preceding a nonzero return address. Check that
   the lookup address maps to committed executable memory before invoking
   the Windows function lookup; check metadata range and overflow.
4. Validate the current aligned SP and readable return-slot-sized range.
   If a runtime-function entry exists, require the actual resume PC to
   be within its range and executable. Use the actual PC with
   `RtlVirtualUnwind2` (stack limits, machine-frame output, status) or
   `RtlVirtualUnwind` with `UNW_FLAG_NHANDLER` if the newer API is absent.
   Never substitute pc-1 as an instruction to decode. A return PC exactly
   at a range's end is attributable, but further unwinding stops with an
   error. Never retry a rejected modern unwind via the legacy unwinder.
5. Without an entry, simulate RET with a checked read and advance by eight
   bytes. No entry does not prove the function is a leaf.
6. Verify the resulting SP is inside limits and strictly progressing, and
   the nonzero recovered PC has a valid executable lookup address. The
   modern API's machine-frame output identifies an interrupted PC, for
   which lookup does not subtract one. Older Windows cannot supply that
   flag via the legacy API, so those exceptional frames are best effort.
   Commit the updated cursor only after validation; zero IP is an end
   marker and not delivered to the callback. In a machine frame it is an
   error: a call through a null function pointer.
7. Snapshot nonvolatile integer registers, IP, cursor SP and region start.
   The callback may request an early stop under
   either callback-result convention; a hard frame limit prevents
   unbounded work.
8. If the callback asks for language-specific data, look up the *same*
   frame and run a virtual unwind on a copy of the cursor, trying
   `UNW_FLAG_EHANDLER` and `UNW_FLAG_UHANDLER` separately. Report the
   opaque handler data only when a handler and data are returned.
   No personality/handler code is invoked. The borrowed frame remains
   unchanged, including across nested walks. This extra lookup may fail
   independently and yields zero.

The stack bounds of `RtlVirtualUnwind2` describe stack-pointer motion;
they do not guarantee that any arbitrary metadata-directed read is
safe. The legacy function does not provide status/bounds or machine-frame
output. Both paths remain best effort on malformed inputs. Guard pages
are rejected at the explicitly checked slot; no guarantee is made about
other addresses touched inside the Windows unwinder.

## Algorithm with `<unwind.h>` (Unix systems, Android, MinGW)

The directory of this backend is called `itanium/` after the
[Itanium C++ ABI](https://itanium-cxx-abi.github.io/cxx-abi/abi-eh.html), which
describes the core of `<unwind.h>`. It was written for Intel's processor Itanium,
and GCC and Clang use it on other processors as well. The name does not mean
that processor, which the library does not support.

1. CMake verifies a native compiler header and executable links for
   Backtrace/GetIP; it probes optional functions on the selected link
   line and generates a private header. The production backend does not
   see the source-compatibility include directory.
2. Both public backtrace entries are non-inlined and invoke the native
   _Unwind_Backtrace directly. The first native callback corresponds to
   the public entry, which is hidden. No additional helper is visible.
3. Translate native IP/IPInfo into a borrowed prefixed context. Record
   the unwinder's CFA and region if available. LSDA is queried lazily
   using the native callback context, valid only during that callback.
   For x86-64 only RIP is reliably reported as a general-register ID.
   With GCC for MinGW, _Unwind_GetRegionStart and
   _Unwind_GetLanguageSpecificData answer for the frame before the current
   one during a backtrace. There the region comes from
   RtlLookupFunctionEntry, and the LSDA is reported as not available.
   On Unix, _Unwind_GetRegionStart of GCC does the same for a frame without
   unwind data. So a region that equals the one before is looked up again, and
   is 0 if nothing is found. Without the enclosing lookup, which
   GCC for 32-bit ARM does not have, it is always 0 then, also in a recursion.
   32-bit ARM has unwind tables of its own (ARM EHABI). During a backtrace,
   _Unwind_GetCFA of GCC reads a variable that was never set there, so the
   stack pointer of the frame (register 13) is used. The LSDA is reported as
   not available, because frames without one get an address too. The linker
   merges neighboring functions with equal unwind data into one region.
4. The push core hides the wrapper and zero-IP terminal markers,
   rejects a return PC that would normalize to zero, caps delivered
   frames at 4,096, and stores the user callback's reason independently
   of the native unwinder's return-code mapping. Nested capture and
   simultaneous threads use only local state.
   The cap is needed: on a damaged stack whose frame links to itself, the
   unwinder of GCC never ends. On Windows the rising stack pointer already ends
   the walk. The value is a choice: a deeper recursion loses its outermost
   frames, and the result is then an error.
5. Errors of the native unwinder lead to a fatal phase-1 result, unless an
   already recorded user stop or terminal marker takes precedence.
   LLVM's unwinder reports an error as the end of the stack, and both do so at
   code without unwind data. The backend cannot tell these apart, except for a
   walk without any frame, which is an error in both backends (walk.c). GCC for
   POWER has a result of its own for code without unwind data
   (_URC_NORMAL_STOP); there it is an error. GCC for 32-bit ARM reports the end
   of the stack as _URC_FAILURE, like an error, and that counts as the end.
   No further callbacks are delivered after stop. Return-IP adjustment
   is solely the consumer's responsibility.
6. The optional enclosing lookup must know whether the unwinder looks up the
   address or the byte before it. Each call finds that out by looking up the
   first two bytes of a function of the library. This also works in a cross
   build. Without a lookup in the unwinder it yields NULL. Native unwinder
   internals own metadata discovery/progression and memory safety.
   The Windows monotonic-SP and stack-bound checks are deliberately
   not imposed on the native unwinder's CFA (which is not always SP).

The backend does not manufacture reliable register values, promise
to recover every frame, or perform a native unwinder's exception phases.
The backend keeps its state on the stack, allocates no memory and takes no
lock; the test `libunwindtrail.calls` checks that the library calls only the
unwinder. What the unwinder does is outside its control, so there is no
guarantee for signal handlers as a whole, nor for a corrupted stack.

## ABI boundaries

No exception phase/transfer API, exception object, DWARF FDE registration
or foreign exception runtime is implemented. No fake success stubs are
provided. The GCC source-mode data-relative-base query deliberately
returns the same absence value as GCC's SEH backend; it is not exposed
as a working data-relative decoder. The Windows handler data is not an
Itanium LSDA and must never be treated as one. See [ABI audit](abi-audit.md)
for the function-by-function scope and source references, and
[Differences from `<unwind.h>`](differences.md) for the deviations.
