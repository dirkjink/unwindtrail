// SPDX-FileCopyrightText: 2026 unwindtrail contributors
//
// SPDX-License-Identifier: MIT

#include <libunwindtrail/details/platform_config.h>
#include <libunwindtrail/libunwindtrail.h>
#include <libunwindtrail/private/itanium_features.h>

#include <support/check.h>

#include <stddef.h>
#include <stdint.h>
#include <string.h>

// Every capability bit against what the configuration found.
static void test_capabilities(void) {
  const uint32_t caps = unwindtrail_get_capabilities();
  const struct {
    uint32_t bit;
    bool available;
  } features[] = {
      {UNWINDTRAIL_CAP_IP_INFO, LIBUNWINDTRAIL_HAVE_IP_INFO},
      {UNWINDTRAIL_CAP_CFA, LIBUNWINDTRAIL_HAVE_CFA},
      {UNWINDTRAIL_CAP_REGION_START, LIBUNWINDTRAIL_HAVE_REGION_START},
      {UNWINDTRAIL_CAP_LSDA, LIBUNWINDTRAIL_HAVE_LSDA},
      {UNWINDTRAIL_CAP_FIND_ENCLOSING, LIBUNWINDTRAIL_HAVE_FIND_ENCLOSING},
      {UNWINDTRAIL_CAP_X64_GR, LIBUNWINDTRAIL_IS(CPU_X86_64)},
  };
  uint32_t known = 0;
  for (size_t i = 0; i < sizeof features / sizeof features[0]; ++i) {
    CHECK(((caps & features[i].bit) != 0) == features[i].available);
    known |= features[i].bit;
  }
  CHECK((caps & ~known) == 0);
}

// The addresses at the edges of the correction for the unwinder.
static void test_enclosing_function(void) {
  CHECK(unwindtrail_find_enclosing_function(nullptr) == nullptr);
  CHECK(unwindtrail_find_enclosing_function((void *)UINTPTR_MAX) == nullptr);
#if LIBUNWINDTRAIL_HAVE_FIND_ENCLOSING
  void (*const function)(void) = test_enclosing_function;
  uintptr_t entry = 0;
  static_assert(sizeof entry == sizeof function);
  memcpy(&entry, (const void *)&function, sizeof entry);
  const uintptr_t start =
      (uintptr_t)unwindtrail_find_enclosing_function((void *)entry);
  CHECK(start != 0 && start <= entry);
#  if !LIBUNWINDTRAIL_IS(OS_MACOS)
  // On macOS, a region can start at an earlier function.
  CHECK(start == entry);
  // The byte before belongs to another function or to none.
  CHECK((uintptr_t)unwindtrail_find_enclosing_function((void *)(entry - 1)) !=
        entry);
#  endif
#endif
}

int main(void) {
  // What is tested: the backend for <unwind.h> against the features that the
  //   configuration found in the unwinder (itanium_features.h).
  // Success criteria: exactly the capability bits of the features found are
  //   set, that for a register only on x86-64. The lookup of a function accepts
  //   its first byte, does not give it for the byte before, and finds nothing
  //   at the last address, which the correction for the unwinder must not move
  //   past the end of the address space.
  // Why it matters: programs decide by these bits whether a zero means "no
  //   data" or "not supported", and the correction differs between GCC's and
  //   LLVM's unwinder.
  test_capabilities();
  test_enclosing_function();
  return 0;
}
