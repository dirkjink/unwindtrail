# Architecture & Appropriateness Analysis — unwindtrail / libunwindtrail

1. Identification of the Codebase
   - **Repository** — `https://github.com/dirkjink/unwindtrail.git`
   - **Commit (full object ID, SHA-1 object format)** — `ae6c96f77e7779cf4da898ad853b450b504512d7`
   - **Reference (branch/tag)** — `refs/heads/main`, equal to `origin/main`. The repository has no tag.
   - **Working tree** — Clean before this report was created: no staged, unstaged, deleted, renamed or untracked path. Ignored build output exists in `./build/` and `./site/`. The reviewed source state is fully given by the commit.
   - **Applied architectural rules** — At the analyzed commit, unmodified: `./docs/decisions/0001-adopt-cmake-canonical.md` (the only ADR, status accepted, 2026-12-31), `./docs/design.md`, `./CONVENTION.md`, `./.github/scripts/check-layout.cmake`, `./libunwindtrail/.clang-tidy`. External: the specification of cmake-canonical at commit `476f844`, which the ADR pins. This review follows `architecture-review-c23.md`, which is not under version control; SHA-256 `dea55cc8d5a317ed1458d7269ae0762d3dac031eb868e29619ecc6949ccfd127`.
2. Scope of the Analysis
   - **Included** — `./libunwindtrail/` with the targets `libunwindtrail` (`unwindtrail::unwindtrail`) and `libunwindtrail-itanium` (`unwindtrail::itanium`), both backends, static and shared; the build, CI and documentation structure in `./CMakeLists.txt`, `./CMakePresets*.json`, `./.github/` and `./docs/`.
   - **Excluded** — Internals of `./libunwindtrail/tests/stacktrail/upstream/` (copied third-party files), of the release, docs, Scorecard and CodeQL workflows, and of the Python scripts. Correctness, security and style reviews. Generated headers `export.h`, `version.h` and `itanium_features.h` are not reviewed in detail. `itanium_features.h` selects code in the itanium backend, so its generator `./libunwindtrail/cmake/libunwindtrail-itanium-unwinder.cmake` is in scope.
   - **Test code** — An analysis subject, with the full assessment of Phase 2 (A and B).
   - **External evidence** — The known consumer stacktrail, read at commit `3b4e65cc00253bae4d3927e6de538894c2b27e64` (its `master`; source read from its merged parent `4e3b40f67aef85ce0c1c16c15650c9c7fb19620f`).
3. Analysis Environment & Tools
   - **Target environment** — Hosted. Effective flags were read from an existing local build, `./build/ci/compile_commands.json`: x86_64-linux-gnu, GCC 13.3.0, `-std=c2x` without GNU extensions, `-O3 -fvisibility=hidden -fasynchronous-unwind-tables`, definition `LIBUNWINDTRAIL_STATIC_DEFINE`, no forced include, glibc 2.39, GNU ld 2.42. GCC 13 treats `-std=c2x` as a draft mode of C23. That build is from 2027-01-01 01:22 and **predates the 32-bit commits**, so it supports statements about flags and symbols only where the current source agrees. `__STDC_VERSION__` was not recorded: [MISSING - please supply] a preprocessor run per compiler.
   - **Supported toolchain matrix** — GCC 13 or Clang 18 and newer, AppleClang, Intel icx, MSVC 19.44 or newer, clang-cl, MinGW-w64. Systems: Linux, Android, macOS, FreeBSD, OpenBSD, NetBSD, DragonFly BSD, Windows. Processors: x86-64, x86, arm64, armhf, riscv64, ppc64le. Sources: `./README.md:26-37` and `./docs/validation.md`. C libraries, SDKs and linkers other than the local ones: [MISSING - please supply] CI logs per job.
   - **Consumer contract** — The library is built in C23 (`PRIVATE`). The headers are promised for C99 and C++ (`./libunwindtrail/CMakeLists.txt:50-55`, ADR 0001, row CMK-6).
   - **Distribution and compatibility** — Source, static archive and shared library, as a CMake package. During 0.x a new minor version may break API and ABI: soname `libunwindtrail.so.0.4`, `SameMinorVersion` (`./libunwindtrail/CMakeLists.txt:35-48`). No release exists. No persisted or exchanged data.
   - **Build system** — CMake 4.5.1 and Ninja 1.11.1 locally; CMake 3.28 is the minimum. vcpkg in manifest mode, without any dependency.
   - **Analysis tools used** — Reading of sources and history; `nm`, `size` and `readelf` on existing artifacts; GitHub Actions results through `gh`. No build, no consumer compilation and no conformance check was started for this review, because the review rules require separate approval for that.
