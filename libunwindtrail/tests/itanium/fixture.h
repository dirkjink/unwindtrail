// SPDX-FileCopyrightText: 2026 unwindtrail contributors
//
// SPDX-License-Identifier: MIT

#pragma once

typedef int (*fixture_callback)(void *);

// Calls back from a shared library.
int fixture_invoke(fixture_callback callback, void *data);
