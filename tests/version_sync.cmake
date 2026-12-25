# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Xavier Roche

# The man page, the AppStream file and debian/changelog carry the version by hand, so hold them to PROJECT(VERSION).
file(STRINGS "${SRC}/debian/changelog" deb LIMIT_COUNT 1)
string(REGEX REPLACE "^httraqt \\(([0-9.]+)[~-].*" "\\1" deb "${deb}")
file(STRINGS "${SRC}/desktop/httraqt.metainfo.xml" meta REGEX "<release version=")
list(GET meta 0 meta)
string(REGEX REPLACE ".*<release version=\"([^\"]*)\".*" "\\1" meta "${meta}")
file(STRINGS "${SRC}/man/httraqt.1" man LIMIT_COUNT 1)
string(REGEX REPLACE ".*\"HTTraQt ([^\"]*)\".*" "\\1" man "${man}")
foreach(pair "debian/changelog:${deb}" "metainfo:${meta}" "man page:${man}")
    string(REGEX REPLACE "^(.*):([^:]*)$" "\\2" v "${pair}")
    if(NOT v STREQUAL VERSION)
        list(APPEND bad "${pair}")
    endif()
endforeach()
if(bad)
    message(FATAL_ERROR "version ${VERSION} does not match: ${bad}")
endif()
