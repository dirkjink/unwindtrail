# 0001: Adopt cmake-canonical

Status: accepted, 2026-12-31

## Context

unwindtrail had a build system, directories and checks of its own. The
template [cmake-canonical](https://github.com/dirkjink/cmake-canonical) is a
CMake workspace of packages after P1204R0, whose
[specification](https://dirkjink.github.io/cmake-canonical/spec/) states the
rules, each with an ID.

## Decision

- The project follows the template at commit `476f844`, names and formatting
  included. It is one library package, `libunwindtrail`.
- The names of the functions, types and enumerators stay. The package, the
  headers, the macros and the options are renamed, without compatibility
  headers at the old paths: the repository has no tag and no release. The version is 0.4.0.
- The change came in separate commits: files moved without a change of their
  content, the build system, formatting (listed in `.git-blame-ignore-revs`),
  conventions. So `git log --follow` and `git blame` still lead to the
  original commits, as long as the branch is merged and not squashed.

## Where the project differs from the template

| Rule | Difference | Reason |
| --- | --- | --- |
| CMK-6 | C23 is `PRIVATE`, not `PUBLIC`. With MSVC, `/std:clatest` is set as an option | The public headers need only C99 or C++, so a program chooses its standard itself. Older versions of CMake know no C23 for MSVC. |
| CODE-1 | Two functional tests are in C99 and one in C++98 | They show that programs in these languages can use the public headers. |
| CODE-2 | The backends and tests use `__try`, `__declspec(noinline)` and `__attribute__((noinline))` where their compilers have them | Only structured exception handling catches an access violation on Windows, and a walk must start at a known frame. Standard C has neither. |
| CODE-2 | The test of a walk in a signal handler uses `__builtin_trap()` without a fallback | The signal must come from an instruction in the function itself. `raise()` would interrupt a function of the C library. |
| CODE-31 | Results of `fprintf()` and `printf()` for messages of the tests, and of `fclose()` on a file that was only read, are not checked | The exit code is the result of a test, and there is no other place to report that a message was lost. After reading, no data can get lost. The example checks its output, as that is its purpose. |
| CODE-33 | Code that MSVC compiles uses `NULL`, `<stdbool.h>` and `_Static_assert` | MSVC 19.44 does not implement all of C23. |
| CMK-7, LAY-2 | The package has a second target, `unwindtrail::itanium` | It is one header with macros for the library, of no use without it. |
| CODE-9 | `libunwindtrail/compat/` is an include directory of its own for users of `unwindtrail::itanium` | Programs include `<unwind.h>` without a prefix; that is the purpose of the header. |
| CODE-9 | Tests include their own headers by the path below `libunwindtrail/tests/` (`<support/check.h>`) | The tests are never installed and also build on their own, against an installation. With the prefix, the names would look like headers of the library. |
| CODE-20 | Types, enumerators and macros that only tests use have no package prefix | The prefix prevents clashes between libraries. A test is a program of its own. |
| CODE-21 | A header of the test with stacktrail defines `__attribute__` as a macro for MSVC | The files of stacktrail stay unchanged and use the attribute. |
| CODE-39 | The macros in `itanium.h` have the names of `<unwind.h>` (`_Unwind_GetIP`), and the enumerators the prefix `UNWINDTRAIL_` | Programs written for `<unwind.h>` must compile unchanged. |
| PLAT-2 | `LIBUNWINDTRAIL_PLATFORM` accepts only the directory of the target: `windows` for MSVC and clang-cl, else `itanium` | Each directory calls the unwinder of its target and cannot be built elsewhere. A backend that only pretends to work would hide that. |
| PLAT-4 | `platform_config.h` is in `details/`, not in `private/` | The public header `itanium.h` needs it. Programs may include it to find out whether the target is supported; its macros stay internal. |
| TEST-1 | `libunwindtrail.stacktrail_contract.test` has four targets from one source | It is compiled with four sets of macros, and the names of targets must differ. |
| DEP-12 | Four files of stacktrail are copied into `libunwindtrail/tests/stacktrail/upstream/`, unchanged and with their license | The test needs exactly these files at one commit, and builds two of them outside their project. |
| QA-4 | clang-tidy does not see the code for Windows, nor the files of stacktrail | The preset `tidy` runs on Linux and checks what is compiled there. Names and suppressions in the Windows code depend on reviews. |
| QA-3 | Two more checks of clang-tidy are off, with the reasons in `libunwindtrail/.clang-tidy` | One does not fit a library that handles addresses as numbers, the other needs all of C23. |
| TOOL-2 | CI also builds on Linux arm64, armhf, i386, riscv64 and ppc64le, macOS and Windows, there with MSVC, clang-cl and MinGW (part of "Build"), on the BSDs (workflow "BSD"), and on Android and with icx (workflow "Targets") | The library exists for these platforms. |
| QA-9, "Build workflow" | On `main`, the workflows "Build", "BSD" and "Targets" run at night and not on every push. They are planned from 20:17 UTC, because GitHub starts scheduled runs hours late. A night without a new commit skips the jobs that build, test or scan; on Mondays everything runs. CodeQL, Scorecard and the documentation still run on every push | With about 50 jobs, a run on `main` takes the runners from open pull requests, which were already checked before the merge. The price: a conflict between two pull requests that pass on their own is found up to a day later. |
| PRE-1, PRE-4 | Linux arm64, macOS, Windows and the BSDs are built without presets | The presets need vcpkg for x64-linux and have the warning flags of GCC and Clang. The package has no dependencies. |
| REL-7 | [actions/attest](https://github.com/actions/attest) signs the provenance, not the SLSA generator | The generator was archived in December 2026. The attestation gives SLSA build level 2; level 3 would need the build in a reusable workflow of its own. |
| Making a release | A pushed tag starts the release workflow, which prepares a draft with all assets. In the template, publishing the release starts it | A release is never public without its assets. |

The CI job for macOS does not make the check "Build" fail if GitHub
provides no runner; the run then shows a warning.

The rules themselves are not repeated here: `docs/spec/` and `docs/guide/` in
comments and documents mean the pages of the template.
