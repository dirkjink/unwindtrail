# Code & Defect Analysis — unwindtrail / libunwindtrail 0.4.0

1. Identification of the codebase
   - **Repository** `https://github.com/dirkjink/unwindtrail.git`
   - **Commit (full object ID, SHA-1)** `a4f88eebc0b5ca3dc81ec0532e8e1b025bd513d7`
   - **Reference** `refs/heads/fix/defect-findings`, no tag at HEAD
   - **Working tree** Clean before the report was created. No staged, unstaged, deleted, renamed or untracked files, no gitlinks. Ignored local build evidence is listed separately and cannot be reproduced from HEAD.
2. Scope of the analysis
   - **Scope root and targets** `./`, `unwindtrail::unwindtrail` static and shared, `unwindtrail::itanium`, C test and fuzz targets
   - **Included** `./libunwindtrail/` with both backends, public and private headers, CMake, C fixtures and the example, relevant build settings of the workspace
   - **Excluded** C++ implementation, third-party code under `./libunwindtrail/tests/stacktrail/upstream/`, external unwinders, SDKs and generated output except for the evidence named. Statements end at their interfaces.
   - **Test-scope variant** (a) Tests included. In the absence of a restriction, I also examine the project's own C tests for what they actually prove.
3. Analysis environment & tools
   - **Target environment** Reference x86_64-linux-gnu, System V LP64, hosted, GCC 13.3.0 in C2x mode, Ubuntu Linux 7.0.0-56-generic, glibc 2.39 locally. Other platforms statically, exact foreign build environments [MISSING - please supply] through the corresponding toolchain logs.
   - **Build system** CMake 4.5.1, Ninja (1.11.1 locally), GNU ld 2.42, no package dependency in the vcpkg manifest
   - **Analyzed build** Reference Release static, `-std=c2x -O3 -DNDEBUG -fvisibility=hidden -fasynchronous-unwind-tables`, signed char, no explicit special options for LTO, fast math, sanitizers, packing, wrapping or aliasing
   - **Configuration evidence** `./build/ci/compile_commands.json`, `./build/ci/CMakeCache.txt`, `./build/ci/build.ninja` and the settings in the sources. No assured association of the build products with HEAD.
   - **Analysis tools used** Manual static review, Git, text search and existing build evidence. No new compilation or test run.
4. Placement & output
   - **Working directory (workdir)** `/home/dirk/IdeaProjects/unwindtrail`
   - **Report output path** `./docs/assessment/DEFECT_ANALYSIS-2027-01-02T00-11-06.md` (Europe/Berlin, CET, UTC+01:00)
   - **Scope root relative to the workdir** `./`
   - **Finding locations** Relative to the workdir with a line number, such as `./libunwindtrail/libunwindtrail/walk.c:1`

## 1. Executive summary

The most important finding is a wrong region address with GCC on Unix when the caller has no unwind table and the separate function lookup is switched off (no. 1). The correction from `./CHANGELOG.md:5` works with a calibrated lookup, but leaves this supported combination open. In diagnostics, the defect can yield the start of an unrelated function, while the returned instruction address stays correct. For the state examined, I found no proven critical or high defect. All statements about HEAD rest on static review; the local build products and the documented CI runs are older.

**Verdict on the tests (a)** — The deterministic core tests would detect many changes to address bounds, stop rules and return codes, also with `NDEBUG`. Integration and system tests complement them with real stacks, module changes and exceptions, but the test without tables skips the decisive comparison precisely for no. 1 (no. 2). On Windows, the comparisons let a wrong outer stack and an exception filter that is too wide pass (no. 3–4), and the fuzzing checks one range bound incompletely (no. 5). The thread tests do not prove any enforced overlap (no. 6), and no success rate for this commit can be derived from the historical runs.

## 2. Scope & methodology

### Delimitation and procedure

Audit instructions `defect-analysis-c23.md`, SHA-256 `0ec51e8d090c7f159170fb11a0c198b2cac4b1f422ef68279c38ec4fed006cdc`. Variant (a) covers the project's own test drivers, C headers, fixtures, the executable example and both fuzz modes. First, the Git state, file list, build targets and risk levels were recorded. Then the highest levels were traced from the public call to the observable result, including macro selection and counter-cases. The test review compares each claimed safeguard with a concrete deviation. Counterexamples that were only thought through are not executed mutations.

**76 files** in the ranking, of these 57 in full, 9 targeted and 10 skimmed. All 25 files of levels 4 and 5 were read in full. The count covers the relevant C and build files, test data and the selected configuration sources. Contract texts, historical artifacts and external references are evidence outside the ranking. No earlier assessments from `./docs/assessment/` were adopted.

Excluded are `./libunwindtrail/tests/languages/driver.cpp`, the implementation of the third-party code identified in `./docs/stacktrail.md:35` (state `3b4e65cc00253bae4d3927e6de538894c2b27e64`), general CI infrastructure, release and website generation, `./site/` and `./.cache/`. Under `./build/`, only existing evidence of configuration, headers and results counts. No audit of third-party libraries, of their internal synchronization or of security. For the reachability of no. 1, only the relevant GCC behavior was looked up separately and compared statically with the runtime object present. The stacktrail checks say nothing about complete symbol resolution or a complete third-party build.

### Architecture and lifetime

