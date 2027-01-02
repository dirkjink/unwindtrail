# 0002: Extent of the API

Status: accepted, 2027-01-01

## Context

The library had twelve public functions. Its one known user,
[stacktrail](../stacktrail.md), needs at most four of them: the two walks,
`unwindtrail_get_ip()` and `unwindtrail_get_ip_info()`. Most special cases of a platform
are in the others, and a new platform brings more. Removing a function is free only
before version 1.0.

## Decision

- **The functions of `<unwind.h>` that read the stack stay**, whether or not a known user
  needs them: CFA, registers, region, language-specific data and the enclosing function.
  The purpose of the library is that programs written for `<unwind.h>` compile unchanged.
  They are finished and tested, and where an unwinder has no answer, they give 0.
- **`unwindtrail_get_capabilities()` and `unwindtrail_try_get_gr()` stay.** Without them, a
  program cannot tell "not available" from a value of 0.
- **`unwindtrail_get_text_rel_base()` is removed**, with `_Unwind_GetTextRelBase` and
  `UNWINDTRAIL_CAP_TEXT_REL_BASE`. It had an answer only with MSVC and clang-cl, and there
  another one than its name says: the base address of the module. The LSB does not
  specify the original, and LLVM ends the program when it is called.

## Consequences

- A program for `<unwind.h>` that calls `_Unwind_GetTextRelBase` no longer compiles with
  `unwindtrail::itanium`. On Windows, `GetModuleHandleEx()` with an address of the frame
  gives the same base address.
- There is no release yet, so nothing promises that one build of 0.4.0 can replace
  another: the soname `libunwindtrail.so.0.4` stays the same, but the function is gone.
  Until the first release, build a program and the library from the same commit, as
  stacktrail does with its submodule.
- A further function needs a program that uses it, or an original in the LSB.
