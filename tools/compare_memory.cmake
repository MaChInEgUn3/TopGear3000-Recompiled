# SPDX-License-Identifier: GPL-3.0-or-later
#
# Tests: two game memory files (--wram-out) must be byte for byte the same.
#   cmake -DA=first.bin -DB=second.bin -P tools/compare_memory.cmake
# Prints "memory: the same" or "memory: DIFFERENT"; when either file is missing (the run that
# writes it was skipped: no GPU renderer there), prints "memory: skipped" (the test's
# SKIP_REGULAR_EXPRESSION).

if(NOT EXISTS "${A}" OR NOT EXISTS "${B}")
  message("memory: skipped (no file from a skipped run: ${A} ${B})")
  return()
endif()
file(SHA256 "${A}" _a)
file(SHA256 "${B}" _b)
file(SIZE "${A}" _sa)
if(_a STREQUAL _b)
  message("memory: the same (${_sa} bytes)")
else()
  message(FATAL_ERROR "memory: DIFFERENT (${A} ${B})")
endif()
