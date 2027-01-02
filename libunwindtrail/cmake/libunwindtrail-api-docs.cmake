# SPDX-FileCopyrightText: 2026 unwindtrail contributors
#
# SPDX-License-Identifier: MIT

# API reference of libunwindtrail with Doxygen: the target libunwindtrail_api_docs writes
# HTML to <build>/api/html. Input are the public headers and the main page
# in docs/libunwindtrail.dox. Every Doxygen warning fails the target, an undocumented
# element of the public API included, so the reference stays complete
# (rule CODE-36). Included by the package's CMakeLists.txt with
# LIBUNWINDTRAIL_BUILD_API_DOCS; copy the pattern for every library package.

find_package(Doxygen 1.9.8 REQUIRED)

set(DOXYGEN_PROJECT_NAME "libunwindtrail")
set(DOXYGEN_PROJECT_NUMBER "${PROJECT_VERSION}")
set(DOXYGEN_PROJECT_BRIEF "${PROJECT_DESCRIPTION}")
set(DOXYGEN_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/api")
set(DOXYGEN_GENERATE_LATEX NO)
# Include paths as a consumer writes them: <libunwindtrail/libunwindtrail.h>.
set(DOXYGEN_FULL_PATH_NAMES YES)
set(DOXYGEN_STRIP_FROM_PATH "${PROJECT_SOURCE_DIR}" "${PROJECT_BINARY_DIR}")
set(DOXYGEN_STRIP_FROM_INC_PATH ${DOXYGEN_STRIP_FROM_PATH})
set(DOXYGEN_RECURSIVE YES)
# private/ is never installed and no part of the API (LAY-4).
set(DOXYGEN_EXCLUDE_PATTERNS "*/private/*")
set(DOXYGEN_FILE_PATTERNS "*.h" "*.dox")
# "Data Structures" instead of "Classes", as fits C.
set(DOXYGEN_OPTIMIZE_OUTPUT_FOR_C YES)
set(DOXYGEN_EXTRACT_ALL NO)
set(DOXYGEN_WARN_IF_UNDOCUMENTED YES)
# A documented function without \param for each parameter, or without
# \return for its value, is incomplete as well (rule CODE-36).
set(DOXYGEN_WARN_NO_PARAMDOC YES)
set(DOXYGEN_WARN_AS_ERROR FAIL_ON_WARNINGS)
set(DOXYGEN_QUIET YES)
# The export macro is noise in a signature: expanded to nothing.
set(DOXYGEN_ENABLE_PREPROCESSING YES)
set(DOXYGEN_MACRO_EXPANSION YES)
set(DOXYGEN_EXPAND_ONLY_PREDEF YES)
set(DOXYGEN_PREDEFINED "LIBUNWINDTRAIL_EXPORT=")
# Reproducible output: no generation date in the page footers, and no
# graphs, which would depend on whether Graphviz happens to be installed.
set(DOXYGEN_TIMESTAMP NO)
set(DOXYGEN_HAVE_DOT NO)

# The source directory is searched for *.h only: the sources and unit
# tests sit next to the headers (P1204R0). Of the generated headers, version.h
# is part of the API; export.h is written by CMake (GenerateExportHeader) and
# holds no API of its own.
doxygen_add_docs(libunwindtrail_api_docs
    "${PROJECT_SOURCE_DIR}/docs/libunwindtrail.dox"
    "${PROJECT_SOURCE_DIR}/libunwindtrail"
    "${PROJECT_BINARY_DIR}/libunwindtrail/version.h"
    COMMENT "Generating the libunwindtrail API reference with Doxygen")
