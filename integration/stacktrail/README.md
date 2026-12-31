# Optional Stacktrail unwinder discovery patch

Applicable to master commit b079a266a0a901ea0219b25bc4b904f0753d475c.
From that Stacktrail checkout, verify and apply the included patch:

    git apply --check /path/to/stacktrail-unwindtrail-discovery.patch
    git apply /path/to/stacktrail-unwindtrail-discovery.patch

The patch introduces LIBSTACKTRAIL_USE_UNWINDTRAIL=ON and requires an installed
unwindtrail 0.3 package. Example option on a supported platform (or a future MSVC-port build):

    -DLIBSTACKTRAIL_USE_UNWINDTRAIL=ON -DCMAKE_PREFIX_PATH=<unwindtrail-install-prefix>

**The patch alone does not enable full MSVC builds of Stacktrail.** It
only addresses configure-time unwinder discovery and installed package
dependency selection. Native MSVC barriers are explained in
../../docs/STACKTRAIL-INTEGRATION.md. The patch incorporates context from
the BSD-3-Clause Stacktrail CMake files; see the original license under
../../tests/stacktrail/upstream/LICENSE.