4. Placement & Output
   - **Working directory (workdir)** — `/home/dirk/IdeaProjects/unwindtrail`
   - **Report output path** — `./docs/assessment/ARCHITECTURE_REVIEW-2027-01-01T21-29-28.md`
   - **Scope root** — `./`
   - **Path convention for findings** — `./libunwindtrail/libunwindtrail/walk.c:25` for a source location, a target name or a directory for a unit. Paths in the repository of stacktrail are marked "stacktrail:".

## 1. Executive Summary

The architecture of the library fits its problem. A small core, two backends chosen at build time and an optional source adapter solve a task that really differs between platforms, and nearly every special case in the code has a documented, platform-specific reason. There is no dependency cycle, no mutable global state and no allocation, and only the twelve documented functions are exported. No critical or high finding was confirmed.

The larger mismatches lie around the library, and missing structure outweighs excess. The project still documents and tests an integration with stacktrail that stacktrail replaced on 2027-01-01 by a different one (finding 1). That real integration depends on a header the library declares internal (finding 2). Facts about platforms are kept by hand in many places, and one copy is already out of date (finding 3). Two promises have no check in this repository: interrupted frames on the real unwinder (finding 4), and headers usable from C99 and C++ (finding 5). The excess consists of general template machinery with nothing to vary here, at a small measured cost (findings 7 and 8). Before version 1.0 the most valuable decision is which functions beyond those used by stacktrail belong to the lasting API (question 11).

**Test verdict**

- **Testability of the architecture** — Good. The core is tested with made-up frames and no system service, a step of the Windows backend with made-up function tables and a replaced `RtlVirtualUnwind2`. The itanium backend calls the unwinder directly, so its translation logic needs a real stack; that is proportionate for a thin layer.
- **Actual use and shape of the suite** — 19 CTest entries in the existing Linux GCC build: 12 unit-level ones, including three compile checks and a corpus replay, and 7 functional ones. The mix follows the written strategy of testing in the build tree and against the installation. Executables are small, there is no framework, and the whole Linux GCC 13 CI job took 19 s.
- **Most significant gaps and anomalies**
  - The tests for stacktrail check a superseded option and an old snapshot (finding 1).
  - No frame interrupted by a signal, and no failing walk, reaches the itanium backend in a test (finding 4).
  - No test compiles a header as C99 or C++ (finding 5).
  - The stacktrail contract test runs on the pull core, which Unix and MinGW do not use (finding 6).
- **Not assessable** — Behavior on real armhf hardware, and CI results for the analyzed commit: its Build run 53194433622 was still queued.

## 2. Problem baseline & methodology

**Domain.** Read-only backtraces of the current thread for C and C++, with the unwinder the platform already has, and source compatibility with the reading part of `<unwind.h>` (`./README.md:15-24`). Explicitly out of scope: exceptions, symbol names, other threads.

**Scale.** 1470 lines of production code and headers, 850 lines of CMake in the package, and 2548 lines of tests without the copied upstream files. Around them are 4570 lines in `./.github/scripts/` and 2007 lines in workflows and actions. Lines are counted with `wc -l` over tracked files, comments included. The commits come from one maintainer and from Dependabot. No latency, throughput or memory requirement is documented, and the code makes no performance claim.

**Known consumers.** One: stacktrail. Since pull request 67 its `master` uses unwindtrail by default, as the submodule `external/unwindtrail` at commit `bd126a5723b008e8e43c75fcafeb4f07671c5784` or as an installed package (stacktrail: `docs/decisions/0005-unwindtrail.md`). It compiles in C17. Other consumers are unknown: absence was checked only in a few local repositories.

