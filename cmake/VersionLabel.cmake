# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2027 Xavier Roche

# Write OUT, which defines HTTQTVERSION_LABEL as VERSION, or VERSION-LABEL (commit) for a pre-release.
# Usage: cmake -DSRC=dir -DOUT=file -DVERSION=3.53.0 -DLABEL=dev [-DGIT=git] -P VersionLabel.cmake
set(text "${VERSION}")
if(NOT LABEL STREQUAL "")
    string(APPEND text "-${LABEL}")
    # A tarball unpacked inside another repository must not show that repository's commit.
    if(GIT AND EXISTS "${SRC}/.git")
        execute_process(COMMAND "${GIT}" -C "${SRC}" rev-parse --short=8 HEAD
            OUTPUT_VARIABLE sha RESULT_VARIABLE rc OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
        if(rc EQUAL 0 AND sha MATCHES "^[0-9a-f]+$")
            string(APPEND text " (${sha})")
        endif()
    endif()
endif()
file(WRITE "${OUT}.tmp" "#define HTTQTVERSION_LABEL \"${text}\"\n")
# Rewriting the same text would rebuild every file that includes it.
execute_process(COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${OUT}.tmp" "${OUT}")
file(REMOVE "${OUT}.tmp")
