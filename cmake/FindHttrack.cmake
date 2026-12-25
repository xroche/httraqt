# Defines Httrack::httrack. Set PKG_CONFIG_PATH to use a private libhttrack.
FIND_PACKAGE(PkgConfig QUIET)
IF(PKG_CONFIG_FOUND)
    PKG_CHECK_MODULES(HTTRACK QUIET IMPORTED_TARGET libhttrack)
ENDIF()

IF(HTTRACK_FOUND)
    ADD_LIBRARY(Httrack::httrack ALIAS PkgConfig::HTTRACK)
    # try_compile before CMake 3.29 cannot link an ALIAS target.
    SET(HTTRACK_CHECK_TARGET PkgConfig::HTTRACK)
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
    SET(HTTRACK_CHECK_TARGET Httrack::httrack)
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

# HTTraQt follows httrack master: refuse an older engine here rather than with compile errors.
INCLUDE(CheckCXXSourceCompiles)
INCLUDE(CMakePushCheckState)
UNSET(HTTRAQT_ENGINE_RECENT CACHE)
CMAKE_PUSH_CHECK_STATE(RESET)
SET(CMAKE_REQUIRED_INCLUDES ${HTTRACK_INCLUDES_DIR})
SET(CMAKE_REQUIRED_LIBRARIES ${HTTRACK_CHECK_TARGET})
CHECK_CXX_SOURCE_COMPILES("
#include <httrack-library.h>
#include <htsdefines.h>
#ifndef HTTRACK_VERSION_NUMBER
#error no HTTRACK_VERSION_NUMBER
#endif
int main() {
    int argc = 0;
    char **argv = hts_winprofile_argv(\"\", 0, &argc);
    hts_winprofile_argv_free(argv);
    char **dropped = 0;
    argv = hts_winprofile_argv_dropped(\"\", 0, &argc, &dropped);
    hts_winprofile_argv_free(argv);
    hts_winprofile_argv_free(dropped);
    const char *words[1] = {\"x\"};
    hts_boolean marks[1];
    hts_challenge c; c.bundle = 0; c.login = 0; c.hits_login = HTS_FALSE; c.target = 0; c.bundle_url = 0; (void) c;
    hts_bundle_args a; a.login = 0; a.name = 0; a.flags = HTS_PASTE_MERGE | HTS_PASTE_KEEP_EMPTY;
    hts_paste_result r; r.note[0] = 0;
    t_hts_htmlcheck_challenge f = 0; (void) f;
    int wizard[] = {HTS_WIZARD_IGNORE_LINK, HTS_WIZARD_IGNORE_DIR, HTS_WIZARD_IGNORE_HOST, HTS_WIZARD_GET_PAGE,
                    HTS_WIZARD_MIRROR_LINK, HTS_WIZARD_MIRROR_HOST, HTS_WIZARD_SCOPE_EXCLUDE, HTS_WIZARD_SCOPE_INCLUDE}; (void) wizard;
    unsigned int done = 0;
    return hts_words_dangerous(1, words, marks) && hts_bundle_write(&a, &r) && hts_reload_bundles(0) == HTS_LIVE_OK && hts_reload_status(0, &done, 0, 0) ? 0 : 1;
}
" HTTRAQT_ENGINE_RECENT)
CMAKE_POP_CHECK_STATE()
IF(NOT HTTRAQT_ENGINE_RECENT)
    MESSAGE(FATAL_ERROR "This libhttrack (${HTTRACK_INCLUDES_DIR}) is too old: HTTraQt needs httrack master "
        "(no release has these calls yet). Build it from https://github.com/xroche/httrack and set PKG_CONFIG_PATH, "
        "or delete CMakeCache.txt if this build folder found an older libhttrack before.")
ENDIF()