**Decisions.** ADR 0001 is accepted and not superseded. It justifies the template, its layout and its checks, and lists the deviations. It does not decide the extent of the API, the two cores or the relation to stacktrail.

**Graphs.**

- *Targets:* `unwindtrail::itanium` → `unwindtrail::unwindtrail` → unwinder (the compiler driver, an explicit library, or `kernel32`). Acyclic. `PRIVATE`, `PUBLIC` and `INTERFACE` match the needs. The adapter directory reaches only programs that link the adapter.
- *Includes:* `walk.h` → `libunwindtrail.h` → `export.h`; `itanium.h` → `platform_config.h`, `libunwindtrail.h`. Acyclic. Private headers are not installed (checked in an existing installation tree).
- *Link:* the static archive has two objects, `walk.c.o` (1744 bytes text) and `backtrace.c.o` (986 bytes), in the existing GCC 13 Release build. The shared library exports exactly the 12 public functions.

**Traced flows.**

- *Normal, Unix:* `unwindtrail_backtrace()` puts the walk state on its stack → `_Unwind_Backtrace()` → `receive_native_frame()` translates the frame → `unwindtrail_push_frame()` checks it and calls the user → `unwindtrail_push_finish()` gives the result. The public function owns the state, and the native context is borrowed only during the callback.
- *Normal, Windows:* `unwindtrail_backtrace()` captures the context → `unwindtrail_walk()` calls `unwindtrail_x64_step()` in a loop and then the user.
- *Failure:* a step that fails on Windows leaves the cursor unchanged and ends with `UNWINDTRAIL_FATAL_PHASE1_ERROR`; access faults are caught only around metadata, not around the user's callback. On Unix the native result is mapped by `native_end()`, unless the user stopped first. Every step has an owner; there is nothing to release.

**Conformance checks.** `check-layout.cmake`, clang-tidy, the check of supported targets and the reproducibility check are *configured*. They were *executed* and passed as jobs of Build run 53187949918 for commit `0ec401f`. For the analyzed commit the result is unknown. The run for `b281157` failed in its first attempt only because a macOS job got no runner (finding 10).

**Package check.** CI builds the functional tests against an installation, static and shared. They use C23 only.

**Blind spots.** No build was made. Windows, macOS and BSD statements rest on source and CI results. Reach of documentation copies was counted by reading, not by a tool.

## 3. Statistics

| Severity | Count | Findings |
| --- | --- | --- |
| Critical | 0 | |
| High | 0 | |
| Medium | 5 | 1–5 |
| Low | 5 | 6–10 |
| **Confirmed** | **10** | |
| Open questions | 3 | 11–13 |

By kind: over-engineering 3 (7, 8, 9), under-engineering 6 (2, 3, 4, 5, 6, 10), drift 1 (1). Systemic patterns: 2.

## 4. Ranking table

| Unit | Score | Rationale | Review depth |
| --- | --- | --- | --- |
| `./libunwindtrail/libunwindtrail/libunwindtrail.h`, `itanium.h`, `compat/unwind.h` | 5 | public contract, compiled into consumers | full |
| `./libunwindtrail/libunwindtrail/itanium/backtrace.c` and `./libunwindtrail/cmake/libunwindtrail-itanium-unwinder.cmake` | 5 | all systems but one; special cases split between C and CMake | full |
| Integration with stacktrail: `./docs/stacktrail.md`, the patch, `./libunwindtrail/tests/stacktrail/discovery/` | 5 | contract with the only known consumer | full for the named parts, except `discovery/CMakeLists.txt` (searched); stubs and upstream sources not reviewed |
| `./libunwindtrail/libunwindtrail/walk.c`, `private/walk.h` | 4 | shared core, two ways to walk | full |
| `./libunwindtrail/libunwindtrail/windows/backtrace.c`, `private/windows_x64.h` | 4 | own unwinding loop | full |
| `./libunwindtrail/libunwindtrail/details/platform_config.h` | 4 | decides what is supported; installed | full |
| `./libunwindtrail/CMakeLists.txt` | 4 | targets, package, variants | full |
| Unit and functional tests of the library | 3 | evidence for the contract | full for the tests of core, backends, contract and adapter |
| `./.github/` workflows and scripts | 3 | four times the size of the library | targeted: `build.yml` (jobs, gate), `bsd.yml`, `targets.yml`, the platform, cross, standalone and layout scripts |
| `./docs/`, `./README.md`, `./CHANGELOG.md` | 3 | repeated facts | full |
| `./CMakePresets*.json`, `./vcpkg*.json` | 2 | build policy from the template | targeted: toolchain and warning flags |
| Fuzz target | 2 | test infrastructure | full for `walk.fuzz.c`; replay program not reviewed |

