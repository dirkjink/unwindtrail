// SPDX-FileCopyrightText: 2026 unwindtrail contributors
//
// SPDX-License-Identifier: MIT

// Not a test: the input of the test
// libunwindtrail.details.platform_config.not-included in
// libunwindtrail/CMakeLists.txt, which passes only if this file does not
// compile. It reads a flag without including
// <libunwindtrail/details/platform_config.h>, the mistake that an #ifdef
// would let pass (rule PLAT-5).
#if LIBUNWINDTRAIL_IS(OS_LINUX)
int main(void) { return 0; }
#endif
