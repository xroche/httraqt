# FindHttrack.cmake aliases an imported target, which needs 3.18.
CMAKE_MINIMUM_REQUIRED(VERSION 3.18)
PROJECT(httraqt)

# Qt versions to set: 4, 5, 6
SET(USE_QT_VERSION 6)

MESSAGE(STATUS "Using of Qt version for compiling: ${USE_QT_VERSION}")


OPTION (USE_DEBUGGER "Include in binary file debug information" OFF)
# SET(USE_DEBUGGER false)

#enable or disable profiling info
# SET(USE_PROFILER false)

OPTION (USE_PROFILER "Include in binary file profiling information" OFF)



IF(USE_DEBUGGER)
  SET(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} ${CMAKE_CXX_FLAGS_DEBUG} -Wall")
ELSE()
  SET(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} ${CMAKE_CXX_FLAGS_RELEASE} -Wall")
ENDIF()

SET(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -DQT_NO_DEPRECATED_WARNINGS -Werror=return-type")

# INCLUDE(CPack)
INCLUDE(CheckIncludeFile)
INCLUDE(CheckIncludeFileCXX)
INCLUDE(TestCXXAcceptsFlag)
INCLUDE(CheckCXXCompilerFlag)
INCLUDE(FindPkgConfig)

# SET(TARGET_NAME httraqt )

SET(CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")

SET(CURRENT_BUILD_DIR ${CMAKE_CURRENT_BINARY_DIR})

INCLUDE(OutOfSourceBuild) # Disallow in-source builds
INCLUDE(GenerateDEF) # Convenience macro for linking Win32 DLLs using MSVC
INCLUDE(Dependencies)
# INCLUDE(HTTRAQTWordSize) # Detect 32/64 bit platform
# INCLUDE(HTTRAQTCompiler) # Detect problematic compilers

# Set the HTTraQt version
#cat README | grep -E  '^[0-9]+\.[0-9]+\.[0-9]+' | head -n 1
EXECUTE_PROCESS (
   COMMAND cat README
   COMMAND grep -E  "^[0-9]+\\.[0-9]+\\.[0-9]+"
   COMMAND head -n 1
   WORKING_DIRECTORY ${PROJECT_SOURCE_DIR}
   RESULT_VARIABLE HTTQTVERSION
   OUTPUT_VARIABLE DESCRIBE_STRING
   OUTPUT_STRIP_TRAILING_WHITESPACE)



IF(NOT DESCRIBE_STRING)
        SET(DESCRIBE_STRING "no valid git tag for ${PROJECT_NAME} found")
ELSE()
        STRING(REGEX MATCH "([0-9]+\\.[0-9]+\\.[0-9]+)" HTTRAQT_VERSION "${DESCRIBE_STRING}" )
        IF (NOT HTTRAQT_VERSION)
                SET(DESCRIBE_STRING "no valid git tag ${PROJECT_NAME}-x.x.x found")
        ENDIF()
ENDIF()


SET(APP_RESOURCES  "${PROJECT_SOURCE_DIR}/sources/httraqt.qrc")


MESSAGE("-- Version info: ${HTTRAQT_VERSION}") 
SET(VERSION ${HTTRAQT_VERSION})

# STRING(TIMESTAMP) honors SOURCE_DATE_EPOCH and ignores the locale.
STRING(TIMESTAMP BUILD_DATE "%d %b %Y" UTC)

MESSAGE("-- Version build date: ${BUILD_DATE}")

configure_file (
  "${PROJECT_SOURCE_DIR}/sources/version.h.in"
  "${CMAKE_CURRENT_BINARY_DIR}/version.h" )

# 
SET(HTTRAQT_PACKAGE httraqt)
# SET(HTTRAQT_VERSION ${HTTRAQT_MAJOR_VERSION}.${HTTRAQT_MINOR_VERSION}.${HTTRAQT_RELEASE_VERSION}.${HTTRAQT_BUILD_VERSION})
SET(HTTRAQT_HOST ${CMAKE_SYSTEM} ${CMAKE_SYSTEM_PROCESSOR})
SET(HTTRAQT_COPYRIGHT "Copyright (c) 2012-2023, Eduard Kalinowski. All Rights Reserved.")
SET(HTTRAQT_INSTALL_PREFIX ${CMAKE_INSTALL_PREFIX})

IF(${USE_QT_VERSION} MATCHES "4" OR ${USE_QT_VERSION} MATCHES "5")
    SET(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -std=c++11 -fno-exceptions -fno-rtti")
ENDIF()

IF(${USE_QT_VERSION} MATCHES "6")
    SET(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -std=c++17 -fno-exceptions -fno-rtti")
ENDIF()

# options for gprof 
IF(USE_PROFILER)
  SET(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -pg")
  SET(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -pg")
  SET(CMAKE_SHARED_LINKER_FLAGS "${CMAKE_SHARED_LINKER_FLAGS} -pg")
  # after execution of program: gprof ./build/ponyprog
  # and get the information from gprof.txt file
  MESSAGE(STATUS "Compile with profiling information")
ELSE()
  MESSAGE(STATUS "Compile without profiling information")
ENDIF()

MESSAGE(STATUS "CMAKE_CXX_FLAGS: ${CMAKE_CXX_FLAGS}")

# Setup high-level build options
IF(WIN32 AND MSVC)
    SET(HTTRAQT_ENABLE_SYMBOL_VISIBILITY_DEFAULT ON)
ELSE()
    SET(HTTRAQT_ENABLE_SYMBOL_VISIBILITY_DEFAULT OFF)
ENDIF()


IF(${USE_QT_VERSION} MATCHES "4")
    FIND_PACKAGE(Qt4 REQUIRED)

    INCLUDE(FindQt4)
    IF(NOT QT4_FOUND)
        MESSAGE(FATAL_ERROR "Qt4 could not be found. "
        "If it's INSTALLed in a non-standard location, specify the path to qmake in QT_QMAKE_EXECUTABLE. "
        "You can do it in interactive mode (ccmake instead of cmake) or using -DVAR=VAL syntax.")
    ENDIF()
ENDIF()

IF(${USE_QT_VERSION} MATCHES "5")
    FIND_PACKAGE (Qt5 REQUIRED COMPONENTS Widgets)
    FIND_PACKAGE (Qt5 REQUIRED COMPONENTS Multimedia)

    IF(NOT Qt5Widgets_FOUND)
        MESSAGE(FATAL_ERROR "Qt5 could not be found. "
        "If it's INSTALLed in a non-standard location, specify the path to qmake in QT_QMAKE_EXECUTABLE. "
        "You can do it in interactive mode (ccmake instead of cmake) or using -DVAR=VAL syntax.")
    ENDIF()
ENDIF()

IF(${USE_QT_VERSION} MATCHES "6")
    FIND_PACKAGE (Qt6 REQUIRED COMPONENTS Widgets Network)

    IF(NOT Qt6Widgets_FOUND)
        MESSAGE(FATAL_ERROR "Qt6 could not be found. "
        "If it's INSTALLed in a non-standard location, specify the path to qmake in QT_QMAKE_EXECUTABLE. "
        "You can do it in interactive mode (ccmake instead of cmake) or using -DVAR=VAL syntax.")
    ENDIF()
ENDIF()

INCLUDE(FindHttrack)

# Does this libhttrack have the login bundle calls?
INCLUDE(CheckCXXSourceCompiles)
# The probe result is cached, so a new libhttrack must run it again.
UNSET(HTTRAQT_HAVE_BUNDLES CACHE)
SET(CMAKE_REQUIRED_INCLUDES ${HTTRACK_INCLUDES_DIR})
SET(CMAKE_REQUIRED_LIBRARIES Httrack::httrack)
CHECK_CXX_SOURCE_COMPILES("
#include <httrack-library.h>
int main() { hts_paste_result r; return hts_bundle_from_paste_hosts_checked(0, 0, 0, 0, 0, HTS_PASTE_KEEP_EMPTY, &r) ? 0 : 1; }
" HTTRAQT_HAVE_BUNDLES)
UNSET(CMAKE_REQUIRED_INCLUDES)
UNSET(CMAKE_REQUIRED_LIBRARIES)

OPTION(HTTRAQT_LOGIN_BROWSER "Add the Log in with a browser button, which needs Qt WebEngine." ON)
SET(HTTRAQT_LOGIN_BROWSER_BUILT OFF)

IF(NOT HTTRAQT_LOGIN_BROWSER)
    MESSAGE(STATUS "Browser login: off, HTTRAQT_LOGIN_BROWSER is OFF")
ELSE()
    IF(NOT HTTRAQT_HAVE_BUNDLES)
        MESSAGE(STATUS "Browser login: off, this libhttrack has no login bundle calls")
    ELSE()
        FIND_PACKAGE(Qt6 QUIET COMPONENTS WebEngineWidgets)

        IF(Qt6WebEngineWidgets_FOUND)
            SET(HTTRAQT_LOGIN_BROWSER_BUILT ON)
            MESSAGE(STATUS "Browser login: on")
        ELSE()
            MESSAGE(STATUS "Browser login: off, Qt WebEngine not found")
        ENDIF()
    ENDIF()
ENDIF()

# Escaped, because the path becomes a C string.
STRING(REPLACE "\\" "\\\\" HTTRAQT_HTMLDIR_C "${HTTRACK_HTMLDIR}")
STRING(REPLACE "\"" "\\\"" HTTRAQT_HTMLDIR_C "${HTTRAQT_HTMLDIR_C}")
ADD_COMPILE_DEFINITIONS(HTTRAQT_ENGINE_HTMLDIR="${HTTRAQT_HTMLDIR_C}")
STRING(REPLACE "\\" "\\\\" HTTRAQT_LANGDIR_C "${HTTRACK_LANGDIR}")
STRING(REPLACE "\"" "\\\"" HTTRAQT_LANGDIR_C "${HTTRAQT_LANGDIR_C}")
ADD_COMPILE_DEFINITIONS(HTTRAQT_ENGINE_LANGDIR="${HTTRAQT_LANGDIR_C}")

IF(HTTRAQT_HAVE_BUNDLES)
    ADD_DEFINITIONS(-DHTTRAQT_HAVE_BUNDLES)
ENDIF()

IF(HTTRAQT_LOGIN_BROWSER_BUILT)
    ADD_DEFINITIONS(-DHTTRAQT_LOGIN_BROWSER_BUILT)

    # Does this libhttrack have the challenge hook, the bundle login line and the challenge target, for a re-login?
    UNSET(HTTRAQT_HAVE_RELOGIN CACHE)
    SET(CMAKE_REQUIRED_INCLUDES ${HTTRACK_INCLUDES_DIR})
    SET(CMAKE_REQUIRED_LIBRARIES Httrack::httrack)
    CHECK_CXX_SOURCE_COMPILES("
#include <httrack-library.h>
#include <htsdefines.h>
int main() {
    hts_challenge c; c.bundle = 0; c.login = 0; c.hits_login = HTS_FALSE; c.target = 0; c.bundle_url = 0;
    hts_bundle_args a; a.login = 0; a.name = 0; a.flags = HTS_PASTE_MERGE;
    hts_paste_result r; r.note[0] = 0;
    t_hts_htmlcheck_challenge f = 0; (void) f;
    unsigned int done = 0;
    return hts_bundle_write(&a, &r) && hts_reload_bundles(0) == HTS_LIVE_OK && hts_reload_status(0, &done, 0, 0) ? 0 : 1;
}
" HTTRAQT_HAVE_RELOGIN)
    UNSET(CMAKE_REQUIRED_INCLUDES)
    UNSET(CMAKE_REQUIRED_LIBRARIES)

    IF(HTTRAQT_HAVE_RELOGIN)
        ADD_DEFINITIONS(-DHTTRAQT_HAVE_RELOGIN)
        MESSAGE(STATUS "Re-login mid-crawl: on")
    ELSE()
        MESSAGE(STATUS "Re-login mid-crawl: off, this libhttrack is older than the challenge target")
    ENDIF()
ENDIF()

SET( HTTRACK_INCLUDES_DIR "" )

SET(HTTRAQT_CPACK_PACKAGE_SHLIBDEPS ON)

IF(${USE_QT_VERSION} MATCHES "4")
    INCLUDE_DIRECTORIES(${QT_INCLUDES})
    MESSAGE(STATUS "QT_INCLUDES ${QT_INCLUDES}")
#     LINK_DIRECTORIES(${QT_LIBRARY_DIR})
    MESSAGE(STATUS "QT_LIBRARY_DIR ${QT_LIBRARY_DIR}")
ENDIF()

IF(${USE_QT_VERSION} MATCHES "5")
    INCLUDE_DIRECTORIES(${Qt5Widgets_INCLUDE_DIRS}, ${Qt5Multimedia_INCLUDE_DIRS})
    MESSAGE(STATUS "QT_INCLUDES  ${Qt5Widgets_INCLUDE_DIRS}, ${Qt5Multimedia_INCLUDE_DIRS}")
ENDIF()

IF(${USE_QT_VERSION} MATCHES "6")
    INCLUDE_DIRECTORIES(${Qt6Widgets_INCLUDE_DIRS})
    MESSAGE(STATUS "QT_INCLUDES  ${Qt6Widgets_INCLUDE_DIRS}")
ENDIF()

SET ( OBJECTS_DIR temp )
SET ( MOC_DIR temp )
SET ( UI_HEADERS_DIR temp )
SET ( UI_SOURCES_DIR temp )

  
ADD_SUBDIRECTORY(sources/main)
ADD_SUBDIRECTORY(sources/options)
#ADD_SUBDIRECTORY(sources/icons)


INCLUDE_DIRECTORIES( ${HTTRACK_INCLUDES_DIR}  ${CMAKE_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/sources/options/includes ${CMAKE_CURRENT_SOURCE_DIR}/sources/main/includes )

IF(${USE_QT_VERSION} MATCHES "4")
    #QT4_WRAP_CPP(APP_HEADERS_MOC ${HTTRACK_HEADERS} ${MAIN_HEADERS} ${OPT_HEADERS} )
    QT4_WRAP_CPP(APP_HEADERS_MOC ${MAIN_HEADERS} ${OPT_HEADERS} )
    QT4_WRAP_UI(APP_FORMS_HEADERS ${MAIN_FORMS} ${OPT_FORMS})
    QT4_ADD_RESOURCES(APP_RESOURCES_RCC ${APP_RESOURCES})
ENDIF()

IF(${USE_QT_VERSION} MATCHES "5")
    #QT5_WRAP_CPP(APP_HEADERS_MOC ${HTTRACK_HEADERS} ${MAIN_HEADERS} ${OPT_HEADERS} )
    QT5_WRAP_CPP(APP_HEADERS_MOC ${MAIN_HEADERS} ${OPT_HEADERS} )
    QT5_WRAP_UI(APP_FORMS_HEADERS ${MAIN_FORMS} ${OPT_FORMS})
    QT5_ADD_RESOURCES(APP_RESOURCES_RCC ${APP_RESOURCES})
ENDIF()

IF(${USE_QT_VERSION} MATCHES "6")
    #QT5_WRAP_CPP(APP_HEADERS_MOC ${HTTRACK_HEADERS} ${MAIN_HEADERS} ${OPT_HEADERS} )
    QT6_WRAP_CPP(APP_HEADERS_MOC ${MAIN_HEADERS} ${OPT_HEADERS} )
    QT6_WRAP_UI(APP_FORMS_HEADERS ${MAIN_FORMS} ${OPT_FORMS})
    QT6_ADD_RESOURCES(APP_RESOURCES_RCC ${APP_RESOURCES})
ENDIF()

INCLUDE_DIRECTORIES( ${HTTRACK_INCLUDES_DIR} ${CMAKE_SOURCE_DIR} ${CMAKE_CURRENT_BINARY_DIR})

SOURCE_GROUP( "Generated Files" FILES
    ${MOC_FILES_CPP}
    ${APP_FORMS_HEADERS}
    ${APP_RESOURCES_RCC}
)

IF(NOT ${USE_DEBUGGER})
    ADD_DEFINITIONS(${QT_DEFINITIONS} -DQT_NO_DEBUG_OUTPUT -DQT_USE_FAST_CONCATENATION -DQT_USE_FAST_OPERATOR_PLUS)
    #ADD_DEFINITIONS(${QT_DEFINITIONS} -DQT_NO_DEBUG_OUTPUT)
ENDIF()

IF(${USE_QT_VERSION} MATCHES "4")
    INCLUDE(${QT_USE_FILE})
    ADD_DEFINITIONS(${QT_DEFINITIONS} -DQT_PROJECT -DNO_QT3SUPPORT -DDISABLE_QT3SUPPORT)
ENDIF()

IF(${USE_QT_VERSION} MATCHES "5")
    ADD_DEFINITIONS( ${Qt5Widgets_DEFINITIONS})
ENDIF()

IF(${USE_QT_VERSION} MATCHES "6")
    ADD_DEFINITIONS( ${Qt6Widgets_DEFINITIONS})
ENDIF()

IF(HTTRAQT_LOGIN_BROWSER_BUILT)
    LIST(APPEND MAIN_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/sources/main/browserlogin.cpp)
    QT6_WRAP_CPP(BROWSERLOGIN_MOC ${CMAKE_CURRENT_SOURCE_DIR}/sources/main/includes/browserlogin.h)
    LIST(APPEND APP_HEADERS_MOC ${BROWSERLOGIN_MOC})
ENDIF()

ADD_EXECUTABLE(${CMAKE_PROJECT_NAME}
    ${APP_SOURCES} 
    ${MAIN_SOURCES}
    ${OPT_SOURCES}
    ${APP_HEADERS_MOC} 
    ${APP_FORMS_HEADERS} 
    ${APP_RESOURCES_RCC}
)

IF(APPLE)
    # HTTraQt.app carries lang/ and the engine help in Contents/Resources, where resourceRoots() and helpRoots() look first.
    SET(ICONSET "${CMAKE_CURRENT_BINARY_DIR}/HTTraQt.iconset")
    SET(ICNS "${CMAKE_CURRENT_BINARY_DIR}/HTTraQt.icns")
    SET(PNG32 "${PROJECT_SOURCE_DIR}/icons/hicolor/32x32/apps/httraqt.png")
    SET(PNG64 "${PROJECT_SOURCE_DIR}/icons/hicolor/64x64/apps/httraqt.png")
    ADD_CUSTOM_COMMAND(OUTPUT "${ICNS}"
        COMMAND ${CMAKE_COMMAND} -E make_directory "${ICONSET}"
        COMMAND ${CMAKE_COMMAND} -E copy "${PNG32}" "${ICONSET}/icon_16x16@2x.png"
        COMMAND ${CMAKE_COMMAND} -E copy "${PNG32}" "${ICONSET}/icon_32x32.png"
        COMMAND ${CMAKE_COMMAND} -E copy "${PNG64}" "${ICONSET}/icon_32x32@2x.png"
        COMMAND iconutil -c icns -o "${ICNS}" "${ICONSET}"
        DEPENDS "${PNG32}" "${PNG64}")
    TARGET_SOURCES(${CMAKE_PROJECT_NAME} PRIVATE "${ICNS}")
    SET_SOURCE_FILES_PROPERTIES("${ICNS}" PROPERTIES MACOSX_PACKAGE_LOCATION Resources)

    SET_TARGET_PROPERTIES(${CMAKE_PROJECT_NAME} PROPERTIES
        MACOSX_BUNDLE TRUE
        OUTPUT_NAME HTTraQt
        MACOSX_BUNDLE_INFO_PLIST "${PROJECT_SOURCE_DIR}/distribution/macos/Info.plist.in"
        MACOSX_BUNDLE_GUI_IDENTIFIER com.httrack.httraqt
        MACOSX_BUNDLE_ICON_FILE HTTraQt.icns
        MACOSX_BUNDLE_SHORT_VERSION_STRING "${HTTRAQT_VERSION}"
        MACOSX_BUNDLE_BUNDLE_VERSION "${HTTRAQT_VERSION}")

    ADD_CUSTOM_COMMAND(TARGET ${CMAKE_PROJECT_NAME} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory "${PROJECT_SOURCE_DIR}/lang" "$<TARGET_BUNDLE_CONTENT_DIR:${CMAKE_PROJECT_NAME}>/Resources/lang")
    # Help opens from the engine's pages, so the app carries a copy of them.
    IF(EXISTS "${HTTRACK_HTMLDIR}/index.html")
        ADD_CUSTOM_COMMAND(TARGET ${CMAKE_PROJECT_NAME} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_directory "${HTTRACK_HTMLDIR}" "$<TARGET_BUNDLE_CONTENT_DIR:${CMAKE_PROJECT_NAME}>/Resources/help")
    ELSE()
        MESSAGE(WARNING "No engine help pages in ${HTTRACK_HTMLDIR}: the app opens help on www.httrack.com")
    ENDIF()
    IF(EXISTS "${HTTRACK_LANGDIR}/English.txt")
        ADD_CUSTOM_COMMAND(TARGET ${CMAKE_PROJECT_NAME} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_directory "${HTTRACK_LANGDIR}" "$<TARGET_BUNDLE_CONTENT_DIR:${CMAKE_PROJECT_NAME}>/Resources/engine-lang")
    ELSE()
        MESSAGE(WARNING "No engine catalogs in ${HTTRACK_LANGDIR}: the app uses its own lang/ files")
    ENDIF()
ENDIF()


IF(${USE_QT_VERSION} MATCHES "4")
    TARGET_LINK_LIBRARIES(${CMAKE_PROJECT_NAME} ${QT_LIBRARIES} Httrack::httrack)
ENDIF()

IF(${USE_QT_VERSION} MATCHES "5")
    TARGET_LINK_LIBRARIES(${CMAKE_PROJECT_NAME} ${Qt5Widgets_LIBRARIES} Httrack::httrack)
ENDIF()

IF(${USE_QT_VERSION} MATCHES "6")
    TARGET_LINK_LIBRARIES(${CMAKE_PROJECT_NAME} ${Qt6Widgets_LIBRARIES} Qt6::Network Httrack::httrack)

    IF(HTTRAQT_LOGIN_BROWSER_BUILT)
        TARGET_LINK_LIBRARIES(${CMAKE_PROJECT_NAME} Qt6::WebEngineWidgets)
    ENDIF()

    ENABLE_TESTING()
    ADD_EXECUTABLE(cmdquote_test tests/cmdquote_test.cpp)
    TARGET_LINK_LIBRARIES(cmdquote_test Qt6::Core Httrack::httrack)
    ADD_TEST(NAME cmdquote COMMAND cmdquote_test)
    SET_TESTS_PROPERTIES(cmdquote PROPERTIES SKIP_RETURN_CODE 77)

    ADD_EXECUTABLE(profile_test tests/profile_test.cpp ${CMAKE_CURRENT_SOURCE_DIR}/sources/main/options.cpp ${CMAKE_CURRENT_SOURCE_DIR}/sources/main/wini.cpp ${CMAKE_CURRENT_SOURCE_DIR}/sources/main/acceptrows.cpp ${CMAKE_CURRENT_SOURCE_DIR}/sources/main/proxyfield.cpp)
    TARGET_LINK_LIBRARIES(profile_test Qt6::Widgets Httrack::httrack)
    ADD_TEST(NAME profile COMMAND profile_test)

    # httraqt.h includes the generated ui_mainForm.h.
    ADD_EXECUTABLE(translator_test tests/translator_test.cpp ${CMAKE_CURRENT_SOURCE_DIR}/sources/main/translator.cpp ${CMAKE_CURRENT_SOURCE_DIR}/sources/main/catalogs.cpp ${APP_FORMS_HEADERS})
    TARGET_LINK_LIBRARIES(translator_test Qt6::Widgets Httrack::httrack)
    ADD_TEST(NAME translator COMMAND translator_test)

    ADD_EXECUTABLE(limitfield_test tests/limitfield_test.cpp ${CMAKE_CURRENT_SOURCE_DIR}/sources/options/limitfield.cpp)
    TARGET_LINK_LIBRARIES(limitfield_test Qt6::Widgets Httrack::httrack)
    ADD_TEST(NAME limitfield COMMAND limitfield_test)

    ADD_EXECUTABLE(acceptrows_test tests/acceptrows_test.cpp ${CMAKE_CURRENT_SOURCE_DIR}/sources/main/acceptrows.cpp)
    TARGET_LINK_LIBRARIES(acceptrows_test Qt6::Core Httrack::httrack)
    ADD_TEST(NAME acceptrows COMMAND acceptrows_test)

    QT6_WRAP_CPP(ACCEPTDIALOG_MOC ${CMAKE_CURRENT_SOURCE_DIR}/sources/options/includes/AcceptDialog.h)
    ADD_EXECUTABLE(acceptdialog_test tests/acceptdialog_test.cpp ${CMAKE_CURRENT_SOURCE_DIR}/sources/options/AcceptDialog.cpp ${ACCEPTDIALOG_MOC}
        ${CMAKE_CURRENT_SOURCE_DIR}/sources/main/acceptrows.cpp ${CMAKE_CURRENT_SOURCE_DIR}/sources/main/translator.cpp ${CMAKE_CURRENT_SOURCE_DIR}/sources/main/catalogs.cpp ${APP_FORMS_HEADERS})
    TARGET_LINK_LIBRARIES(acceptdialog_test Qt6::Widgets Httrack::httrack)
    ADD_TEST(NAME acceptdialog COMMAND acceptdialog_test)
    SET_TESTS_PROPERTIES(acceptdialog PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)

    ADD_EXECUTABLE(transferrow_test tests/transferrow_test.cpp ${CMAKE_CURRENT_SOURCE_DIR}/sources/main/transferrow.cpp ${CMAKE_CURRENT_SOURCE_DIR}/sources/main/translator.cpp ${CMAKE_CURRENT_SOURCE_DIR}/sources/main/catalogs.cpp ${APP_FORMS_HEADERS})
    TARGET_LINK_LIBRARIES(transferrow_test Qt6::Widgets Httrack::httrack)
    ADD_TEST(NAME transferrow COMMAND transferrow_test)

    ADD_EXECUTABLE(stoprequest_test tests/stoprequest_test.cpp ${CMAKE_CURRENT_SOURCE_DIR}/sources/main/stoprequest.cpp)
    TARGET_LINK_LIBRARIES(stoprequest_test Httrack::httrack)
    ADD_TEST(NAME stoprequest COMMAND stoprequest_test)
    SET_TESTS_PROPERTIES(stoprequest PROPERTIES SKIP_RETURN_CODE 77)
    SET_TESTS_PROPERTIES(limitfield PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)

    ADD_EXECUTABLE(cookiesjar_test tests/cookiesjar_test.cpp ${CMAKE_CURRENT_SOURCE_DIR}/sources/main/cookiesjar.cpp)
    TARGET_LINK_LIBRARIES(cookiesjar_test Qt6::Core)
    ADD_TEST(NAME cookiesjar COMMAND cookiesjar_test)

    ADD_EXECUTABLE(proxyfield_test tests/proxyfield_test.cpp ${CMAKE_CURRENT_SOURCE_DIR}/sources/main/proxyfield.cpp)
    TARGET_LINK_LIBRARIES(proxyfield_test Qt6::Core)
    ADD_TEST(NAME proxyfield COMMAND proxyfield_test)

    ADD_EXECUTABLE(mirrorend_test tests/mirrorend_test.cpp ${CMAKE_CURRENT_SOURCE_DIR}/sources/main/mirrorend.cpp)
    TARGET_LINK_LIBRARIES(mirrorend_test Qt6::Core Httrack::httrack)
    ADD_TEST(NAME mirrorend COMMAND mirrorend_test)

    ADD_EXECUTABLE(enginelog_test tests/enginelog_test.cpp ${CMAKE_CURRENT_SOURCE_DIR}/sources/main/enginelog.cpp)
    TARGET_LINK_LIBRARIES(enginelog_test Qt6::Core Httrack::httrack)
    ADD_TEST(NAME enginelog COMMAND enginelog_test)

    ADD_EXECUTABLE(resourcedirs_test tests/resourcedirs_test.cpp ${CMAKE_CURRENT_SOURCE_DIR}/sources/main/resourcedirs.cpp)
    TARGET_LINK_LIBRARIES(resourcedirs_test Qt6::Core)
    ADD_TEST(NAME resourcedirs COMMAND resourcedirs_test)

    ADD_EXECUTABLE(loginbundle_test tests/loginbundle_test.cpp ${CMAKE_CURRENT_SOURCE_DIR}/sources/main/loginbundle.cpp)
    TARGET_LINK_LIBRARIES(loginbundle_test Qt6::Network Httrack::httrack)
    ADD_TEST(NAME loginbundle COMMAND loginbundle_test)

    ADD_EXECUTABLE(relogin_test tests/relogin_test.cpp ${CMAKE_CURRENT_SOURCE_DIR}/sources/main/relogin.cpp)
    TARGET_LINK_LIBRARIES(relogin_test Qt6::Core)
    ADD_TEST(NAME relogin COMMAND relogin_test)

    IF(HTTRAQT_LOGIN_BROWSER_BUILT)
        ADD_EXECUTABLE(loginbrowser_test tests/loginbrowser_test.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/sources/main/browserlogin.cpp ${BROWSERLOGIN_MOC}
            ${CMAKE_CURRENT_SOURCE_DIR}/sources/main/loginbundle.cpp)
        TARGET_LINK_LIBRARIES(loginbrowser_test Qt6::WebEngineWidgets Httrack::httrack)
        ADD_TEST(NAME loginbrowser COMMAND loginbrowser_test)

        IF(NOT APPLE)
            SET_TESTS_PROPERTIES(loginbrowser PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)
        ENDIF()
    ENDIF()

    ADD_TEST(NAME asprintf_result COMMAND ${CMAKE_COMMAND} -DSRC=${CMAKE_CURRENT_SOURCE_DIR} -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/asprintf_result.cmake)

    OPTION(HTTRAQT_SCREENSHOTS "Build httraqt-shots, which captures the documentation screenshots." OFF)
    IF(HTTRAQT_SCREENSHOTS)
        SET(SHOTS_SOURCES ${MAIN_SOURCES})
        LIST(REMOVE_ITEM SHOTS_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/sources/main/main.cpp)
        ADD_EXECUTABLE(httraqt-shots EXCLUDE_FROM_ALL tools/screenshots/shoot.cpp ${SHOTS_SOURCES} ${OPT_SOURCES}
            ${APP_HEADERS_MOC} ${APP_FORMS_HEADERS} ${APP_RESOURCES_RCC})
        TARGET_LINK_LIBRARIES(httraqt-shots Qt6::Widgets Qt6::Network Httrack::httrack)

        IF(HTTRAQT_LOGIN_BROWSER_BUILT)
            TARGET_LINK_LIBRARIES(httraqt-shots Qt6::WebEngineWidgets)
        ENDIF()
    ENDIF()
ENDIF()

ADD_CUSTOM_TARGET (tags
    COMMAND  ctags -R -f tags ${CMAKE_SOURCE_DIR}/sources/main ${CMAKE_SOURCE_DIR}/sources/options
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
)
# MESSAGE("CMAKE_SOURCE_DIR main ${CMAKE_SOURCE_DIR}")
# MESSAGE("CMAKE_CURRENT_BINARY_DIR main ${CMAKE_CURRENT_BINARY_DIR}")
# INCLUDE_DIRECTORIES(${CMAKE_CURRENT_BINARY_DIR})


# Setup module enabled/disabled defaults ...
IF(WIN32)
    SET(HTTRAQT_BUILD_GLX_MODULE_DEFAULT OFF)
    SET(HTTRAQT_BUILD_OSX_MODULE_DEFAULT OFF)
    SET(HTTRAQT_BUILD_VIRTUAL_OFFSCREEN_MODULE_DEFAULT OFF)
ENDIF()

IF(UNIX AND NOT APPLE)
    SET(HTTRAQT_BUILD_GLX_MODULE_DEFAULT OFF)
    SET(HTTRAQT_BUILD_OSX_MODULE_DEFAULT OFF)
    SET(HTTRAQT_BUILD_VIRTUAL_OFFSCREEN_MODULE_DEFAULT OFF)
ENDIF()

IF(APPLE)
    SET(HTTRAQT_BUILD_GLX_MODULE_DEFAULT OFF)
    SET(HTTRAQT_BUILD_OSX_MODULE_DEFAULT ON)
    SET(HTTRAQT_BUILD_VIRTUAL_OFFSCREEN_MODULE_DEFAULT OFF)
ENDIF()


OPTION(HTTRAQT_ENABLE_SYMBOL_VISIBILITY "Minimize the number of symbols exported from shared libraries." ${HTTRAQT_ENABLE_SYMBOL_VISIBILITY_DEFAULT})
MARK_AS_ADVANCED(HTTRAQT_ENABLE_SYMBOL_VISIBILITY)

# OPTION(HTTRAQT_ENABLE_TESTING "Build the HTTraQt regression test suite." OFF)
# SET(BUILD_TESTING ${HTTRAQT_ENABLE_TESTING} CACHE INTERNAL "" FORCE)
# INCLUDE(CTest)
# MARK_AS_ADVANCED(DART_TESTING_TIMEOUT)
# IF(HTTRAQT_ENABLE_TESTING)
#     CMAKE_MINIMUM_REQUIRED(VERSION 2.6.1 FATAL_ERROR)
#     CONFIGURE_FILE(${CMAKE_CURRENT_SOURCE_DIR}/CTestCustom.cmake.in ${CMAKE_CURRENT_BINARY_DIR}/CTestCustom.cmake @ONLY)
# ENDIF(HTTRAQT_ENABLE_TESTING)

# Find required external packages
HTTRAQT_CHECK_REQUIRED_DEPENDENCY(HTTRAQT_HTTRACK_FOUND "libhttrack2" "http://www.httrack.com" "")
# HTTRAQT_CHECK_OPTIONAL_DEPENDENCY(HTTRAQT_BUILD_3DS_IO_MODULE HTTRAQT_3DS_FOUND "lib3ds")

# Capture system configuration
INCLUDE(SystemConfiguration)

# Win32 configuration
IF(WIN32)
    IF(NOT MSVC)
        SET(CMAKE_EXE_LINKER_FLAGS "-Wl,--enable-runtime-pseudo-reloc" CACHE STRING "" FORCE)
        SET(CMAKE_SHARED_LINKER_FLAGS "-Wl,--enable-runtime-pseudo-reloc -Wl,--export-all-symbols" CACHE STRING "" FORCE)
    ENDIF()
ENDIF()

# Setup output directories ...
SET(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${HTTRAQT_BINARY_DIR}/bin)

SET(HTTRAQT_LIBDIR lib) # Allows us to handle 64-bit libs if/when it becomes necessary.
IF(WIN32)
    SET(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${HTTRAQT_BINARY_DIR}/bin)
ELSE()
    SET(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${HTTRAQT_BINARY_DIR}/${HTTRAQT_LIBDIR})
ENDIF()

# Setup a macro for compiling resources ...
MACRO(HTTRAQT_COMPILE_RESOURCE OUTPUT INPUT RESOURCE_PATH)

    SET(INPUT_FILE "${CMAKE_CURRENT_SOURCE_DIR}/${INPUT}")
    SET(OUTPUT_FILE "${CMAKE_CURRENT_BINARY_DIR}/${INPUT}.cpp")
    GET_FILENAME_COMPONENT(OUTPUT_PATH ${OUTPUT_FILE} PATH)

    GET_TARGET_PROPERTY(HTTRAQT_RESOURCE_COMPILER httraqt-resource-compiler LOCATION)

    ADD_CUSTOM_COMMAND(
        DEPENDS httraqt-resource-compiler
        DEPENDS ${INPUT_FILE}
        COMMAND ${CMAKE_COMMAND} -E make_directory ${OUTPUT_PATH}
        COMMAND ${HTTRAQT_RESOURCE_COMPILER} --input ${INPUT_FILE} --path \"<path>${RESOURCE_PATH}</path>\" --output ${OUTPUT_FILE}
        OUTPUT ${OUTPUT_FILE}
        COMMENT "Compiling resource ${INPUT_FILE}"
        )

    LIST(APPEND ${OUTPUT} ${OUTPUT_FILE})

ENDMACRO(HTTRAQT_COMPILE_RESOURCE)

# Setup subdirectories ...
HTTRAQT_CONDITIONAL_BUILD(MSVC gendef)

OPTION(HTTRAQT_ENABLE_DISTRIBUTION "Enable distribution targets." ON)
HTTRAQT_CONDITIONAL_BUILD(HTTRAQT_ENABLE_DISTRIBUTION distribution)

# Hide some cruft ...
MARK_AS_ADVANCED(CMAKE_BACKWARDS_COMPATIBILITY)
MARK_AS_ADVANCED(CMAKE_EXECUTABLE_FORMAT)
MARK_AS_ADVANCED(CMAKE_LIBRARY_OUTPUT_DIRECTORY)
MARK_AS_ADVANCED(CMAKE_OSX_ARCHITECTURES)
MARK_AS_ADVANCED(CMAKE_OSX_DEPLOYMENT_TARGET)
MARK_AS_ADVANCED(CMAKE_OSX_SYSROOT)
MARK_AS_ADVANCED(CMAKE_RUNTIME_OUTPUT_DIRECTORY)
MARK_AS_ADVANCED(CMAKE_USE_CHRPATH)

