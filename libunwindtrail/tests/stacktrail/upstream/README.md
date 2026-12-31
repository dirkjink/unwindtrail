# Pinned Stacktrail regression source fixture

Source: https://github.com/dirkjink/stacktrail
Commit: b079a266a0a901ea0219b25bc4b904f0753d475c (master on 2026-12-31).

The three C source/header files and two CMake files were copied unchanged
from the repository (libstacktrail/libstacktrail/ and libstacktrail/cmake/).
SHA256SUMS records their exact bytes and the original LICENSE. The fixture
is test-only and does not become part of the production library. The
adapted probe in ../discovery/libstacktrail-unwind.cmake retains the same
BSD-3-Clause license; its changes correspond to the included discovery
patch. No upstream repository was modified.
