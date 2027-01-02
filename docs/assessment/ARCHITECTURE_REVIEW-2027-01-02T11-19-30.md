# Architecture & Appropriateness Analysis — unwindtrail 0.4.0

1. Identification of the Codebase
   - **Repository** — `https://github.com/dirkjink/unwindtrail.git`
   - **Commit (full object ID, SHA-1 object format)** — `f30bcd609dc09a5ac205ee5d39120a39758909d3`
   - **Reference (branch/tag)** — `refs/heads/fix/assessment-leftovers` (pull request 17, open), no tag in the repository
   - **Working tree** — Clean before the report was created: no staged, unstaged, deleted, renamed or untracked paths, no submodules. Ignored build output exists in `./build/` and was not used.
   - **Applied architectural rules** — `./docs/decisions/0001-adopt-cmake-canonical.md` (accepted 2026-12-31), `./docs/decisions/0002-extent-of-the-api.md` (accepted 2027-01-01), `./docs/design.md`, `./CONVENTION.md`, `./.github/scripts/check-layout.cmake`, all at the analyzed commit. External: cmake-canonical at `476f844` (pinned by decision 0001). Instructions of this review: `architecture-review-c23.md`, SHA-256 `678d3454686a42b54377bda73d794973c3a3e607ac497a068345bb7784fe52e8`.
2. Scope of the Analysis
   - **Included** — `./libunwindtrail/` (library, CMake package, both backends), `./.github/workflows/` and `./.github/scripts/` as far as they enforce or test the architecture, and the documents that describe behavior
   - **Excluded** — `./libunwindtrail/tests/stacktrail/upstream/` (third party), the unwinders themselves, the documentation site, scripts taken unchanged from the template. Generated headers (`export.h`, `version.h`, `private/itanium_features.h`) were considered through their templates.
   - **Test code** — Not an analysis subject, as decided by the user. Testability and the shape of the suite were assessed as signals.
3. Analysis Environment & Tools
   - **Target environment** — Hosted x86_64-linux-gnu, System V ABI, GCC 13.3.0, `-std=gnu2x` in the plain CMake build used here (a draft mode of C23 in this version), glibc 2.39, GNU ld 2.42, Release, static and shared. Cross builds: GCC 14.2 for aarch64, riscv64 and ppc64le, run in QEMU 10.0.13.
   - **Supported toolchain matrix** — The table in `./README.md`: GCC 13 and Clang 18 or newer, AppleClang, NDK r27 or newer, icx, MSVC 19.44 or newer, clang-cl, MinGW-w64. Public headers: C99 and C++98 (`./docs/decisions/0001-adopt-cmake-canonical.md`, CMK-6 and CODE-1).
   - **Distribution and compatibility** — Static or shared library with a CMake package, or a source submodule. No release yet. Decision 0002 promises no compatibility between builds of 0.4.0. Soname `0.4`, `SameMinorVersion`.
   - **Build system** — CMake 4.5.1, Ninja 1.11.1. The library has no dependencies; the presets need vcpkg.
   - **Execution** — Go-ahead given for work in a copy outside the workdir, containers without network access.
   - **Analysis tools used** — The compilers above, `size`, `nm`, `ninja -t deps`, Git history queries, GitHub CLI (read only)
4. Placement & Output
   - **Working directory (workdir)** — `/home/dirk/IdeaProjects/unwindtrail`
   - **Report output path** — `./docs/assessment/ARCHITECTURE_REVIEW-2027-01-02T11-19-30.md` (Europe/Berlin, UTC+01:00)
   - **Scope root** — `./`
   - **Path convention for findings** — `./libunwindtrail/libunwindtrail/walk.c:57`
   - **Evidence archive (outside the workdir)** — `ARCHITECTURE_REVIEW-2027-01-02T11-19-30.evidence.tar.gz`, SHA-256 `f479c10d5d9a432ecd2510728fa364978b0e90a68b2838f2df604198e0ec65ba`. Names such as `logs/deep.txt` refer to it.