## 5. Findings as a checklist

Status of 2027-01-01, added after the review: 11 of the 13 points are done or decided, in pull requests #11 and #12; 7 and 8 stay as they are on purpose. Only the check marks and the lines "Status" are new. The rest of the report, with its line numbers, describes commit `ae6c96f`.

### 🔴 Critical

None.

### 🟠 High

None.

### 🟡 Medium

- [x] **1.** [`./docs/stacktrail.md`, `./docs/stacktrail-discovery.patch`, `./libunwindtrail/tests/stacktrail/`] {Medium} {high} {Drift} {Version & Data Compatibility}
  - **Short description** — The documented and tested integration with stacktrail is not the one that stacktrail uses. Maintainers of both projects are affected.
  - **Actual structure** — The patch and its copy in `discovery/` add the option `LIBSTACKTRAIL_USE_UNWINDTRAIL` (off by default) to a snapshot of stacktrail at `b079a266a0a901ea0219b25bc4b904f0753d475c`. Two CTest entries, `stacktrail-selection` and `stacktrail-discovery`, test that module. stacktrail itself now has `LIBSTACKTRAIL_UNWINDER` with the default `auto`, and builds unwindtrail from a submodule.
  - **Solved problem / justification** — The snapshot protected a planned integration before it existed, and the unchanged sources still show that a program for `<unwind.h>` compiles. The patch and the selection test have lost their purpose. ADR 0001 (row DEP-12) justifies the copy of files "at one commit", not its age.
  - **Cost** — One of the 19 tests in the build tree, a second test that runs only against an installation, a 60-line patch, its second copy and a 162-line page describe a state that nobody uses. The larger risk is a missing check: stacktrail now reports "the backtrace is incomplete" whenever a complete walk does not return `_URC_END_OF_STACK`. No stacktrail source in this repository depends on that result.
  - **Evidence** — `./docs/stacktrail.md:93-94` and `./libunwindtrail/libunwindtrail/stacktrail_contract.test.c:180` say that stacktrail ignores the final result. stacktrail: `libstacktrail/libstacktrail/private/unwinder.h` and `simple.c` evaluate it since commit `4e3b40f`, merged as `3b4e65c`. The option `LIBSTACKTRAIL_USE_UNWINDTRAIL` does not occur in stacktrail at that commit.
  - **Proportionate alternative** — Retire the patch and the tests of the patched module, and move the snapshot to the current stacktrail commit, so that the contract test covers the evaluated result. stacktrail's own tests already cover its choice of the unwinder.
  - **Reversibility** — Easy; only tests and documents. Waiting increases the distance between both projects with every change.
  - **Status (2027-01-01)** — Done in `f4ae3b4` (#11). The tests use the sources of stacktrail at `3b4e65c` and check that it reports an incomplete trace. The patch and the tests of its module are removed.

- [x] **2.** [`./libunwindtrail/libunwindtrail/details/platform_config.h`, target `libunwindtrail`] {Medium} {high} {Under-engineering} {Library & ABI Boundaries}
  - **Short description** — A consumer that builds the package in its own tree has no supported way to ask whether the target is supported. The known consumer therefore uses an internal header.
  - **Actual structure** — The package stops with `FATAL_ERROR` or `#error` on an unsupported target. The knowledge is in `platform_config.h`, which calls itself "no part of the API" (lines 7-9).
  - **Solved problem / justification** — Stopping is right for a direct build, and the header must be installed because `itanium.h` needs it (ADR 0001, row PLAT-4). Neither serves a consumer with a fallback. README, design, ADR and the CMake files offer no query.
  - **Cost** — One of one known consumers depends on a file that may change or move without notice. It also repeats a compiler requirement, because the header does not check for C23.
  - **Evidence** — stacktrail: `CMakeLists.txt:62-79` compiles a probe that includes `<libunwindtrail/details/platform_config.h>` and tests `nullptr`, `bool` and `static_assert` by itself. A failed probe silently selects the compiler's unwinder, so renaming the header would switch the consumer over without an error.
  - **Proportionate alternative** — Declare one way to ask as supported: either promise this use of the header, or offer a small documented probe in the package. The first costs a sentence and a test, the second separates the promise from the macros.
  - **Reversibility** — Easy now, with one consumer and no release. After 1.0 the location becomes a de facto promise.
  - **Status (2027-01-01)** — Done in `06c5e58` (#11). Including the header in a compile check, and its path, are part of the API; its macros stay internal. The README shows the check, and a test includes the header.

- [x] **3.** [`./README.md`, `./docs/`, `./libunwindtrail/CMakeLists.txt`, `platform_config.h`, `./.github/`] {Medium} {high} {Under-engineering} {Consistency}
  - **Short description** — What is supported, and how each function differs per platform, is maintained by hand in many places.
  - **Actual structure** — Supported targets appear in the flags, comments and error text of `platform_config.h`, the check of targets, a comment in `CMakeLists.txt:414-417`, two places in the README, the ADR, the validation page, the changelog and the workflows. Differences per function appear in the README, `differences.md`, `abi-audit.md`, `design.md` and the public header. Special cases of one unwinder are split too: the missing LSDA of MinGW and ARM is decided in CMake, region, CFA and result in `backtrace.c`.
  - **Solved problem / justification** — Header, target check and CI matrix are independent on purpose: the check is worth something only because it does not read the header's list. Reference and overview serve different readers. Neither reason covers the repeated prose.
  - **Cost** — Four platform commits on 2027-01-01 touched 12, 7, 15 and 5 files (`06092e8`, `f06ff2b`, `b615f67`, `f0eda1f`), and each needed a further commit for the validation page. The smallest one extended one condition. Five of the nine commits that ever touched the validation page come from this one series.
  - **Evidence** — A copy is already wrong: `./README.md:87-88` names only MinGW as a platform where `_Unwind_GetLanguageSpecificData` gives 0, while `./docs/differences.md:22-23` and `./README.md:73` also name 32-bit ARM. The layout and documentation checks do not compare such statements (outside the check scope).
  - **Proportionate alternative** — Keep one table of platforms and one of differences, and link to them from the other places. Keep the independent checks. Generating the pages would be too much for this size.
  - **Reversibility** — Easy, documents and comments only. The cost of waiting grows with each platform.
  - **Status (2027-01-01)** — Done in `06c5e58` (#11), as far as proportionate. The README no longer repeats the differences and the excluded processors, which also removed the wrong statement; the comment in `CMakeLists.txt` refers to the check script. The public header, `differences.md` and `abi-audit.md` still describe each function for their own readers.

- [x] **4.** [`./libunwindtrail/libunwindtrail/itanium/backtrace.c:79-143`, target `libunwindtrail-tests.itanium`] {Medium} {high} {Under-engineering} {Testability & Test Architecture}
  - **Short description** — Two parts of the contract of the itanium backend have no automated test here: a frame interrupted by a signal, and a walk that the unwinder ends with an error.
  - **Actual structure** — `receive_native_frame()` forwards the flag of `_Unwind_GetIPInfo()`, and `native_end()` decides between end and error, with a rule of its own for ARM. The functional test accepts either value of the flag and creates no interrupted frame.
  - **Solved problem / justification** — The gap is documented (`./docs/validation.md:74`), but without a reason. The architecture permits the test: a signal handler on a Unix system needs no new seam. MinGW has no such signal frames and can be left out.
  - **Cost** — A wrong flag shifts the reported address by one byte, which can name the wrong line or function. The result decides whether the known consumer reports an incomplete trace. Every new platform runs through both parts without a check; four were added in the last series.
  - **Evidence** — A search for `sigaction`, `raise(` and the usual signal names in `./libunwindtrail/` finds nothing, and no test is built without unwind tables. `push.test.c` covers the core with both flag values, not the backend. stacktrail has a test that takes a backtrace in a handler, at its pinned version only.
  - **Proportionate alternative** — Add one functional case with a signal, and for ARM one caller without unwind tables. This costs a few lines in the existing driver, and possibly an exception for an emulator that lacks the signal frame.
  - **Reversibility** — Easy, additive.
  - **Status (2027-01-01)** — Done in `7d0c1eb` and `382afce` (#11): a backtrace in a signal handler, and on 32-bit ARM a caller without unwind tables. The signal part is left out on Windows, and in QEMU for i386 and ppc64le, where the unwinder of GCC itself crashes.

- [x] **5.** [`./libunwindtrail/libunwindtrail/libunwindtrail.h`, `itanium.h`, `./libunwindtrail/tests/`] {Medium} {high} {Under-engineering} {Library & ABI Boundaries}
  - **Short description** — The headers are promised for C99 and C++, but nothing in the repository checks it.
  - **Actual structure** — The library requires C23 privately, so consumers keep their own mode. All test programs, also those against the installation, are built with `c_std_23` or the equivalent for MSVC.
  - **Solved problem / justification** — Keeping C23 private is a good decision, and ADR 0001 (row CMK-6) gives the reason. The promise is a central part of the offer: "for C and C++" (`./README.md:15`).
  - **Cost** — The team writes C23 daily, and a single `nullptr`, `static_assert` or enum with a fixed type in a header would pass all CI jobs and break users. The six installed headers are the reach.
  - **Evidence** — `./libunwindtrail/tests/CMakeLists.txt:13` enables only C, lines 31-35 set C23; the repository has no tracked `*.cpp` file. Indirect evidence exists for C17 only: stacktrail compiles its sources with `c_std_17`. Whether the headers work today in C99 and C++ was **not verified**, since that needs a build; reading found no C23 syntax in them.
  - **Proportionate alternative** — Compile the existing example once in the lowest promised C mode and once as C++, against the installation. This adds a second language to the functional tests, so every platform job then needs a C++ compiler.
  - **Reversibility** — Easy. After a release a break would already have reached users.
  - **Status (2027-01-01)** — Done in `6f586e4` and `382afce` (#11). Two programs use every public function in C99 and C++98, against the build tree and the installation. No break was found. MSVC has no switch for these standards and uses its default.

### 🟢 Low

- [x] **6.** [`./libunwindtrail/libunwindtrail/walk.c:25-71` and `:111-144`] {Low} {high} {Under-engineering} {Consistency}
  - **Mismatch** — The pull core (`unwindtrail_walk`) and the push core (`unwindtrail_push_frame`) each implement the check of policy and address, the frame limit and the mapping of the result. Two control flows are justified: Windows is stepped, `<unwind.h>` calls back. The repeated rules are not.
  - **Cost** — A change to one of the four rules needs two places and two test files. Each build uses one core and carries the other. On Unix and MinGW the contract test runs the core that these systems do not use.
  - **Evidence** — `itanium/backtrace.c` calls only the push functions, `windows/backtrace.c:290` only the walk; `stacktrail_contract.test.c:72` calls `unwindtrail_walk()` on every platform. The fuzz target and the unit tests cover both cores.
  - **Alternative** — Let the pull loop deliver its frames through the push state and keep only the stack checks of its own. The gain is small, so this fits best with a change that touches the rules anyway.
  - **Status (2027-01-01)** — Done in `a88d41c` (#11). `unwindtrail_walk()` delivers its frames through the push core and keeps only the stack checks.

- [ ] **7.** [`./libunwindtrail/CMakeLists.txt:79-89`, `./.github/scripts/check-platforms.sh`, job "Platform switches"] {Low} {high} {Over-engineering} {Preprocessor & Configuration}
  - **Mismatch** — `LIBUNWINDTRAIL_PLATFORM` offers `auto` and the single value that `auto` chooses anyway. The CI job for it rebuilds the variant of the preset `ci`.
  - **Justification checked** — ADR 0001 (row PLAT-2) explains why foreign backends are refused, but not why the switch remains. The script still says that every directory must build on Linux, which cannot be true here.
  - **Cost** — One public option, one script of 98 lines and one job of 29 s with three configurations per Build run (53187949918).
  - **Alternative** — Derive the directory from the target without an option and drop the job, as a further deviation in the ADR. This removes a value that a user might already set, so it belongs before 1.0.
  - **Status (2027-01-01)** — Not changed, on purpose: the switch comes from the template, and a deviation would cost more in every update than it saves.

- [ ] **8.** [`./vcpkg.json`, `./CMakePresets.policy.json:25-28`, `./.github/`] {Low} {high} {Over-engineering} {Physical Design & Build Topology}
  - **Mismatch** — The presets require vcpkg although the manifest lists no dependency, and the workflows support nested workspaces although none exists.
  - **Justification checked** — ADR 0001 accepts the template as a whole, and its value is real: the six scripts compared with commit `476f844` differ in only 2 to 12 lines, and the policy file is identical, so updates stay cheap. Warnings, tests, scans and reproducibility are used. vcpkg and nested workspaces serve nothing here at present.
  - **Cost** — Every contributor needs vcpkg for the commands in `./CONTRIBUTING.md`. Fourteen jobs set it up in 4 to 6 s each, 67 s of computing time per Build run (53187949918). The job for nested workspaces is always skipped.
  - **Alternative** — Leave it in place as long as the template is followed, or solve it there with presets that work without vcpkg. A local deviation would cost more in every update than the seconds it saves.
  - **Status (2027-01-01)** — Not changed, on purpose, as the alternative recommends.

- [x] **9.** [`./libunwindtrail/libunwindtrail/walk.c:27-34`, `:48-50`, `:64-66`, `:88`] {Low} {high} {Over-engineering} {Over-Engineering}
  - **Mismatch** — Internal functions repeat checks for null pointers, unknown policies and a zero limit that their callers exclude. The check before delivery in lines 48-50 cannot become true: reaching the limit already stops the walk in lines 56-58.
  - **Justification checked** — The checks of addresses, ranges and stack limits guard foreign data and are needed. For the others no source gives a reason; the functions are hidden in the shared library, and the two production callers pass constants.
  - **Cost** — A few branches and test cases that a reader must understand as unreachable. No measurable run time was established.
  - **Alternative** — Keep the checks at the public functions and at foreign data, and treat the rest as preconditions.
  - **Status (2027-01-01)** — Done in `a88d41c` (#11). The unreachable check before the delivery and those for a null state, an unknown policy and a limit of zero are removed. The range checks keep their tests for null pointers.

- [x] **10.** [`./.github/workflows/build.yml:189-210` and `:757-796`] {Low} {high} {Under-engineering} {Physical Design & Build Topology}
  - **Mismatch** — The required check "Build" fails if GitHub has no free macOS runner. The project keeps outside servers from blocking pull requests elsewhere: that is the stated reason for the separate workflow "BSD".
  - **Justification checked** — A failing macOS test must block. A job that never started says nothing about the code, and the gate does not tell the two apart.
  - **Cost** — One of nine Build runs on `main` so far: the first attempt of run 53188951391 waited 15 minutes, was reported as failed, and needed a manual restart. Nine runs are too few for a rate.
  - **Evidence** — GitHub's annotation reads "The job was not acquired by Runner of type hosted even after multiple attempts"; the job has no steps.
  - **Alternative** — Let the gate report a job that never got a runner as a warning, or move macOS to a workflow that is not required. Either one weakens the guarantee for macOS a little.
  - **Status (2027-01-01)** — Done in `a527145` (#11). "Build" only warns if GitHub provides no runner for macOS. A job that fails or exceeds its time limit still fails it.

### ❔ Open questions

- [x] **11.** [`./libunwindtrail/libunwindtrail/libunwindtrail.h`] {Open question} {potentially Medium}
  - **Affected unit/scope** — Eight of the twelve public functions: everything except `unwindtrail_backtrace`, `unwindtrail_backtrace_gcc`, `unwindtrail_get_ip` and `unwindtrail_get_ip_info`. Most clearly `unwindtrail_get_text_rel_base`, which works only with MSVC and clang-cl and has an adapter name only in the GCC mode, and the registers, which are complete on no platform.
  - **Unresolved premise** — Whether anyone needs them. The purpose "programs for `<unwind.h>` compile unchanged" supports them. The known consumer does not use them (`./docs/stacktrail.md:42-44`).
  - **Needed evidence** — A named program that uses them, or a decision record on the extent of the API.
  - **Potential impact** — Without a need, several special cases for MinGW and ARM (LSDA, region, CFA), capability bits and tests serve no one, and removing them is free only before 1.0. With a need, the present design is proportionate.
  - **Status (2027-01-01)** — Decided in `cac8b69` (#12), decision 0002: `unwindtrail_get_text_rel_base()` is removed, the other functions stay.

- [x] **12.** [`./README.md:142`] {Open question} {potentially Medium}
  - **Affected unit/scope** — Backtraces in signal handlers on Unix.
  - **Unresolved premise** — The README says "not safe in signal handlers". stacktrail relies on it in practice, tests it, and plans to check again at every update (stacktrail: `docs/decisions/0005-unwindtrail.md`, "Signal handlers").
  - **Needed evidence** — A decision whether the library promises at least that its own code neither allocates nor locks on Unix. The code read here does neither; the unwinder below it is outside the library's control.
  - **Potential impact** — With such a promise a test belongs in this repository, together with finding 4. Without it, the consumer depends on an accident of the implementation.
  - **Status (2027-01-01)** — Decided in `a263af6` (#12): on Unix, the library itself allocates no memory and takes no lock. The test `libunwindtrail.calls` checks it. The unwinder below it is not covered.

- [x] **13.** [`./libunwindtrail/cmake/libunwindtrail-itanium-unwinder.cmake:107-157`] {Open question} {potentially Low}
  - **Affected unit/scope** — `unwindtrail_find_enclosing_function()` and the optional queries, in installed packages.
  - **Unresolved premise** — The correction by one byte and the available queries are fixed when the library is configured. If the compiler driver supplies the unwinder, no library is recorded, so a program built with another unwinder would use a static archive with the wrong settings. Whether anybody combines them like this is unknown.
  - **Needed evidence** — A static package built with GCC and linked into a program of Clang with LLVM's unwinder, and a statement whether that is supported.
  - **Potential impact** — If it is supported, the settings need a check at the consumer. If not, a sentence in the README is enough; today it only warns against two unwinders in one process.
  - **Status (2027-01-01)** — Answered in `06c5e58` (#11) by a sentence in the README: a static library fits only programs with the unwinder it was built with. No check at the consumer was added.

## 6. Systemic patterns

1. **Knowledge copied by hand without a check** (findings 1 and 3). Facts about platforms, functions and the consumer are written down again where they are read. Examined: the 7 documents named in finding 3, the public header, the CMake comments and the files for stacktrail. Two outdated statements were found: the missing ARM note in the README, and the claim that stacktrail ignores the final result. The count comes from reading and is a lower bound. Common cause: each page is complete in itself, and no page is named as the source.
2. **General template machinery without variation here** (findings 7 and 8). Platform switch, vcpkg and nested workspaces come from a template for many packages; this project has one package, no dependency and one possible backend per target. Examined: all 15 jobs on which "Build" depends, of which one never runs and one repeats another. Extrapolation to the parts of `./.github/` that were not read is not justified.
