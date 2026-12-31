# SPDX-License-Identifier: MIT
cmake_minimum_required(VERSION 3.28)
file(MAKE_DIRECTORY "${DESTINATION}")
file(COPY "${SOURCE}/libstacktrail-unwind.cmake" DESTINATION "${DESTINATION}")
file(COPY "${SOURCE}/../upstream/cmake/libstacktrail-unwind.test.cmake"
     DESTINATION "${DESTINATION}")
include("${DESTINATION}/libstacktrail-unwind.test.cmake")