## 1. Executive Summary

The architecture fits its problem. No Critical, High or Medium mismatch was found, and four Low ones were confirmed.

**Where the structure costs more than it serves, or lacks something:** a property of the unwinder is determined when the library is configured, although it can be determined when the program runs (finding 1). Cross builds without an emulator therefore lose the function lookup and part of the region data. The other three findings are around the code: the merge gate leaves out four Linux targets for a reason that does not apply to them (2), the attempts of the package installation do not fit into the time limit of the jobs (3), and four places in the documentation have fallen behind the code (4).

**What must be protected:** the shared walk core with its two ways in, the probing of the unwinder, the platform header and the adapter for `<unwind.h>` look heavy for a small library, but each carries a requirement (register in section 2). Five commits that added platforms confirm it: three of them changed one source file of the library.

**What to decide first:** the fixed limit of 4096 frames (question 5). It is the only point that affects the known user today. Neither the value nor the lack of a setting has a recorded reason.

**Targets of this review:** there is no finding of Medium or above, so the targets for those hold trivially. All units scored 4 or 5 are closed or listed as an open question. Two limits apply. The reviewer already knew the earlier reports and wrote the analyzed commit; two independent readers were used to offset that. And the unwinder of LLVM was only simulated.

**Test verdict**

- **Testability:** good. The rules of the walk, including those that only Windows uses, can be tested with made-up frames on every system. The unwinders themselves can only be tested on a real stack.
- **Use and shape:** in a static build on Linux with GCC, 24 tests run in 0.11 s: 13 on the core, the backend and the configuration, 11 on the public API with a real stack. The seams that exist for testing are used.
- **Gaps:** armhf, i386, riscv64 and ppc64le do not block a merge (finding 2). The result of a cross build without an emulator is not tested (finding 1).

## 2. Problem baseline & methodology

### Baseline

| Statement | Source |
| --- | --- |
| Backtraces of the current thread, reading only, with the unwinder the platform has | `./README.md` |
| Programs for `<unwind.h>` that only read the stack compile unchanged | `./README.md`, decision 0002 |
| MSVC and clang-cl have no `<unwind.h>`, so a second backend is needed | `./docs/design.md` |
| One known consumer, stacktrail. It calls `_Unwind_Backtrace`, `_Unwind_GetIP` and `_Unwind_GetIPInfo` | `./docs/stacktrail.md`, confirmed by a search in its sources |
| On Unix, the library itself allocates nothing and takes no lock | `./libunwindtrail/libunwindtrail/libunwindtrail.h`, test `libunwindtrail.calls` |
| One maintainer, no release | Git history, `./SECURITY.md` |
| No requirement for speed or size | Assumption: none is documented |

**Scale, measured** (`logs/build.txt`, 24 processors): configuring the workspace takes 1.2 s, a complete build 0.4 s, a build after a change of the main header 0.3 s. The static library has 2.7 kB of code, 1.6 kB of it in the core. Of 64 compiled files, 34 depend on the public header, 25 on `platform_config.h` and 9 on `private/walk.h`. With these numbers, no finding about build time or size is justified.

**Graphs.** The library links only the unwinder. `unwindtrail::itanium` depends on the library and never the other way round. No cycle was found between the headers of the library.

**Package check.** Two external programs in strict C99 (`-std=c99 -pedantic-errors`), one for each target, were built against the installed static package and ran correctly (`logs/consumer.txt`). CMake did not raise the standard.

### Flows

- **Normal:** the public function calls the unwinder (Unix) or steps itself (Windows). The core hides the entry frame, checks the address, calls the callback and decides the result. All state lives on the stack of the call.
- **Failure:** the unwinder reports an error, or the walk reaches the limit. `unwindtrail_push_finish()` alone decides the result. No handoff without an owner was found.

