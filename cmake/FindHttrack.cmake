# Defines the target Httrack::httrack. Point PKG_CONFIG_PATH at a private libhttrack to build against it.
SET(HTTRAQT_HTTRACK_FOUND 0)

FIND_PACKAGE(PkgConfig QUIET)
IF(PKG_CONFIG_FOUND)
    PKG_CHECK_MODULES(HTTRACK QUIET IMPORTED_TARGET libhttrack)
ENDIF()

IF(HTTRACK_FOUND)
    ADD_LIBRARY(Httrack::httrack ALIAS PkgConfig::HTTRACK)
    SET(HTTRACK_INCLUDES_DIR "${HTTRACK_INCLUDEDIR}/httrack/")
ELSE()
    # Old libhttrack without a .pc file.
    FIND_PATH(HTTRACK_INCLUDES_DIR httrack-library.h
        PATHS /usr/include/httrack /usr/local/include/httrack)
    FIND_LIBRARY(HTTRACK_LIBRARY NAMES httrack libhttrack.lib
        PATHS /usr/local/lib /usr/lib)
    IF(NOT HTTRACK_INCLUDES_DIR OR NOT HTTRACK_LIBRARY)
        MESSAGE(FATAL_ERROR "libhttrack not found: install libhttrack-dev, or set PKG_CONFIG_PATH")
    ENDIF()
    SET(HTTRACK_INCLUDES_DIR "${HTTRACK_INCLUDES_DIR}/")
    ADD_LIBRARY(Httrack::httrack INTERFACE IMPORTED)
    SET_TARGET_PROPERTIES(Httrack::httrack PROPERTIES
        INTERFACE_INCLUDE_DIRECTORIES "${HTTRACK_INCLUDES_DIR}"
        INTERFACE_LINK_LIBRARIES "${HTTRACK_LIBRARY}")
ENDIF()

# httrack's CI greps this line to check which headers were used.
MESSAGE("httrack header directory found: " ${HTTRACK_INCLUDES_DIR})
SET(HTTRAQT_HTTRACK_FOUND 1)