- `./CMakeLists.txt:17` and `./libunwindtrail/CMakeLists.txt:147` create the library, in the workspace and standalone respectively, as an archive or shared library with version line 0.4. `./libunwindtrail/CMakeLists.txt:198` provides the adapter as an INTERFACE target. No executable production application, no plugin, no thread of its own and no process or shutdown hook. The executable programs are test programs.
- `./libunwindtrail/libunwindtrail/libunwindtrail.h:60` limits validity to the synchronous callback. Context, cursor and state belong to the respective walk. No global mutable production instance, no dynamic allocation of its own, no lock of its own, no persistence and no file or network I/O of its own. The caller keeps user data and registered modules valid. The native runtime and the callback contribute to whether use in a signal handler is justifiable (`./docs/design.md:15`, `./docs/design.md:124`).
- Itanium receives native frames, hides its own entry and queries the LSDA only in the callback (`./libunwindtrail/libunwindtrail/itanium/backtrace.c:122`, `./libunwindtrail/libunwindtrail/itanium/backtrace.c:153`). ARM32 uses register 13 as the stack address, MinGW the Windows region, both suppress the LSDA. `./libunwindtrail/libunwindtrail/itanium/backtrace.c:105` distinguishes the ARM end status from the other target paths. The explicit stop result takes precedence in `./libunwindtrail/libunwindtrail/walk.c:65`. POWER can report an error at the end of the tables (`./docs/design.md:110`).
- Windows x64 captures the context itself in each entry (`./libunwindtrail/libunwindtrail/windows/backtrace.c:285`, uses `./libunwindtrail/libunwindtrail/windows/backtrace.c:299` and `./libunwindtrail/libunwindtrail/windows/backtrace.c:304`). The step reads a checked leaf slot or works on a copy. The cursor is taken over only after progress and the address check. The treatment of the exclusive end of the range is intended (`./docs/design.md:33`). For the dynamic signature `./libunwindtrail/libunwindtrail/private/windows_x64.h:13` and the call `./libunwindtrail/libunwindtrail/windows/backtrace.c:131`, [Microsoft, RtlVirtualUnwind2, Syntax and Parameters, online version at the time of the review](https://learn.microsoft.com/en-us/windows/win32/devnotes/rtlvirtualunwind2) was consulted.
- In the core, 17 registers and 4096 frames bound the indices (`./libunwindtrail/libunwindtrail/private/walk.h:11`). `./libunwindtrail/libunwindtrail/walk.c:162` checks before the bit shift. `./libunwindtrail/libunwindtrail/walk.c:86` bounds the larger RVA before both additions. `./libunwindtrail/libunwindtrail/walk.c:106` checks the address before the subtraction. In the real code, this last safeguard is effective. No. 5 concerns only the test. User stops take precedence at the limit, earlier frames stay valid after errors. A normal Unix end status does not prove a complete trace (`./libunwindtrail/libunwindtrail/libunwindtrail.h:142`).
- Test programs have their own `main` functions. CTest starts them separately. On failure, the local `CHECK` ends the process, also from a worker (`./libunwindtrail/tests/support/check.h:11`, for example `./libunwindtrail/tests/itanium/driver.c:208`). No separately versioned unit framework. Signals and a jump environment exist in the Itanium test, SEH also in the Windows test. Fuzz replay is the main file path, with `scandir`, `fopen`, buffer growth, copy and release (`./libunwindtrail/fuzz/regression_main.c:24`, `./libunwindtrail/fuzz/regression_main.c:86`). The eight seeds have 18 to 340 bytes. For the inputs examined, no reachable overflow follows from the doubling alone.

### Dialects and build evidence

| Target | Settings and evidence |
|---|---|
| Linux x86-64, reference | `./build/ci/CMakeFiles/4.5.1/CMakeCCompiler.cmake:4`, `./build/ci/CMakeFiles/4.5.1/CMakeCCompiler.cmake:37`, `./build/ci/CMakeFiles/4.5.1/CMakeCCompiler.cmake:57–60` and `./build/ci/CMakeFiles/4.5.1/CMakeCCompiler.cmake:84`, `./build/ci/compile_commands.json:4` and `./build/ci/compile_commands.json:10`. GCC 13.3.0, GNU ld 2.42, implicitly gcc, gcc_s and libc. Local Ubuntu 24.04.5 LTS, libgcc-s1 14.2.0-4ubuntu2~24.04.2, libc6 2.39-0ubuntu8.14. vcpkg manifest x64-linux, local checkout and registry baseline `0e54c56a29db185d784a3afeb864b8ca822c1866`, no additional ports requested. |
| C core and native tests | CMake privately requires C23 (`./libunwindtrail/CMakeLists.txt:56`). Reference commands show `-std=c2x`, no GNU dialect option, GCC attributes remain in the source. `-Wall -Wextra -Wpedantic -Wconversion -Wdate-time -Wvla -Werror`, path mapping, Release as above. No explicit `-pthread` in the reference command, threads detected through libc, functional test with DSO and dl (`./build/ci/build.ninja:1286`). No forced includes, no explicit `-fcommon`, `-fshort-enums`, `-ffreestanding`, `-fwrapv`, `-fno-strict-aliasing` or Fortify in the Linux core. Normal optimized aliasing and overflow assumptions, no relevant floating-point arithmetic. |
| Include and feature selection | Production searches `./libunwindtrail/` before `./build/ci/libunwindtrail/` and sees the native `<unwind.h>`. Only consumers of the adapter get `./libunwindtrail/libunwindtrail/compat/` before the system headers (`./libunwindtrail/CMakeLists.txt:207`, `./build/ci/compile_commands.json:166`). `./build/ci/libunwindtrail/libunwindtrail/export.h:5` makes the static export empty, `./build/ci/libunwindtrail/libunwindtrail/version.h:14` states 0.4.0. `./build/ci/libunwindtrail/libunwindtrail/private/itanium_features.h:7` shows all five optional functions and bias 1. The probes link with the driver, the calibration shows exit 1 for bias 0 and exit 0 for bias 1 (`./build/ci/CMakeCache.txt:706`, `./build/ci/CMakeCache.txt:712`, `./build/ci/CMakeCache.txt:718–728`). No. 1 deliberately varies the lookup mode. |
| C test variants at HEAD | `./libunwindtrail/tests/CMakeLists.txt:26` sets unwind tables for the normal functional tests, and before all includes `_GNU_SOURCE` on Linux/Android and the respective visibility macros on Darwin, OpenBSD and NetBSD. Special source `./libunwindtrail/tests/CMakeLists.txt:90` with both negative table options. `./libunwindtrail/CMakeLists.txt:314` sets `_POSIX_C_SOURCE=200809L` and `_FILE_OFFSET_BITS=64` for the POSIX replay. No `_TIME_BITS` of its own. C99 consumer with and without GCC mode, without extensions and with `-pedantic-errors` except with an MSVC frontend (`./libunwindtrail/tests/CMakeLists.txt:111`). Direct syntax probes with `-std=c2x`. The old database still contains `LIBUNWINDTRAIL_ITANIUM_GCC_SEH` (`./build/ci/compile_commands.json:172`), and neither the new C99 test nor the special case for tables. For these, the setting in the sources applies. |
| Android x86-64 API 24 | Historical cross build with NDK r28c, Clang and LLD 19.0.1, x86_64-linux-android, LP64, Bionic. `./build/cross/android-Release/build.ninja:224` and `./build/cross/android-Release/build.ninja:236` show `-std=gnu23 -fPIC`, O3, NDEBUG, stack protection, Fortify 2 and unwind tables. Host Ninja and target programs are separate. QEMU and the Android bridge, respectively, are provided for in `./.github/scripts/test-cross.sh:22`. |
| Windows | `./libunwindtrail/CMakeLists.txt:74`, `./libunwindtrail/CMakeLists.txt:97–105` and `./libunwindtrail/CMakeLists.txt:184–187` select MSVC from 19.44 with `/std:clatest` or clang-cl with `/clang:-std=c2x`, x64 LLP64, SEH, kernel32, `WIN32_LEAN_AND_MEAN`, `NOMINMAX` and `_WIN32_WINNT=0x0602`. The cursor contains the 16-byte aligned CONTEXT. MinGW x64 and arm64 use the Itanium backend. Windows step checks are not carried over to MinGW. |
| Other target branches | Matrix according to `./README.md:25` and `./docs/validation.md:8`. Linux arm64, riscv64 and ppc64le, macOS and 64-bit BSDs as well as Android arm64 with LP64, Linux armhf and x86 as well as selected BSD x86 with ILP32. GCC, Clang, AppleClang or icx as stated there. Platform branches reviewed, no execution of these targets. Outside the presets, `c_std_23` permits the extension setting of the toolchain. |

**ABI and limits of the evidence** — In the Linux reference model little endian, CHAR_BIT 8, signed plain char, short 16, int and the usual enums used here 32, long, long long, data pointers, `uintptr_t`, `size_t`, `ptrdiff_t` and `time_t` 64 bits. Natural alignment of the 64-bit words 8, regular System V call, no packing directive of its own. These are ABI assumptions, not new measurements. `-std=c2x` with GCC 13 is a draft mode, no guarantee of `__STDC_VERSION__ == 202311L`. C17 corresponds to 201710L, C99 to 199901L. `__STDC_HOSTED__` is assumed to be 1 according to the target. [MISSING - please supply] Preprocessor output per target for exact draft values and `__STDC_NO_*`, complete commands and link logs for HEAD including SDK, CRT, ABI and library versions as well as compiler defaults of the other targets. The implementation decides on its provider functions through link probes. No finding presupposes an unknown C23 library function.

### Execution and limits of proof

Targeted reading with Git, text search, JSON evaluation, SHA-256 and GNU objdump 2.42. No local verification by rebuild, test, fuzzer, sanitizer, compiler probe or reproduction. The instructions require separate approval for that. No new snapshot and no new working directories for the review.

- **Configured** — `./CMakePresets.policy.json:20`, `./CMakePresets.policy.json:74`, `./CMakePresets.policy.json:112`, `./CMakePresets.policy.json:126`, `./CMakePresets.policy.json:156–160` and `./.github/workflows/build.yml:327` provide for Debug/Release, shared, multi-config, clang-tidy, ASan/UBSan, coverage and Clang libFuzzer, among others. CodeQL configures without tests (`./.github/workflows/codeql.yml:89`). No current list of diagnostics or current execution of these jobs is documented.
- **Executed historically** — `./docs/validation.md:35` assigns the CI results there to commit `331f9beb829ae5df75fef7e7b1244746f08a051c`. `./docs/validation.md:54` names ASan/UBSan and about 9.6 million fuzz inputs in 30 seconds without a finding. The older local ASan file contains 19 successful cases. The old gcovr report shows 165/170 lines and 133/142 branches, still with the predecessor file for Unix. `./build/ci/Testing/Temporary/LastTest.log` contains only the start and the end. [MISSING - please supply] test, fuzz and coverage logs for HEAD that are tied to the revision. None of these numbers is counted as a current test result.

<details>
<summary>Local evidence and SHA-256 at the time of the review</summary>

| File | SHA-256 |
|---|---|
| `./build/ci/compile_commands.json` | `3bc1ff5d5a2e260cb006ebbddfeb5571c8b4bd382fea10f40634da03fc4bd4f8` |
| `./build/ci/CMakeCache.txt` | `032e59d3931fc1d6b4ef7ecf60e5176bdacec32cc487f413e2fdc50e52046ad0` |
| `./build/ci/CMakeFiles/4.5.1/CMakeCCompiler.cmake` | `23ecc85c96ea177c4aff87e0511507f67f6d3e82074952aba5437517722302a4` |
| `./build/ci/build.ninja` | `f538f279d4c185b41b4fdab2d2938bc5e9a638570a3ed898d2bb5c65baeaac42` |
| `./build/ci/libunwindtrail/libunwindtrail/private/itanium_features.h` | `1356e210b75744217ce8abe876dd34d13808b81cc7370ac74f901939a4714aff` |
| `./build/ci/libunwindtrail/libunwindtrail/version.h` | `f057f51b94feeff73f04fb826648997493eb1edd8612963d4c11a2ccba9cfb80` |
| `./build/ci/libunwindtrail/libunwindtrail/export.h` | `026dd029ebb58411ab78ee8fa9864ddb29ad91df7626e4d10b1e6a7f27d10ae4` |
| `./build/ci/Testing/Temporary/LastTest.log` | `c5ae77fbc8cb9b1806e77d59fd07037332a1f8116e922785231f9526a0bce324` |
| `./build/platforms/LIBUNWINDTRAIL_PLATFORM-itanium/CMakeFiles/CMakeConfigureLog.yaml` | `8aca06dada1e709875d9aca4c4b1a57c1db29fed100426115b2048076c6970dc` |
| `./build/platforms/LIBUNWINDTRAIL_PLATFORM-itanium/CMakeFiles/4.5.1/CMakeCCompiler.cmake` | `23ecc85c96ea177c4aff87e0511507f67f6d3e82074952aba5437517722302a4` |
| `./build/platforms/LIBUNWINDTRAIL_PLATFORM-itanium/compile_commands.json` | `0b077e3dab923c50c511d307ff75e29db62fee107e80ea10eae191e931382d81` |
| `./build/cross/android-Release/CMakeCache.txt` | `4991b295dedf77d4384e2e9fb3ef9e410114a1b0c8d109c4e72acbc34c4e5ce8` |
| `./build/cross/android-Release/build.ninja` | `d6469a009977193aba858fca14ab6666f93e8f93ca1c7323bb4888eb4e284350` |
| `./build/cross/android-Release/CMakeFiles/4.5.1/CMakeCCompiler.cmake` | `3d4a411b1e0d4cf246e24994a12e6feb51c19206e633f8dacd9e9a1309e354a6` |
| `./build/docs/coverage-summary.json` | `7bd1ab00500348bc71674586792df176e7fb1ec942e6429226945c3601f56da0` |
| `./build/asan/Testing/Temporary/LastTest.log` | `28d5c7daefa43e5a621a3acb8462a3b7ba952eb323b5a31b0115a1ba23228334` |
| `./build/asan/compile_commands.json` | `84eeccd11585a85da897dd18603048a76f68f927ee09d81d5e97b52f5122bf47` |

</details>

### Test evidence per risk path

All rows are based on reading. Search space K covers `./libunwindtrail/libunwindtrail/` with the unit and fuzz files as well as `./libunwindtrail/fuzz/`. F covers `./libunwindtrail/tests/` without upstream, B covers `./libunwindtrail/CMakeLists.txt`, `./libunwindtrail/tests/CMakeLists.txt`, platform CMake files, `./libunwindtrail/cmake/` and the CI settings named in the ranking. The last column names search terms and the end point. Registration was checked as well through `./libunwindtrail/CMakeLists.txt:224`, `./libunwindtrail/CMakeLists.txt:261`, `./libunwindtrail/CMakeLists.txt:299`, `./libunwindtrail/CMakeLists.txt:325` and `./libunwindtrail/tests/CMakeLists.txt:47`. Static builds contain the private tests, shared builds primarily the public functional tests.

| Path and condition | Checkpoint | Result actually required | Search up to |
|---|---|---|---|
| `./libunwindtrail/libunwindtrail/walk.c:25`, skip, invalid IP, stop | `./libunwindtrail/libunwindtrail/push.test.c:39`, `./libunwindtrail/libunwindtrail/push.test.c:56`, `./libunwindtrail/libunwindtrail/push.test.c:80` | No callback for skip or end marker, error for 1 as a return address and 0 as an interruption, no second callback | K push_frame, last_before → main line 97 |
| `./libunwindtrail/libunwindtrail/walk.c:50`, limit | `./libunwindtrail/libunwindtrail/push.test.c:70`, `./libunwindtrail/libunwindtrail/walk.test.c:199`, `./libunwindtrail/libunwindtrail/walk.fuzz.c:136` | Error at the small limit, user stop takes precedence, at most 16 when fuzzing. No direct check of the 4096 limit through the public entry found | K/F/B limit, 4096, MAX_FRAMES → both entry macros |
| `./libunwindtrail/libunwindtrail/walk.c:71`, PC, RVA and stack slot | `./libunwindtrail/libunwindtrail/walk.test.c:114`, `./libunwindtrail/libunwindtrail/walk.test.c:217`, `./libunwindtrail/libunwindtrail/walk.fuzz.c:98` | Start inclusive, end exclusive, overflow rejected, last complete slot valid, no. 5 | K lookup_pc, range, valid_stack_read → main line 255 and fuzzer line 119 |
| `./libunwindtrail/libunwindtrail/walk.c:109`, failing step | `./libunwindtrail/libunwindtrail/walk.test.c:171`, `./libunwindtrail/libunwindtrail/walk.test.c:199` | No callback for the faulty frame, the previous one stays counted. Immediate STEP_END internally gives END | K bad_frames, terminal → `./libunwindtrail/libunwindtrail/walk.test.c:271–273` |
| `./libunwindtrail/libunwindtrail/walk.c:140`, registers, null, LSDA | `./libunwindtrail/libunwindtrail/walk.test.c:147`, `./libunwindtrail/libunwindtrail/walk.test.c:231` | Missing data give 0, a known register that is zero yields true, provider queried exactly twice | K try_get_gr, handler_data → `./libunwindtrail/libunwindtrail/walk.test.c:269–274` |
| `./libunwindtrail/libunwindtrail/itanium/backtrace.c:183`, entry and policy | `./libunwindtrail/tests/itanium/driver.c:92`, `./libunwindtrail/tests/itanium/driver.c:150` | First two functions, stop reasons, GCC mapping, null callback and normal end | F capture_outer, reasons → main lines 343–344 |
| `./libunwindtrail/libunwindtrail/itanium/backtrace.c:76`, missing tables | `./libunwindtrail/tests/itanium/driver.c:307`, `./libunwindtrail/tests/itanium/without_tables.c:13` | Empty gives fatal, otherwise end or the POWER exception. Region 0 required only with an active, unsuccessful lookup | F/B without_tables, FIND_PC_MODE → `./libunwindtrail/tests/itanium/driver.c:321–325` and `./.github/scripts/test-platform.sh:42` |
| `./libunwindtrail/libunwindtrail/itanium/backtrace.c:208`, calibration, capabilities | `./libunwindtrail/libunwindtrail/itanium/backtrace.test.c:16`, `./libunwindtrail/libunwindtrail/itanium/backtrace.test.c:38`, `./libunwindtrail/tests/itanium/driver.c:45` | Bits according to the header, first address, null and bias overflow, 0 with features disabled | K/F/B capabilities, BIAS, DISABLE_OPTIONAL → main line 58 and collect line 72 |
| `./libunwindtrail/libunwindtrail/itanium/backtrace.c:134`, signal and recursion | `./libunwindtrail/tests/itanium/driver.c:173`, `./libunwindtrail/tests/itanium/driver.c:238–305` | At least six repetitions, interrupted IP plus caller, marked IP conditionally. Early return possible on macOS/OpenBSD/ARM, no signal test on Windows and certain QEMU targets | F/B TEST_SIGNAL, TEST_WITHOUT_SIGNAL → `./libunwindtrail/tests/CMakeLists.txt:93` |
| `./libunwindtrail/libunwindtrail/itanium/backtrace.c:153`, nesting and DSO | `./libunwindtrail/tests/itanium/driver.c:185`, `./libunwindtrail/tests/itanium/driver.c:220` | Outer IP, CFA and LSDA stable, at least one foreign module. No guaranteed positive native LSDA | F nested, fixture_invoke → `./libunwindtrail/tests/itanium/driver.c:346–348` |
| `./libunwindtrail/libunwindtrail/windows/backtrace.c:208`, leaf and faulty accesses | `./libunwindtrail/libunwindtrail/windows/step.test.c:131` | Step by eight bytes, invalid return address rejected, guard stays set, no readability at the upper end | K test_leaf, guard → main lines 210–214 |
| `./libunwindtrail/libunwindtrail/windows/backtrace.c:108`, rollback and machine frame | `./libunwindtrail/libunwindtrail/windows/step.test.c:22`, `./libunwindtrail/libunwindtrail/windows/step.test.c:92–123` | An error does not change the cursor, a real machine IP stays unreduced, machine IP 0 rejected, no progress at the exclusive end | K mock_unwind2, boundary → `./libunwindtrail/libunwindtrail/windows/step.test.c:206–209` |
| `./libunwindtrail/libunwindtrail/windows/backtrace.c:148`, handler and registers | `./libunwindtrail/libunwindtrail/windows/step.test.c:77`, `./libunwindtrail/tests/windows/driver.c:30` | E/U addresses separate, cursor unchanged, RIP/RSP correct, RAX missing, RBX available | K/F metadata, get_gr → step main and collect |
| `./libunwindtrail/libunwindtrail/windows/backtrace.c:273`, callback and real exception | `./libunwindtrail/tests/windows/driver.c:125`, `./libunwindtrail/tests/windows/driver.c:153`, `./libunwindtrail/tests/windows/driver.c:182` | Outer IP stable, own exception arrives, mark according to the capability. Limitation no. 4 | F raising_callback, interrupted → `./libunwindtrail/tests/windows/driver.c:291–293` |
| `./libunwindtrail/libunwindtrail/windows/backtrace.c:285`, real stacks | `./libunwindtrail/tests/windows/driver.c:78`, `./libunwindtrail/tests/windows/driver.c:110`, `./libunwindtrail/tests/windows/driver.c:211`, `./libunwindtrail/tests/windows/driver.c:249`, `./libunwindtrail/tests/windows/driver.c:257` | First caller, both policies, recursion, fixture DLL and common pair, no. 3 | F capture, compare_reference → `./libunwindtrail/tests/windows/driver.c:287–295` |
| State per walk of both backends | `./libunwindtrail/tests/itanium/driver.c:204`, `./libunwindtrail/tests/windows/driver.c:224` | Four workers with 32 successful calls each and two frames. Overlap open, no. 6 | F thread_entry, barrier → `./libunwindtrail/tests/support/itanium_system.h:91` and `./libunwindtrail/tests/windows/driver.c:246` |
| `./libunwindtrail/libunwindtrail/itanium.h:52`, API and types | `./libunwindtrail/tests/adapter/driver.c:18`, `./libunwindtrail/tests/languages/consumer.h:44` | Type assignments, LSDA value and stop result per mode, three consumer callbacks | F/B adapter-gcc, c99 → `./libunwindtrail/tests/CMakeLists.txt:131` |
| `./libunwindtrail/libunwindtrail/stacktrail_contract.test.c:76`, replaced entries | `./libunwindtrail/libunwindtrail/stacktrail_contract.test.c:125`, `./libunwindtrail/libunwindtrail/stacktrail_contract.test.c:155`, `./libunwindtrail/libunwindtrail/stacktrail_contract.test.c:184`, `./libunwindtrail/tests/stacktrail/driver.c:85` | Skip, exact PCs, partial success and errors, stop value, cross-check with the real entry | K/F/B RESET, TEST_GETIPINFO, stacktrail → both mains and `./libunwindtrail/tests/CMakeLists.txt:147` |
| `./libunwindtrail/libunwindtrail/details/platform_config.h:29`, macro selection | `./libunwindtrail/libunwindtrail/details/platform_config.test.c:14`, `./libunwindtrail/cmake/libunwindtrail-check-targets.cmake:85` | One CPU, expected OS, ABI and compiler, explicit diagnostics in selected negative cases. No. 7 | K/B EXPECTED_OS, unsupported → `./libunwindtrail/CMakeLists.txt:437` |
| `./libunwindtrail/CMakeLists.txt:243`, Unix calls | `./libunwindtrail/cmake/libunwindtrail-check-calls.cmake:25` | Requires the native backtrace symbol, rejects foreign names outside the filters. No proof of the signal safety of the provider | B calls, unwinder_found → end of the script |
| `./libunwindtrail/fuzz/regression_main.c:115`, replay | `./libunwindtrail/libunwindtrail/walk.fuzz.c:119`, `./libunwindtrail/CMakeLists.txt:308` | Empty input plus files, abort on a violated invariant, error on a missing or empty corpus. No dedicated test for allocation errors found | K/B replay, read_all → registration `./libunwindtrail/CMakeLists.txt:315` |

## 3. Statistics

| Confirmed type | Critical | High | Medium | Low | Total |
|---|---:|---:|---:|---:|---:|
| Runtime defect | 0 | 0 | 1 | 0 | 1 |
| Test defect | 0 | 0 | 4 | 1 | 5 |
| Coverage gap | 0 | 0 | 1 | 0 | 1 |
| Maintainability risk | 0 | 0 | 1 | 2 | 3 |
| **Total** | **0** | **0** | **7** | **3** | **10** |

**1 runtime defect**, 1 open question and 2 systemic patterns. The open question and the patterns are not included in the ten confirmed entries. No confirmed build/link errors or separate convention violations within the reviewed scope.

## 4. File-ranking table

| File | Score | Risk and parts examined | Depth |
|---|---:|---|---|
| `./libunwindtrail/libunwindtrail/walk.c` | 5 | Stop precedence, counters, range arithmetic, accessors | full |
| `./libunwindtrail/libunwindtrail/private/walk.h` | 5 | Lifetime and layout of context and walk state | full |
| `./libunwindtrail/libunwindtrail/itanium/backtrace.c` | 5 | Both entries, native callbacks, feature branches, region | full |
| `./libunwindtrail/libunwindtrail/windows/backtrace.c` | 5 | Cursor, memory bounds, metadata, SEH and commit | full |
| `./libunwindtrail/libunwindtrail/libunwindtrail.h` | 5 | Entire public contract including return values | full |
| `./libunwindtrail/libunwindtrail/itanium.h` | 4 | Macros and inline adapters of both conventions | full |
| `./libunwindtrail/libunwindtrail/details/platform_config.h` | 4 | Platform probe, CPU, ABI and error branches | full |
| `./libunwindtrail/libunwindtrail/private/windows_x64.h` | 4 | Function pointer and CONTEXT layout | full |
| `./libunwindtrail/libunwindtrail/private/itanium_features.h.in` | 4 | Probe results and address correction | full |
| `./libunwindtrail/CMakeLists.txt` | 4 | Platform, linking, export, test targets and installation | full |
| `./libunwindtrail/cmake/libunwindtrail-itanium-unwinder.cmake` | 4 | Runtime selection, individual probes, cache and calibration | full |
| `./libunwindtrail/tests/CMakeLists.txt` | 4 | Fixture, language variants and test registration | full |
| `./libunwindtrail/libunwindtrail/walk.test.c` | 4 | Steps, limit values, callback stop, getters | full |
| `./libunwindtrail/libunwindtrail/push.test.c` | 4 | Skip, end marker, limit and final state | full |
| `./libunwindtrail/libunwindtrail/itanium/backtrace.test.c` | 4 | Comparison of all bits and PC correction | full |
| `./libunwindtrail/libunwindtrail/windows/step.test.c` | 4 | Tables, handlers, pages, mock and rollback | full |
| `./libunwindtrail/libunwindtrail/stacktrail_contract.test.c` | 4 | Four adapter variants, fixed frames and errors | full |
| `./libunwindtrail/libunwindtrail/walk.fuzz.c` | 4 | Input format and invariants | full |
| `./libunwindtrail/fuzz/regression_main.c` | 4 | Directory, buffer, reading and release | full |
| `./libunwindtrail/tests/windows/driver.c` | 4 | Real exceptions, threads, DLL, reference | full |
| `./libunwindtrail/tests/itanium/driver.c` | 4 | Signals, missing tables, DSO and threads | full |
| `./libunwindtrail/tests/support/itanium_system.h` | 4 | Function comparison, thread start and join | full |
| `./libunwindtrail/tests/stacktrail/driver.c` | 4 | Skip, stop and symbols on the real stack | full |
| `./libunwindtrail/tests/adapter/driver.c` | 4 | Signatures and result of both adapters | full |
| `./libunwindtrail/cmake/libunwindtrail-check-calls.cmake` | 4 | Symbol filter and error propagation | full |
| `./CMakeLists.txt` | 3 | Superbuild, test switches and project version | full |
| `./CMakePresets.policy.json` | 3 | Flags, variants and test selection | full |
| `./CMakePresets.json` | 3 | Derivations for documentation and fuzzing | full |
| `./libunwindtrail/cmake/libunwindtrail-check-targets.cmake` | 3 | Triples, syntax probe and diagnostics | full |
| `./libunwindtrail/cmake/libunwindtrail-expect-compile-error.cmake` | 3 | Return code and patterns | full |
| `./libunwindtrail/libunwindtrail/details/platform_config.test.c` | 3 | Expected macros and negative cases | full |
| `./libunwindtrail/tests/support/check.h` | 3 | Abort also under NDEBUG | full |
| `./libunwindtrail/tests/stacktrail/stubs.c` | 3 | Memory, inline and error path | full |
| `./libunwindtrail/tests/stacktrail/include/libstacktrail/private/config.h` | 3 | Attributes and IPInfo selection | full |
| `./libunwindtrail/tests/stacktrail/include/libstacktrail/private/internal.h` | 3 | Test state and callback data | full |
| `./libunwindtrail/tests/itanium/without_tables.c` | 3 | Call and prevention of the tail call | full |
| `./libunwindtrail/tests/languages/consumer.h` | 3 | Public functions in the C branch | full |
| `./libunwindtrail/tests/example/driver.c` | 3 | Output and return criterion | full |
| `./.github/scripts/test-platform.sh` | 3 | Native variants and fallback | full |
| `./.github/scripts/test-cross.sh` | 3 | Toolchains, emulator and test variants | full |
| `./.github/workflows/build.yml` | 3 | Lines 122–150, 170–209, 253–306, 327–389, 442–500, toolchains and presets | targeted |
| `./.github/workflows/targets.yml` | 3 | Lines 44–61, 83–88, 110–118, cross and Intel calls | targeted |
| `./.github/workflows/bsd.yml` | 3 | Lines 44–48, 66 and 87, VM and compiler selection | targeted |
| `./.github/workflows/fuzz.yml` | 3 | Lines 55–58 and 107–131, target selection, build and seeds | targeted |
| `./libunwindtrail/libunwindtrail/compat/unwind.h` | 2 | Include forwarding | full |
| `./libunwindtrail/libunwindtrail/version.h.in` | 2 | Version macros | full |
| `./libunwindtrail/libunwindtrail/itanium/CMakeLists.txt` | 2 | Sources and generated header | full |
| `./libunwindtrail/libunwindtrail/windows/CMakeLists.txt` | 2 | Sources and step test | full |
| `./libunwindtrail/cmake/libunwindtrail-config.cmake.in` | 2 | Import and components | full |
| `./libunwindtrail/cmake/libunwindtrail-api-docs.cmake` | 2 | Input and preprocessor of the API reference | full |
| `./libunwindtrail/libunwindtrail/details/platform_config_not_included.c` | 2 | Include missing on purpose | full |
| `./libunwindtrail/tests/itanium/fixture.c` | 2 | DSO callback | full |
| `./libunwindtrail/tests/windows/fixture.c` | 2 | DLL callback | full |
| `./libunwindtrail/tests/windows/fixture.h` | 2 | Import and export | full |
| `./libunwindtrail/tests/languages/driver.c` | 2 | C99 entry | full |
| `./.github/scripts/android-run.sh` | 2 | Distribution of test and corpus | full |
| `./.github/scripts/check-platforms.sh` | 2 | Lines 44–47 and 72–98, platform switches | targeted |
| `./.github/scripts/standalone-build.sh` | 2 | Lines 98–121, test against the installation | targeted |
| `./.github/workflows/docs.yml` | 2 | Lines 78–102, coverage collection | targeted |
| `./.github/workflows/codeql.yml` | 2 | Line 89, configuration without tests | targeted |
| `./.clang-tidy` | 2 | Lines 6–35, enabled groups and error policy | targeted |
| `./libunwindtrail/.clang-tidy` | 2 | C exceptions and naming | full |
| `./libunwindtrail/tests/languages/.clang-tidy` | 2 | Exceptions for older dialects | full |
| `./vcpkg.json` | 2 | Package version and dependencies | skimmed |
| `./vcpkg-configuration.json` | 1 | Registry baseline | skimmed |
| `./libunwindtrail/tests/itanium/fixture.h` | 1 | Callback type | full |
| `./libunwindtrail/tests/itanium/without_tables.h` | 1 | Test prototype | full |
| `./libunwindtrail/tests/stacktrail/include/libstacktrail/export.h` | 1 | Empty export marker | full |
| `./libunwindtrail/fuzz/corpus/libunwindtrail.walk.fuzz/above-limit` | 1 | Seed size and up to the first 34 bytes | skimmed |
| `./libunwindtrail/fuzz/corpus/libunwindtrail.walk.fuzz/backend-error` | 1 | Seed size and up to the first 34 bytes | skimmed |
| `./libunwindtrail/fuzz/corpus/libunwindtrail.walk.fuzz/range-overflow` | 1 | Seed size and up to the first 34 bytes | skimmed |
| `./libunwindtrail/fuzz/corpus/libunwindtrail.walk.fuzz/range-valid` | 1 | Seed size and up to the first 34 bytes | skimmed |
| `./libunwindtrail/fuzz/corpus/libunwindtrail.walk.fuzz/return-address-one` | 1 | Seed size and up to the first 34 bytes | skimmed |
| `./libunwindtrail/fuzz/corpus/libunwindtrail.walk.fuzz/stack-goes-back` | 1 | Seed size and up to the first 34 bytes | skimmed |
| `./libunwindtrail/fuzz/corpus/libunwindtrail.walk.fuzz/three-frames` | 1 | Seed size and up to the first 34 bytes | skimmed |
| `./libunwindtrail/fuzz/corpus/libunwindtrail.walk.fuzz/zero-address` | 1 | Seed size and up to the first 34 bytes | skimmed |

No file with score 4 or 5 was reviewed incompletely. The review depth refers to the source text. For statements about runtime, the limitations above apply.

## 5. Findings as a checklist

Status of 2027-01-02, added after the analysis: all 10 findings are resolved, and the open question is decided. Only this paragraph, the check marks and the lines "Status" are new. The rest of the report, with its line numbers, describes commit `a4f88ee`.

### 🔴 Critical

No confirmed findings within the reviewed scope.

### 🟠 High

No confirmed findings within the reviewed scope.

### 🟡 Medium

- [x] **1.** `./libunwindtrail/libunwindtrail/itanium/backtrace.c:81` — Medium · high · Runtime defect · correctness
  - **Symptom → cause** — A frame without unwind data gets the start of the previous region. The code discards the repeated value only if a separate function lookup is available and fails. Without this capability, line 86 returns the unchecked value.
  - **Violated contract or invariant** — `./libunwindtrail/libunwindtrail/libunwindtrail.h:269` and `./libunwindtrail/libunwindtrail/libunwindtrail.h:282` require the region of this frame, and 0 if tables are missing. `./docs/differences.md:40` and `./CHANGELOG.md:5` confirm this. `./docs/design.md:92` names the dependency on the lookup, but does not permit the region of another function.
  - **Feasible path** — `./libunwindtrail/tests/itanium/without_tables.c:13` calls the public API with a valid callback. The macro `./libunwindtrail/libunwindtrail/itanium/backtrace.c:183` in `./libunwindtrail/libunwindtrail/itanium/backtrace.c:199` sets skip to 1. For the hidden entry, `./libunwindtrail/libunwindtrail/itanium/backtrace.c:167` stores its start S ≠ 0, `./libunwindtrail/libunwindtrail/walk.c:46` consumes skip. At the next valid return address without a Frame Description Entry (FDE), GCC reports S again. `./libunwindtrail/libunwindtrail/itanium/backtrace.c:145` calls the region query. With `repeated=true` and the bit from `./libunwindtrail/libunwindtrail/itanium/backtrace.c:241` missing, the lookup is skipped. Line 151 stores S, `./libunwindtrail/libunwindtrail/walk.c:51` calls the consumer and `./libunwindtrail/libunwindtrail/walk.c:176` returns S. The same applies to the GCC entry in `./libunwindtrail/libunwindtrail/itanium/backtrace.c:204`.
  - **Trigger and premises** — Linux x86-64, GCC with the DWARF unwinder of libgcc 14.2, normal return address greater than 1, no signal trampoline, a caller actually without an FDE as provided for in `./libunwindtrail/tests/CMakeLists.txt:90`. `LIBUNWINDTRAIL_FIND_PC_MODE=DISABLED` is permitted (`./README.md:136`). The individual probes and `./libunwindtrail/cmake/libunwindtrail-itanium-unwinder.cmake:150` leave REGION_START on and FIND_ENCLOSING off. AUTO can also cause this in a cross build without an emulator (line 114). Definitions in `./libunwindtrail/libunwindtrail/private/itanium_features.h.in:9` and `./libunwindtrail/libunwindtrail/private/itanium_features.h.in:11`, use in `./libunwindtrail/libunwindtrail/itanium/backtrace.c:150` and `./libunwindtrail/libunwindtrail/itanium/backtrace.c:241`. With all options disabled, the field stays 0. With an active lookup and a missing FDE, the correction works.
  - **Evidence status** — Static derivation for the variant named. [GCC 14.2.0, unwind.inc, _Unwind_Backtrace, lines 279–298](https://raw.githubusercontent.com/gcc-mirror/gcc/releases/gcc-14.2.0/libgcc/unwind.inc) calls back before stopping at END as well. [GCC 14.2.0, unwind-dw2.c, lines 352–366 and 937–961](https://raw.githubusercontent.com/gcc-mirror/gcc/releases/gcc-14.2.0/libgcc/unwind-dw2.c) reads `bases.func` and, on a new step, clears the LSDA but not this base. [GCC 14.2.0, unwind-dw2-fde.c, _Unwind_Find_FDE, lines 1117–1196](https://raw.githubusercontent.com/gcc-mirror/gcc/releases/gcc-14.2.0/libgcc/unwind-dw2-fde.c) writes the base on a hit. The local ELF evidence `libgcc_s.so.1` (SHA-256 `96c052980c61f341ed58c5286b8c4f14d798ddfd83bd72a2e80a4a8262b0a76f`) shows the region access at 0x1fea4, the lookup at 0x215cd, the normal failure path through 0x21a08 to status 5 at 0x21984, and the callback at 0x238aa before the end check at 0x238b1. No run with DISABLED.
  - **Impact** — The callback can receive the library's own function as the region of its caller. The raw IP is independent of this. No evidence of a crash or of a change to the stack data.
  - **Rating rationale** — Two conditions have to coincide. The API permits both, and the flow of values directly proves the wrong result. The impact stays limited to attribution.
  - **Fix strategy** — For an unconfirmed repetition on affected providers, report an unknown region or conservatively disable the capability. Secure real recursion with proven tables and the variant without lookup separately.
  - **Status (2027-01-02)** — Fixed in `5ab3769`. Without a lookup, a repeated region counts as not available. That also applies to a recursive call, which cannot be told apart then. With the old code and `LIBUNWINDTRAIL_FIND_PC_MODE=DISABLED`, the test of finding 2 fails.

- [x] **2.** `./libunwindtrail/tests/itanium/driver.c:321` — Medium · high · Test defect · test quality
  - **Symptom → cause** — The test ties the check of the region to the optional lookup bit, whose absence triggers no. 1.
  - **Safeguarded behavior** — `./libunwindtrail/tests/itanium/driver.c:337` requires no region for frames without tables. The driver collects it in line 72 and calls the test in line 352.
  - **Misleading case** — With one frame, status END, REGION_START active, FIND_ENCLOSING inactive and `region[0]=S` from no. 1, neither the zero check from line 51 nor the one from line 321 on takes effect. On x86-64, the checks 316–320 pass. Disabling all options in `./.github/scripts/test-platform.sh:42` tests another combination.
  - **Linked finding** — No. 1.
  - **Evidence status** — Static, all branches of the test case and the options `./libunwindtrail/CMakeLists.txt:125` compared.
  - **Impact** — The wrong public result satisfies all assertions executed in this case.
  - **Rating rationale** — Same severity as no. 1. The skipped comparison is unambiguous irrespective of optimization.
  - **Fix strategy** — Add a case with only the lookup disabled and independently proven absence of the tables. Also check the reported region there when the library offers no function lookup.
  - **Status (2027-01-02)** — Fixed in `5ab3769`. If the walk ends at the function, its region has to be 0, with or without the lookup. `test-platform.sh` has a build with only the lookup switched off.

- [x] **3.** `./libunwindtrail/tests/windows/driver.c:267` — Medium · high · Test defect · test quality
  - **Symptom → cause** — The Windows reference comparison searches for two adjacent equal addresses at any position.
  - **Safeguarded behavior** — `./libunwindtrail/tests/windows/driver.c:264` requires a common suffix of at least two return addresses, line 284 common outer frames.
  - **Misleading case** — The sequence A,B,C,D and the reference X,B,C,E with D ≠ E pass at i=j=1. Different outer frames go undetected. A premature end after C would be sufficient as well.
  - **Linked finding** — none established.
  - **Evidence status** — Static comparison of the loops in `./libunwindtrail/tests/windows/driver.c:257` to line 274, registered through main line 295.
  - **Impact** — A stack reported as complete, but shortened or falsified on the outside, can pass the comparison.
  - **Rating rationale** — The reference test is the direct cross-check of the real Windows stack. The loops accept the counterexample deterministically.
  - **Fix strategy** — Compare from the outer end of both recordings and assess possible capacity limits separately.
  - **Status (2027-01-02)** — Fixed in `5ab3769`: the comparison starts at the outermost frame. Only the syntax was checked here; the test runs in CI, with MSVC and clang-cl.

- [x] **4.** `./libunwindtrail/tests/windows/driver.c:144` — Medium · high · Test defect · test quality
  - **Symptom → cause** — The artificial exception code is always passed on by the internal access filter. So the position of the guard boundary stays unchecked.
  - **Safeguarded behavior** — According to `./docs/design.md:15` and `./libunwindtrail/libunwindtrail/windows/backtrace.c:20`, access exceptions of the user callback must reach the caller as well. Today, `./libunwindtrail/libunwindtrail/walk.c:51` is correctly outside the step protection in `./libunwindtrail/libunwindtrail/windows/backtrace.c:276`.
  - **Misleading case** — If the same protection mistakenly enclosed the callback too, `./libunwindtrail/libunwindtrail/windows/backtrace.c:22` would still choose CONTINUE_SEARCH for 0xe1234567. The outer handler in `./libunwindtrail/tests/windows/driver.c:157` would still set handled. In this counter-case, an EXCEPTION_ACCESS_VIOLATION reported by the callback would be caught. The separate interruption test triggers its exception before the recording (line 174).
  - **Linked finding** — none established.
  - **Evidence status** — Static cross-check of the three exception codes and filters. No executed fault simulation.
  - **Impact** — A regression of the SEH boundary could disguise a user error as a walk error and pass the test.
  - **Rating rationale** — The guard boundary is explicitly promised. The existing code value certainly does not distinguish the two arrangements.
  - **Fix strategy** — In addition, raise in the callback, in a controlled way, an exception code that the inner filter handles, and verify that it arrives at the outer handler.
  - **Status (2027-01-02)** — Fixed in `5ab3769`. The callback also raises the two exceptions that the library catches itself. Only the syntax was checked here, as for finding 3.

- [x] **5.** `./libunwindtrail/libunwindtrail/walk.fuzz.c:113` — Medium · high · Test defect · test quality
  - **Symptom → cause** — The fuzz check computes the remaining size without first establishing the upper address bound.
  - **Safeguarded behavior** — `./libunwindtrail/libunwindtrail/walk.fuzz.c:120` requires accepted read intervals to lie within the bounds. Production checks this correctly in `./libunwindtrail/libunwindtrail/walk.c:99` and `./libunwindtrail/libunwindtrail/walk.c:106`.
  - **Misleading case** — LP64, 24 input bytes as base=0x1000, pc=0x1010, rva[0]=0x18, rva[1]=8. The aligned address 0x1018 is beyond high. If the code under test lost the upper bound in the SP check, the unsigned subtraction would give 2⁶⁴−8 both in the code under test and in the test. The lower bound and the size comparison would be true. The separate function test of the RVAs does not take effect because 0x18 ≥ 8. The second decoder of the same input sees 0x1000000000000010 in the first IP word and 0x1800000000000010 as SP, so the ordered walk stops before the callback.
  - **Linked finding** — none established.
  - **Evidence status** — Static calculation for little endian based on `./libunwindtrail/libunwindtrail/walk.fuzz.c:45`, `./libunwindtrail/libunwindtrail/walk.fuzz.c:61`, `./libunwindtrail/libunwindtrail/walk.fuzz.c:98–115` and `./libunwindtrail/libunwindtrail/walk.fuzz.c:129–153`. Defined modulo arithmetic. No statement about an access actually permitted in today's core.
  - **Impact** — A slot accepted beyond the upper end can satisfy the claimed invariant. The fixed bounds in `./libunwindtrail/libunwindtrail/walk.test.c:217` check other examples.
  - **Rating rationale** — An essential part of the bounds test relies on the same precondition as the code under test. The concrete result follows from the unsigned operands.
  - **Fix strategy** — Check the order of both bounds and the position of the start address independently before the subtraction. Add an aligned slot directly above the bound as a regression.
  - **Status (2027-01-02)** — Fixed in `5ab3769`, with the example as a new input of the corpus and a case in `walk.test.c`. Both tests fail if the upper limit is not checked.

- [x] **6.** `./libunwindtrail/tests/support/itanium_system.h:91` — Medium · high · Coverage gap · test quality
  - **Symptom → cause** — The thread tests each start four workers and then wait for them. No checkpoint proves that two recordings were active at the same time.
  - **Risk path** — `./libunwindtrail/libunwindtrail/itanium/backtrace.c:187` and `./libunwindtrail/libunwindtrail/windows/backtrace.c:289` must keep state and user data separate with overlapping callbacks as well (`./docs/design.md:104`).
  - **Search scope** — `./libunwindtrail/tests/` without upstream, `./libunwindtrail/libunwindtrail/` and CTest registration. Search for thread_entry, test_threads, test_run_threads, barrier, pthread_create, CreateThread and nested up to `./libunwindtrail/tests/itanium/driver.c:213`, `./libunwindtrail/tests/support/itanium_system.h:114` and `./libunwindtrail/tests/windows/driver.c:246`.
  - **Result** — A permitted schedule lets each worker finish its 32 short recordings before the next one begins with its first. Waiting and joining prove completion. The nested calls concern the same thread.
  - **Evidence status** — Static schedule analysis of the Windows, MinGW and POSIX branches.
  - **Impact** — Proof of a separation of overlapping recordings is missing. No production race derived from this.
  - **Rating rationale** — The states examined belong to both main entries. The missing coordination is directly visible; there is no measurement of how often execution is serial.
  - **Fix strategy** — Coordinate two simultaneously active callbacks with a bounded waiting time, and check different user data and expected results per worker.
  - **Status (2027-01-02)** — Closed in `5ab3769`. In each round, all four threads are inside a callback at the same time, and each stops at another frame. The test for `itanium/` fails if the walks share their state; the one for Windows was only checked for its syntax.

- [x] **7.** `./libunwindtrail/libunwindtrail/details/platform_config.h:162` — Medium · high · Maintainability risk · build & portability
  - **Symptom → cause** — The public include probe can accept more platform combinations than the support table names. Individual CPU rules and the list of operating systems are maintained independently.
  - **Locations** — `./README.md:25`, `./README.md:84–94` and `./README.md:157`, `./libunwindtrail/libunwindtrail/details/platform_config.h:8`, `./libunwindtrail/libunwindtrail/details/platform_config.h:29`, `./libunwindtrail/libunwindtrail/details/platform_config.h:71`, `./libunwindtrail/libunwindtrail/details/platform_config.h:96`, `./libunwindtrail/libunwindtrail/details/platform_config.h:162–175`, `./libunwindtrail/cmake/libunwindtrail-check-targets.cmake:22` and `./docs/stacktrail.md:29`. The public probe is explicitly provided for by `./docs/decisions/0001-adopt-cmake-canonical.md:38`.
  - **Mechanism** — For Clang with Linux and Android macros, RISC-V and LP64, exactly one OS flag for Android and exactly one CPU flag for riscv64 result. The ABI check requires no Windows ABI flag here. All sums fit, although only x86-64 and arm64 are named for Android. Likewise, line 144 accepts i386 on Linux irrespective of the compiler. The Clang syntax matrix explicitly expects this last combination to be positive (line 24), the README limits it to GCC.
  - **Evidence status** — Static evaluation of the macros and of the positive and negative list. No claimed link error and no assumption about available SDKs.
  - **Impact** — A consumer that decides between the library and an alternative based on the probe gets a positive signal outside the promised matrix for such constellations. New ports require changes in three separate places.
  - **Rating rationale** — The deviation is proven by the conditions, and the probe has a documented use. Effects are limited to the choice of target.
  - **Fix strategy** — Define the meaning of the probe unambiguously and align supported combinations in header, test matrix and documentation together. Also check unsupported combinations of two features that are each known on their own.
  - **Status (2027-01-02)** — Fixed in `5ab3769`. The header accepts only the combinations in the table of the README, and the matrix of targets checks combinations that are not supported.

### 🟢 Low

- [x] **8.** `./libunwindtrail/cmake/libunwindtrail-itanium-unwinder.cmake:24` — Low · high · Maintainability risk · build & portability
  - **Symptom → cause** — The setting for the language standard is among the general compiler options of the check. A later standard option can override it.
  - **Locations** — `./libunwindtrail/cmake/libunwindtrail-itanium-unwinder.cmake:22`, `./libunwindtrail/cmake/libunwindtrail-itanium-unwinder.cmake:44`, `./libunwindtrail/cmake/libunwindtrail-itanium-unwinder.cmake:47`, `./libunwindtrail/cmake/libunwindtrail-itanium-unwinder.cmake:75` and `./libunwindtrail/cmake/libunwindtrail-itanium-unwinder.cmake:137`, `./libunwindtrail/CMakeLists.txt:62` and `./CMakePresets.policy.json:20`. `./build/platforms/LIBUNWINDTRAIL_PLATFORM-itanium/CMakeFiles/CMakeConfigureLog.yaml:5140` as well as `./build/platforms/LIBUNWINDTRAIL_PLATFORM-itanium/CMakeFiles/CMakeConfigureLog.yaml:5172`, `./build/platforms/LIBUNWINDTRAIL_PLATFORM-itanium/CMakeFiles/CMakeConfigureLog.yaml:5204`, `./build/platforms/LIBUNWINDTRAIL_PLATFORM-itanium/CMakeFiles/CMakeConfigureLog.yaml:5236`, `./build/platforms/LIBUNWINDTRAIL_PLATFORM-itanium/CMakeFiles/CMakeConfigureLog.yaml:5268`, `./build/platforms/LIBUNWINDTRAIL_PLATFORM-itanium/CMakeFiles/CMakeConfigureLog.yaml:5300`, `./build/platforms/LIBUNWINDTRAIL_PLATFORM-itanium/CMakeFiles/CMakeConfigureLog.yaml:5332` and `./build/platforms/LIBUNWINDTRAIL_PLATFORM-itanium/CMakeFiles/CMakeConfigureLog.yaml:5370` versus `./build/platforms/LIBUNWINDTRAIL_PLATFORM-itanium/compile_commands.json:10`.
  - **Mechanism** — Eight logged GCC 13.3 probes carry `-std=c2x` first and `-std=c17` last. The backend carries only `-std=c2x`. The check keys do not take the language standard option that finally takes effect into account. If a header changes the visible declarations by dialect, configuration and compilation can diverge.
  - **Evidence status** — Existing CMake 4.5.1 log and current setting in the sources compared. The relevant construction of the flags is unchanged. No fresh run.
  - **Impact** — The claimed equality of dialects does not hold in the evidence. No wrong feature decision proven for the GCC declarations at hand.
  - **Rating rationale** — The order is directly proven. A functional difference depends on later changes to headers or toolchains.
  - **Fix strategy** — Set the desired standard and extension mode for the check targets through CMake as well, and take the settings that matter for the probes into account in the cache.
  - **Status (2027-01-02)** — Fixed in `5ab3769`. CMake sets the standard and the extensions for the probes as for the backend; the log of a configuration with and without extensions shows the same option for both.

- [x] **9.** `./libunwindtrail/tests/itanium/driver.c:268` — Low · high · Maintainability risk · test quality
  - **Symptom → cause** — The signal test installs three handlers without saving earlier dispositions or restoring them on leaving.
  - **Locations** — `./libunwindtrail/tests/itanium/driver.c:243`, `./libunwindtrail/tests/itanium/driver.c:248–251`, `./libunwindtrail/tests/itanium/driver.c:260–271`, `./libunwindtrail/tests/itanium/driver.c:289–291` and `./libunwindtrail/tests/itanium/driver.c:349–352`.
  - **Mechanism** — After the return from test_signal, test_without_tables follows in the same process. A later SIGILL, SIGTRAP or SIGABRT still reaches on_trap. When the recording there returns, siglongjmp would jump into a function that has ended. The static buffer object does not extend the lifetime of the jump target. See POSIX.1-2017, DESCRIPTION of [siglongjmp](https://man7.org/linux/man-pages/man3/siglongjmp.3p.html) and [longjmp](https://man7.org/linux/man-pages/man3/longjmp.3p.html) respectively.
  - **Evidence status** — Static, with TEST_SIGNAL active, including the early return path. No second signal observed.
  - **Impact** — Subsequent tests inherit the handling of the trap test. Another such signal threatens an invalid jump back, which makes the original error harder to diagnose.
  - **Rating rationale** — The surviving handlers are visible. Another signal is not intended for the regular following test, and CTest separates the programs.
  - **Fix strategy** — Restore dispositions on all return paths and keep the handlers active only while the jump target is valid, or isolate the signal attempt in a process of its own.
  - **Status (2027-01-02)** — Fixed in `5ab3769`. The handlers are installed only while the target of the jump is valid, and the previous ones are restored before any other check.

- [x] **10.** `./libunwindtrail/tests/example/driver.c:17` — Low · high · Test defect · test quality
  - **Symptom → cause** — The test counts the attempt to print, ignores the return value and checks no final write status.
  - **Safeguarded behavior** — `./libunwindtrail/tests/example/driver.c:23` requires at least one printed frame line and a permitted end.
  - **Misleading case** — With a valid recording and a full output target, the very first print can already fail. The evaluation of the arguments increments count anyway. With a buffered error after main, the success result was likewise already determined. Lines 30–33 accept count greater than 0 and END or NORMAL_STOP.
  - **Linked finding** — none established.
  - **Evidence status** — Static evaluation of the count and the process status, registration `./libunwindtrail/tests/CMakeLists.txt:101`.
  - **Impact** — The example can report success without a single line written successfully.
  - **Rating rationale** — Limited to the example test with output errors. No condition takes the write status into account.
  - **Fix strategy** — Take output errors and errors of the final flush into account in the test result, or check the lines actually printed in the test driver.
  - **Status (2027-01-02)** — Fixed in `53d6ecb`. The example checks the stream after the walk, with a final flush, and ends with 1 after an error; confirmed with `/dev/full`.

### ❔ Open questions

- [x] **11.** `./libunwindtrail/libunwindtrail/walk.c:65` — Potentially Medium · Open question · error handling
  - **Missing premise** — After a valid public entry without a visible frame, can a supported provider deliver a normal null-IP marker, or can the first Windows step regularly end with STEP_END? `./libunwindtrail/libunwindtrail/libunwindtrail.h:144` requires an error if zero frames are reported. The Itanium check `./libunwindtrail/libunwindtrail/itanium/backtrace.c:109` does reject an empty native end, but the stop status stored at `./libunwindtrail/libunwindtrail/walk.c:36` would take precedence. Windows passes STEP_END on directly as the end through `./libunwindtrail/libunwindtrail/windows/backtrace.c:252` and `./libunwindtrail/libunwindtrail/walk.c:124`.
  - **Missing evidence** — A guaranteed provider order, or a reproducible sequence from a supported public call with a valid stack. `./libunwindtrail/libunwindtrail/walk.test.c:205` and `./libunwindtrail/libunwindtrail/push.test.c:83` prove only the behavior of the private functions. A missing table alone does not prove a null-IP marker.
  - **Potential impact if confirmed** — The consumer could take an empty trace for one that ended regularly. The mere absence of further native callbacks without a marker is already handled correctly on Itanium.
  - **Status (2027-01-02)** — Decided in `5ab3769`: a walk without any frame is an error in the core, whatever the unwinder reports. Whether a supported unwinder gets there remains unknown.

## 6. Systemic patterns

1. **Dependencies between configuration features** — Two verified cases, no. 1 and 7. Counted was one decision each in `./libunwindtrail/libunwindtrail/itanium/backtrace.c:81` and `./libunwindtrail/libunwindtrail/details/platform_config.h:162`, where features known individually give an unexpected result together. The search space was both backends, the platform header, the feature probes and the target matrix. The test gap no. 2 does not count as a third production site.
2. **Tests accept a weaker state than promised** — Four verified comparisons or omissions, no. 2, 3, 5 and 10. For the project's own unit, fuzz and functional tests, the success criteria were compared with the stop conditions and return values. Counted was one concrete counterexample each for the region (`./libunwindtrail/tests/itanium/driver.c:321`), the suffix (`./libunwindtrail/tests/windows/driver.c:267`), the interval bound (`./libunwindtrail/libunwindtrail/walk.fuzz.c:113`) and the output (`./libunwindtrail/tests/example/driver.c:17`). The choice of the exception code and the missing synchronization concern the execution of the tests and are not counted here.

The numbers refer to cases traced individually. Further search hits without a confirmed mechanism were not extrapolated.