### Replayed changes

Selection: all five commits that added platforms, the one that removed a function, and the four that fixed the findings of the defect analyses and of the second architecture review (2027-01-01 and 2027-01-02, 10 commits, `backtest.txt`).

- **New platform:** `06092e8`, `f06ff2b` and `f0eda1f` changed one source file, `platform_config.h`. `b615f67` (32-bit ARM) changed three, because its unwinder differs. None of these four touched the Windows backend. Only `ea74372`, which introduced most platforms at once, changed both backends. The boundary works.
- **Removed function:** 18 files. That is the price of one public function, and it supports the restraint of decision 0002.
- **Fixes:** the detection of the unwinder changed in three of the four, `itanium/backtrace.c` also in three.

### Register of load-bearing complexity

| Structure | Requirement it carries |
| --- | --- |
| Core with two ways in, `unwindtrail_push_frame()` and `unwindtrail_walk()` | `<unwind.h>` calls back, Windows has to be stepped. Both need the same rules for addresses, results and the limit. |
| `unwindtrail_walk()` and the range checks in the core, unused on Unix outside tests | The rules of the Windows backend can be tested and fuzzed on Linux. |
| Windows backend with the older `RtlVirtualUnwind` | Support for MSVC and clang-cl, and for Windows without `RtlVirtualUnwind2`. The older way costs about four lines and has a test. |
| Probing and linking the optional functions, with a cache key | Unwinders differ by system and by link options. Three fixed defects show it. |
| Three zero words at the start of the walk state on ppc64le | GCC's unwinder there interprets the state; without them a crash is possible. |
| `itanium.h`, with functions behind macros, and the target `unwindtrail::itanium` | stacktrail uses it with unchanged sources. Programs may take the address of these functions. |
| `platform_config.h` in the public part, with its list of targets | stacktrail asks it before adding the library. |
| Functions that stacktrail does not use, and the capability bits | Decision 0002 |
| Private C23, public C99 | Decision 0001, CMK-6; confirmed by the package check |

### Method and limits

- **Reading:** see the ranking table. The refuting reader found one error in the probe for finding 1, which is included there.
- **Independence:** the reviewer had read the earlier reports in the same session, so their findings could not be hidden from the reviewer. The blind reader did not open them, but saw the titles of some commits.
- **Not run:** Windows, macOS, the BSDs and Android. LLVM's unwinder was not available without network access; a stand-in that looks up exact addresses replaced it.
- **Missing material:** no reports from users, no crash statistics. They would help with question 5.
- **Conformance checks:** the layout check, clang-tidy and the matrix of targets passed in CI at `cd77b30`. For the analyzed commit the runs were still waiting for a runner, so their result is unknown.
- **Scales:** severity as in the instructions. Low means a small, identifiable cost in few places. Confidence is high if execution or complete data shows the claim, medium if an external fact remains.

### Struck candidates

| Candidate | Reason |
| --- | --- |
| `LIBUNWINDTRAIL_PLATFORM` offers no real choice, and its CI job repeats the preset `ci` | Rule PLAT-2 of the template demands the switch, and decision 0001 records the restriction. The cost is one job of 16 to 22 s that runs in parallel. Only the comment in `./.github/scripts/check-platforms.sh` that Linux is the only supported platform is wrong here. |
| The presets need vcpkg, although there are no dependencies | Follows from the template (decision 0001). `./CMakePresets.policy.json` is identical to the template's, and the README shows the way without vcpkg. |
| Four variants of the contract test with stacktrail, of which stacktrail needs one | Recorded in decision 0001 (TEST-1). The cost is a fraction of a second. |

## 3. Statistics

| Severity | Over-engineering | Under-engineering | Drift | Total |
| --- | ---: | ---: | ---: | ---: |
| Critical | 0 | 0 | 0 | 0 |
| High | 0 | 0 | 0 | 0 |
| Medium | 0 | 0 | 0 | 0 |
| Low | 1 | 2 | 1 | 4 |

