# Use by stacktrail

[stacktrail](https://github.com/dirkjink/stacktrail) prints stack traces with names and
lines. Since 2027-01-01 it walks the stack with this library, through the target
`unwindtrail::itanium`. Why, and how it chooses between this library and the
unwinder of the compiler, is in its
[decision 0005](https://github.com/dirkjink/stacktrail/blob/3b4e65cc00253bae4d3927e6de538894c2b27e64/docs/decisions/0005-unwindtrail.md).

## What stacktrail needs

It calls three functions: `_Unwind_Backtrace`, `_Unwind_GetIP` and
`_Unwind_GetIPInfo`. It relies on this behavior:

- **First frame:** the first frame is the function of stacktrail that called
  `_Unwind_Backtrace`. stacktrail skips it, and as many more as its user asks for.
- **Address:** the address is the return address. stacktrail subtracts 1 to find the
  line of the call, unless `_Unwind_GetIPInfo` reports that the instruction has not run
  yet, as in a frame that a signal interrupted.
- **No frame without an address:** neither the address 0 nor a return address of 1 is
  delivered.
- **Result:** `_URC_END_OF_STACK` at the end of the stack, and an error if the unwinder
  reports a failure, no frame was found, or the walk was cut off after 4096 frames. Then stacktrail reports "the
  backtrace is incomplete". The result of a stopped walk does not matter to it.
- **Signal handlers:** stacktrail takes backtraces there. On Unix, this library itself
  allocates no memory and takes no lock.
- **Inlined functions:** the library delivers physical frames only; stacktrail adds the
  inlined functions from the debug information.

To find out whether this library supports the target, its build compiles a program
that includes `<libunwindtrail/details/platform_config.h>`
([README](https://github.com/dirkjink/unwindtrail#use)).

## Tests in this repository

`libunwindtrail/tests/stacktrail/upstream/` holds the files of stacktrail that walk
the stack, unchanged, at commit
[`3b4e65c`](https://github.com/dirkjink/stacktrail/commit/3b4e65cc00253bae4d3927e6de538894c2b27e64). The rest of stacktrail is
replaced by small substitutes.

- `libunwindtrail.stacktrail_contract.test.*` runs them on fixed frames: with both ways to
  return the result of a callback, and with and without `_Unwind_GetIPInfo`.
- `libunwindtrail-tests.stacktrail` and `.stacktrail-gcc` run them on the real stack,
  against the build tree and the installation.

stacktrail itself is not built here; its own CI does that, with the commit of this
library that it has chosen.
