# SPDX-FileCopyrightText: 2026 unwindtrail contributors
#
# SPDX-License-Identifier: MIT

# Passes only if the static library calls nothing but the unwinder and functions
# that copy or clear memory: then its own code neither allocates memory nor takes
# a lock. For the test libunwindtrail.calls in the package's CMakeLists.txt.
#
#   cmake -DNM=<nm> -DLIBRARY=<static library> -DUNDERSCORE=<ON|OFF>
#         -P libunwindtrail-check-calls.cmake
#
# UNDERSCORE: the system puts an underscore before every name (macOS).
execute_process(
  COMMAND "${NM}" -u "${LIBRARY}"
  RESULT_VARIABLE result
  OUTPUT_VARIABLE output
  ERROR_VARIABLE error)
if(NOT result STREQUAL "0")
  message(FATAL_ERROR "${NM} failed: ${error}")
endif()

set(unwinder_found OFF)
set(unexpected "")
string(REGEX REPLACE "\r?\n" ";" lines "${output}")
foreach(line IN LISTS lines)
  # "  U name" or "name"; "walk.c.o:" starts the list of an object file.
  if(line MATCHES ":$" OR NOT line MATCHES "([^ \t]+)[ \t]*$")
    continue()
  endif()
  set(name "${CMAKE_MATCH_1}")
  if(UNDERSCORE)
    # Only one: REGEX REPLACE with "^_" alone can remove all of them.
    string(REGEX REPLACE "^_(.*)$" "\\1" name "${name}")
  endif()
  if(name STREQUAL "_Unwind_Backtrace")
    set(unwinder_found ON)
  endif()
  # What the compiler adds by itself: to protect the stack (also OpenBSD's
  # __retguard), for sanitizers and coverage, and helpers of a processor. Not
  # every name with two underscores: __emutls_get_address() allocates memory.
  if(NOT name MATCHES "^(_Unwind_|unwindtrail_|\\.)" AND
     NOT name MATCHES "^__(stack_chk_|stack_smash_|retguard_|asan_|ubsan_|hwasan_|tsan_|msan_|sanitizer_|gcov_|llvm_|aeabi_|x86\\.)" AND
     NOT name MATCHES "^__(memcpy|memmove|memset)_chk$" AND
     NOT name MATCHES "^(memcpy|memmove|memset|bzero|__bzero|_GLOBAL_OFFSET_TABLE_)$")
    list(APPEND unexpected "${name}")
  endif()
endforeach()
if(NOT unwinder_found)
  message(FATAL_ERROR "No call of _Unwind_Backtrace() found in ${LIBRARY}: the check reads the "
                      "output of ${NM} wrongly:\n${output}")
endif()
if(unexpected)
  list(REMOVE_DUPLICATES unexpected)
  message(FATAL_ERROR "${LIBRARY} calls: ${unexpected}\nOn Unix, the library promises to allocate "
                      "no memory and to take no lock (libunwindtrail.h, unwindtrail_backtrace()).")
endif()
message(STATUS "${LIBRARY} calls only the unwinder")