- **Evidence status:** E1: 1 (finding 1), E2: 3 (findings 2 to 4), E3: 0
- **Open questions:** 2
- **Struck candidates:** 3
- **Systemic patterns:** 0
- **Blind second assessment:** 10 units sampled, 10 equal verdicts (6 load-bearing, 4 mismatches or partial mismatches). One severity needed settling: the reader rated finding 2 Medium. It is Low here, because the jobs also run after every merge and weekly. The platform switch, a mismatch for both, was struck after the refutation. Question 5 and three of the four places in finding 4 came from the blind reader.

## 4. Ranking table

| Unit | Score | Rationale | Review depth |
| --- | ---: | --- | --- |
| `./libunwindtrail/libunwindtrail/libunwindtrail.h` | 5 | Public contract, 34 of 64 files depend on it | full |
| `./libunwindtrail/libunwindtrail/walk.c`, `private/walk.h` | 5 | Rules for both backends, 10 and 9 changes | full |
| `./libunwindtrail/libunwindtrail/itanium/backtrace.c` | 5 | Backend for all systems but one, 9 changes | full |
| `./libunwindtrail/cmake/libunwindtrail-itanium-unwinder.cmake` | 5 | Decides which queries exist, 7 changes | full |
| `./libunwindtrail/libunwindtrail/windows/backtrace.c`, `private/windows_x64.h` | 4 | Own unwinding loop | full |
| `./libunwindtrail/libunwindtrail/itanium.h`, `compat/unwind.h` | 4 | The way the consumer uses the library | full |
| `./libunwindtrail/libunwindtrail/details/platform_config.h`, `./libunwindtrail/cmake/libunwindtrail-check-targets.cmake` | 4 | Changed with every platform | full (the list of targets by the blind reader) |
| `./libunwindtrail/CMakeLists.txt` | 4 | Targets, options, package | full |
| CI gate: `./.github/workflows/build.yml`, `targets.yml`, `bsd.yml` | 4 | Enforcement for all platforms | targeted: jobs, triggers, installation, limits |
| Documents on behavior | 3 | The same facts for several readers | targeted: `design.md`, `differences.md`, `abi-audit.md`, `README.md` read; the others searched |
| `./.github/scripts/check-platforms.sh`, `test-platform.sh`, `test-cross.sh`, `apt-install.sh` | 3 | Test infrastructure | full |
| `./libunwindtrail/tests/` | 3 | Signal only | targeted: registration, contract test, step test |
| Release workflow, documentation scripts, template checks | 2 | From the template, hardly changed | not reviewed |

## 5. Findings as a checklist

Status of 2027-01-02, added after the review: findings 1 to 4 are done, questions 5 and 6 are open. Only the check marks and the lines "Status" were added for this.

### 🔴 Critical

None.

### 🟠 High

None.

### 🟡 Medium

None.

### 🟢 Low

