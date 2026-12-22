# Defines Httrack::httrack. Set PKG_CONFIG_PATH to use a private libhttrack.
FIND_PACKAGE(PkgConfig QUIET)
IF(PKG_CONFIG_FOUND)
    PKG_CHECK_MODULES(HTTRACK QUIET IMPORTED_TARGET libhttrack)
ENDIF()

IF(HTTRACK_FOUND)
    ADD_LIBRARY(Httrack::httrack ALIAS PkgConfig::HTTRACK)
    SET(HTTRACK_INCLUDES_DIR "${HTTRACK_INCLUDEDIR}/httrack/")
    PKG_GET_VARIABLE(HTTRACK_PC_HTMLDIR libhttrack htmldir)
    PKG_GET_VARIABLE(HTTRACK_PC_LANGDIR libhttrack langdir)
ELSE()
    # Fallback for a libhttrack without a .pc file. Headers and library come from one prefix.
    FIND_PATH(HTTRACK_INCLUDE_ROOT httrack/httrack-library.h
        PATHS /usr/include /usr/local/include)
    IF(HTTRACK_INCLUDE_ROOT)
        GET_FILENAME_COMPONENT(HTTRACK_PREFIX "${HTTRACK_INCLUDE_ROOT}" DIRECTORY)
        # MSVC names the import library libhttrack.lib.
        FIND_LIBRARY(HTTRACK_LIBRARY NAMES httrack libhttrack
            HINTS "${HTTRACK_PREFIX}/lib/${CMAKE_LIBRARY_ARCHITECTURE}" "${HTTRACK_PREFIX}/lib"
            NO_DEFAULT_PATH)
    ENDIF()
    IF(NOT HTTRACK_INCLUDE_ROOT OR NOT HTTRACK_LIBRARY)
        MESSAGE(FATAL_ERROR "libhttrack not found: install libhttrack-dev, or set PKG_CONFIG_PATH")
    ENDIF()
    SET(HTTRACK_INCLUDES_DIR "${HTTRACK_INCLUDE_ROOT}/httrack/")
    ADD_LIBRARY(Httrack::httrack INTERFACE IMPORTED)
    SET_TARGET_PROPERTIES(Httrack::httrack PROPERTIES
        INTERFACE_INCLUDE_DIRECTORIES "${HTTRACK_INCLUDES_DIR};${HTTRACK_INCLUDE_ROOT}"
        INTERFACE_LINK_LIBRARIES "${HTTRACK_LIBRARY}")
ENDIF()

# The engine's help pages. An older .pc file has no htmldir, so guess httrack's default.
SET(HTTRAQT_HTMLDIR "" CACHE PATH "Folder of the engine's help pages, if not the one libhttrack gives")
IF(HTTRAQT_HTMLDIR)
    SET(HTTRACK_HTMLDIR "${HTTRAQT_HTMLDIR}")
ELSEIF(HTTRACK_PC_HTMLDIR)
    SET(HTTRACK_HTMLDIR "${HTTRACK_PC_HTMLDIR}")
ELSE()
    SET(HTTRACK_HTMLDIR "${HTTRACK_PREFIX}/share/doc/httrack/html")
ENDIF()

# The engine's language catalogs, found the same way.
SET(HTTRAQT_LANGDIR "" CACHE PATH "Folder of the engine's language catalogs, if not the one libhttrack gives")
IF(HTTRAQT_LANGDIR)
    SET(HTTRACK_LANGDIR "${HTTRAQT_LANGDIR}")
ELSEIF(HTTRACK_PC_LANGDIR)
    SET(HTTRACK_LANGDIR "${HTTRACK_PC_LANGDIR}")
ELSE()
    SET(HTTRACK_LANGDIR "${HTTRACK_PREFIX}/share/httrack/lang")
ENDIF()

# httrack's CI greps this line to check which headers were used.
MESSAGE("httrack header directory found: " ${HTTRACK_INCLUDES_DIR})
SET(HTTRAQT_HTTRACK_FOUND 1)
