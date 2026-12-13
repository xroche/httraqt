# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Xavier Roche

# QString::asprintf() is static in Qt 6, so "s.asprintf(...)" leaves s unchanged.
file(GLOB_RECURSE srcs "${SRC}/sources/*.cpp" "${SRC}/sources/*.h")
foreach(f ${srcs})
    file(STRINGS "${f}" hits REGEX "[A-Za-z_][A-Za-z0-9_]*\\.asprintf\\(")
    if(hits)
        list(APPEND bad "${f}: ${hits}")
    endif()
endforeach()
if(bad)
    string(REPLACE ";" "\n" bad "${bad}")
    message(FATAL_ERROR "asprintf result dropped, assign it instead:\n${bad}")
endif()