- [x] **1.** [Function lookup — `./libunwindtrail/cmake/libunwindtrail-itanium-unwinder.cmake:100`, `./libunwindtrail/libunwindtrail/itanium/backtrace.c:81`] {Low} {high} {Over-engineering} {Preprocessor & Configuration}
  - **Short description** — Whether the unwinder looks up an address or the address minus 1 is found out by running a program while CMake configures the library. A cross build without an emulator cannot do that and switches the lookup off.
  - **Justification checked** — Decision 0002 covers the function, not this way of calibrating it. `./docs/abi-audit.md` and the README document the choice to report nothing instead of guessing, and `LIBUNWINDTRAIL_FIND_PC_MODE` is a workaround of one option. The cache key and the rule to use only one unwinder are needed anyway and are not part of the cost.
  - **Cost** — About 45 of 160 lines, a public option with four values, and one extra build in each run of `test-platform.sh`. In the cross builds for aarch64, riscv64 and ppc64le, `unwindtrail_find_enclosing_function()` always gave null, and `unwindtrail_get_region_start()` gave 0 for 5 of 6 examined frames in a recursion. The header names only frames without unwind data as a reason for 0. Builds for Android are normally cross builds as well. The known consumer uses neither function.
  - **Evidence** — E1. `logs/rt_x_src_*.txt` against `logs/rt_x_rt_*.txt`: a probe that looks up its own address at run time gave all answers in the three cross builds and passed all 24 tests on x86-64. A lookup took 61 instead of 18 ns there.
  - **Alternative** — Determine it at run time by comparing the answers for a function of the library at its first and its second byte; or, more cheaply, set the mode for Android. The function has to be an internal one: with a shared library and a program that is not position-independent, the address of the public function can lie in the program, and the probe then failed. macOS, where regions can cover several functions, needs a test of its own.
  - **Reversibility** — Easy before 1.0. Removing the option later would break builds that set it.
  - **Status** — Done: the library finds it out at run time, with an internal function of its own. `LIBUNWINDTRAIL_FIND_PC_MODE` is removed. 32-bit ARM keeps the path without a lookup, because GCC has none there.

- [x] **2.** [Merge gate — `./.github/workflows/targets.yml:5`] {Low} {high} {Under-engineering} {Physical Design & Build Topology}
  - **Short description** — The jobs for armhf, i386, riscv64 and ppc64le are not required for a merge. Auto-merge is allowed, so a change that breaks one of these targets can reach `main` unnoticed at first.
  - **Justification checked** — The workflow says that other servers must not block a pull request. That holds for Android and icx, and for the BSDs in their own workflow. The QEMU jobs install only from the archive of Ubuntu, like required jobs in `build.yml`. They also run after each merge and weekly, which limits the damage to a late discovery.
  - **Cost** — Four supported Linux targets, with code of their own for two of them, have no check before a merge. Each job takes 18 to 38 s.
  - **Evidence** — E2. Pull request 16 contained a fix for ppc64le and was merged while its last job for ppc64le was cancelled (run 53230314497). The risk was small: the job had passed on the commit before, and the last commit changed only one line of a script that this job does not run.
  - **Alternative** — Move these jobs into `build.yml`, after the job "Changes". Making them required where they are would block pull requests that change only documentation, because the workflow does not start for those. Resolve finding 3 first.
  - **Status** — Done: the QEMU jobs are part of `build.yml` and of the required check.

- [x] **3.** [Installation of packages — `./.github/scripts/apt-install.sh`] {Low} {high} {Under-engineering} {Physical Design & Build Topology}
  - **Short description** — The script promises that a stalled server fails one attempt and not the job. Each of three attempts may take 300 s for the update and 900 s for the installation, together 20 minutes, which is the limit of most jobs that use it. So a second attempt has hardly any time, and a third none. For "Format, spelling and submodules" the limit is 10 minutes.
  - **Justification checked** — The comment in the script states the purpose, which these numbers defeat. The script comes from the template with no relevant change.
  - **Cost** — A very slow server costs 20 minutes and a manual restart. In `build.yml`, the jobs for Linux, Linux arm64, the presets and the reproducible build are affected as well, and there it blocks the merge.
  - **Evidence** — E2, seen once: in run 53230314497, "Install the tools" ran from 01:35:35 to 01:55:45 UTC. According to the log, the first attempt ended at 01:53:46 after a slow download. The second continued it and had all packages at 01:55:43, two seconds before the job was cancelled. In run 53282442777, 77 MB took 10 minutes.
  - **Alternative** — Choose the limits so that all three attempts fit into the job. Shorter attempts alone do not help against a slow server. This belongs in the template.
  - **Status** — Done here: an attempt takes at most 12 minutes, only the download has a time limit, and the jobs that use the script have a limit of 45 minutes. The template is unchanged.

- [x] **4.** [Documents — `./docs/design.md:51`, `./docs/index.md:12`, `./docs/abi-audit.md:119`, `./libunwindtrail/libunwindtrail/libunwindtrail.h:293`] {Low} {high} {Drift} {Consistency}
  - **Short description** — Four statements are out of date. `design.md` says that the walk on Windows records the base address of the module. `index.md` announces a patch for stacktrail. `abi-audit.md` refers to an integration audit that is now a page about use. The header names only macOS for regions of several functions, although 32-bit ARM has them as well, as it says itself a few lines above.
  - **Justification checked** — The documents have different readers and mostly link to each other instead of repeating. That is why the structure itself is not the finding.
  - **Cost** — A reader is misled in four places. A change of behavior touched up to five of these documents (`doc-cochange.txt`), and no check notices one that is left out.
  - **Evidence** — E2. `cac8b69` removed the base address from the code and not from `design.md`; later changes to that page did not notice it.
  - **Alternative** — Correct the four places. Merging documents is not justified by this.
  - **Status** — Done: the four places are corrected.

### ❔ Open questions

- [ ] **5.** [Limit of a walk — `./libunwindtrail/libunwindtrail/private/walk.h:12`] {Open question} {potentially Medium}
  - **Affected unit/scope** — Every walk, and stacktrail on all its platforms where it uses this library
  - **Unresolved premise** — Whether 4096 frames are enough, and whether the limit is needed on Unix. The code gives damaged data as the reason. On Windows, the stack pointer has to rise with each frame, which already bounds the walk. On Unix, the limit is the only bound in this library. No decision explains the value or why it cannot be set. The behavior itself is documented, and stacktrail has accepted it in its decision 0005.
  - **What is known** — At a recursion depth of 5000, the library stopped after 4096 frames with an error. The unwinder of GCC delivered 5006, and at a depth of 50,000 all 50,006 (`logs/deep.txt`). stacktrail has a note in its API, an entry in its help and a test because of the limit. An endless recursion is a common crash, and there the outermost frames, which show where it began, are missing.
  - **Needed evidence** — Whether a supported unwinder can run endlessly on a damaged stack, and whether users of stacktrail need deeper traces. Then a decision on the value, or on letting the program choose it: its callback can already stop a walk at any time.
  - **Potential impact** — If no unwinder can loop, the limit costs complete traces without a benefit. If one can, a bound is right, and only its value is open.
  - **Status** — Partly answered: the limit is needed. On a stack whose frame links to itself, the unwinder of GCC (x86-64) called back 5 million times, until the test stopped it. `design.md` gives this reason now. The value of 4096 stays open.

- [ ] **6.** [GCC mode — `./libunwindtrail/libunwindtrail/itanium.h:75`, `unwindtrail_backtrace_gcc()`] {Open question} {potentially Low}
  - **Affected unit/scope** — A second public walk in both backends, the policy in the core, and `_Unwind_GetDataRelBase`, which always gives 0 and exists only with MSVC and clang-cl
  - **Unresolved premise** — Whether any program depends on the result that GCC gives after a callback stops the walk. No such program was found. stacktrail does not set `LIBUNWINDTRAIL_ITANIUM_GCC`, although decision 0002 counts both walks among the functions it needs "at most". The same decision removed `_Unwind_GetTextRelBase` and does not mention its counterpart.
  - **Needed evidence** — A program that needs the mode, or a sentence in decision 0002 that it stays without one
  - **Potential impact** — Without a need, one public function, six test programs and a parameter of the core serve no one. Removing them is free only before the first release.
  - **Status** — Open. The page of the LSB on `_Unwind_Backtrace` could not be read, because the site refuses automated requests.

## 6. Systemic patterns

None confirmed. Findings 2 and 3 concern the same jobs, but have different causes: a reason that is applied too widely, and limits that do not fit together. They should be resolved together, 3 before 2.
