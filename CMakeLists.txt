# FindHttrack.cmake aliases an imported target, which needs 3.18.
CMAKE_MINIMUM_REQUIRED(VERSION 3.18)
PROJECT(httraqt VERSION 2.0.0)


IF(DEFINED USE_DEBUGGER OR DEFINED USE_PROFILER)
  MESSAGE(WARNING "USE_DEBUGGER and USE_PROFILER are ignored. For a debug build, pass -DCMAKE_BUILD_TYPE=Debug.")
ENDIF()

# A bare configure stays optimized. Distro tools pass their own type, such as None.
IF(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  SET(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
ENDIF()

# Qt 6 needs C++17.
SET(CMAKE_CXX_STANDARD 17)
SET(CMAKE_CXX_STANDARD_REQUIRED ON)
SET(CMAKE_CXX_EXTENSIONS OFF)

# QStringBuilder in every build type, so Debug also catches a dangling `auto` of a QString sum.
ADD_COMPILE_DEFINITIONS(QT_USE_QSTRINGBUILDER $<$<NOT:$<CONFIG:Debug>>:QT_NO_DEBUG_OUTPUT>)

IF(MSVC)
  # /Wall floods on the Qt headers. Drop CMake's /GR so /GR- turns RTTI off. Exceptions stay on for the MSVC STL.
  # _CRT_SECURE_NO_WARNINGS silences the strcpy_s advice, as libhttrack.vcxproj does.
  STRING(REGEX REPLACE "/GR( |$)" "" CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS}")
  SET(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} /W3 /GR- /D_CRT_SECURE_NO_WARNINGS")
ELSE()
  SET(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wall -Werror=return-type")
  ADD_COMPILE_OPTIONS(-fno-exceptions -fno-rtti)
ENDIF()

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
INCLUDE(Dependencies)
# INCLUDE(HTTRAQTWordSize) # Detect 32/64 bit platform
# INCLUDE(HTTRAQTCompiler) # Detect problematic compilers

SET(APP_RESOURCES  "${PROJECT_SOURCE_DIR}/sources/httraqt.qrc")


SET(HTTRAQT_VERSION ${PROJECT_VERSION})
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

MESSAGE(STATUS "Build type: ${CMAKE_BUILD_TYPE}, CMAKE_CXX_FLAGS: ${CMAKE_CXX_FLAGS}")

# Setup high-level build options
IF(WIN32 AND MSVC)
    SET(HTTRAQT_ENABLE_SYMBOL_VISIBILITY_DEFAULT ON)
ELSE()
    SET(HTTRAQT_ENABLE_SYMBOL_VISIBILITY_DEFAULT OFF)
ENDIF()


FIND_PACKAGE (Qt6 REQUIRED COMPONENTS Widgets Network Test)

IF(NOT Qt6Widgets_FOUND)
    MESSAGE(FATAL_ERROR "Qt6 could not be found. "
    "If it's INSTALLed in a non-standard location, specify the path to qmake in QT_QMAKE_EXECUTABLE. "
    "You can do it in interactive mode (ccmake instead of cmake) or using -DVAR=VAL syntax.")
ENDIF()

INCLUDE(FindHttrack)

OPTION(HTTRAQT_LOGIN_BROWSER "Add the Log in with a browser button, which needs Qt WebEngine." ON)
SET(HTTRAQT_LOGIN_BROWSER_BUILT OFF)

IF(NOT HTTRAQT_LOGIN_BROWSER)
    MESSAGE(STATUS "Browser login: off, HTTRAQT_LOGIN_BROWSER is OFF")
ELSE()
    FIND_PACKAGE(Qt6 QUIET COMPONENTS WebEngineWidgets)

    IF(Qt6WebEngineWidgets_FOUND)
        SET(HTTRAQT_LOGIN_BROWSER_BUILT ON)
        MESSAGE(STATUS "Browser login: on")
    ELSE()
        MESSAGE(STATUS "Browser login: off, Qt WebEngine not found")
    ENDIF()
ENDIF()

# Escaped, because the path becomes a C string.
STRING(REPLACE "\\" "\\\\" HTTRAQT_HTMLDIR_C "${HTTRACK_HTMLDIR}")
STRING(REPLACE "\"" "\\\"" HTTRAQT_HTMLDIR_C "${HTTRAQT_HTMLDIR_C}")
ADD_COMPILE_DEFINITIONS(HTTRAQT_ENGINE_HTMLDIR="${HTTRAQT_HTMLDIR_C}")
STRING(REPLACE "\\" "\\\\" HTTRAQT_LANGDIR_C "${HTTRACK_LANGDIR}")
STRING(REPLACE "\"" "\\\"" HTTRAQT_LANGDIR_C "${HTTRAQT_LANGDIR_C}")
ADD_COMPILE_DEFINITIONS(HTTRAQT_ENGINE_LANGDIR="${HTTRAQT_LANGDIR_C}")

IF(HTTRAQT_LOGIN_BROWSER_BUILT)
    ADD_DEFINITIONS(-DHTTRAQT_LOGIN_BROWSER_BUILT)
ENDIF()

SET( HTTRACK_INCLUDES_DIR "" )

SET(HTTRAQT_CPACK_PACKAGE_SHLIBDEPS ON)

INCLUDE_DIRECTORIES(${Qt6Widgets_INCLUDE_DIRS})
MESSAGE(STATUS "QT_INCLUDES  ${Qt6Widgets_INCLUDE_DIRS}")

SET ( OBJECTS_DIR temp )
SET ( MOC_DIR temp )
SET ( UI_HEADERS_DIR temp )
SET ( UI_SOURCES_DIR temp )

  
ADD_SUBDIRECTORY(sources/main)
ADD_SUBDIRECTORY(sources/options)
#ADD_SUBDIRECTORY(sources/icons)


INCLUDE_DIRECTORIES( ${HTTRACK_INCLUDES_DIR}  ${CMAKE_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/sources/options/includes ${CMAKE_CURRENT_SOURCE_DIR}/sources/main/includes )

SET(MAIN_DIR ${CMAKE_CURRENT_SOURCE_DIR}/sources/main)
SET(OPT_DIR ${CMAKE_CURRENT_SOURCE_DIR}/sources/options)
SET(CORE_HEADERS ${MAIN_HEADERS} ${OPT_HEADERS})
# Remove each header that HTTRAQT_OBJECTS below gets as MOC.
LIST(REMOVE_ITEM CORE_HEADERS ${OPT_DIR}/includes/AcceptDialog.h ${MAIN_DIR}/includes/TransferDialog.h
    ${MAIN_DIR}/includes/LogDialog.h ${MAIN_DIR}/includes/LinkDialog.h)
QT6_WRAP_CPP(APP_HEADERS_MOC ${CORE_HEADERS})
QT6_WRAP_UI(APP_FORMS_HEADERS ${MAIN_FORMS} ${OPT_FORMS})
QT6_ADD_RESOURCES(APP_RESOURCES_RCC ${APP_RESOURCES})

INCLUDE_DIRECTORIES( ${HTTRACK_INCLUDES_DIR} ${CMAKE_SOURCE_DIR} ${CMAKE_CURRENT_BINARY_DIR})

SOURCE_GROUP( "Generated Files" FILES
    ${MOC_FILES_CPP}
    ${APP_FORMS_HEADERS}
    ${APP_RESOURCES_RCC}
)

ADD_DEFINITIONS( ${Qt6Widgets_DEFINITIONS})

IF(WIN32)
    ADD_LIBRARY(keepawake STATIC sources/main/keepawake_win.cpp)
ELSEIF(APPLE)
    ADD_LIBRARY(keepawake STATIC sources/main/keepawake_mac.cpp)
    TARGET_LINK_LIBRARIES(keepawake PUBLIC "-framework IOKit" "-framework CoreFoundation")
ELSE()
    FIND_PACKAGE(Qt6 REQUIRED COMPONENTS DBus)
    ADD_LIBRARY(keepawake STATIC sources/main/keepawake_linux.cpp)
    TARGET_LINK_LIBRARIES(keepawake PUBLIC Qt6::DBus)
ENDIF()

# Each source compiles once, into an object library that links only what that source needs.
FUNCTION(HTTRAQT_OBJECTS NAME)
    CMAKE_PARSE_ARGUMENTS(ARG "" "" "SOURCES;MOC;LIBS" ${ARGN})
    SET(MOC_SOURCES "")
    IF(ARG_MOC)
        QT6_WRAP_CPP(MOC_SOURCES ${ARG_MOC})
    ENDIF()
    ADD_LIBRARY(${NAME} OBJECT ${ARG_SOURCES} ${MOC_SOURCES})
    TARGET_LINK_LIBRARIES(${NAME} PRIVATE ${ARG_LIBS})
    ADD_DEPENDENCIES(${NAME} httraqt_generated)
    SET(HTTRAQT_OBJECT_LIBS ${HTTRAQT_OBJECT_LIBS} ${NAME} PARENT_SCOPE)
    SET(HTTRAQT_SHARED_SOURCES ${HTTRAQT_SHARED_SOURCES} ${ARG_SOURCES} PARENT_SCOPE)
ENDFUNCTION()

# One name per line, in alphabetical order, so that parallel PRs do not conflict.
FOREACH(src
    cookiesjar
    enginepause
    projectfiles
    proxyfield
    qtcatalog
    relogin
    resourcedirs
    systemproxy
    usersettings
)
    HTTRAQT_OBJECTS(obj_${src} SOURCES ${MAIN_DIR}/${src}.cpp LIBS Qt6::Core)
ENDFOREACH()
FOREACH(src
    acceptrows
    addurls
    engineinfo
    enginelog
    mirrorend
    progresstext
    scanrules
    urllogin
)
    HTTRAQT_OBJECTS(obj_${src} SOURCES ${MAIN_DIR}/${src}.cpp LIBS Qt6::Core Httrack::httrack)
ENDFOREACH()
FOREACH(src
    liveedit
    transferrow
)
    HTTRAQT_OBJECTS(obj_${src} SOURCES ${MAIN_DIR}/${src}.cpp LIBS Qt6::Widgets Httrack::httrack)
ENDFOREACH()
FOREACH(src
    LinkDialog
    LogDialog
    TransferDialog
)
    HTTRAQT_OBJECTS(obj_${src} SOURCES ${MAIN_DIR}/${src}.cpp MOC ${MAIN_DIR}/includes/${src}.h LIBS Qt6::Widgets Httrack::httrack)
ENDFOREACH()
HTTRAQT_OBJECTS(obj_options SOURCES ${MAIN_DIR}/options.cpp ${MAIN_DIR}/wini.cpp LIBS Qt6::Widgets Httrack::httrack)
HTTRAQT_OBJECTS(obj_translator SOURCES ${MAIN_DIR}/translator.cpp ${MAIN_DIR}/catalogs.cpp LIBS Qt6::Widgets Httrack::httrack)
HTTRAQT_OBJECTS(obj_fitscreen SOURCES ${MAIN_DIR}/fitscreen.cpp LIBS Qt6::Widgets)
HTTRAQT_OBJECTS(obj_attention SOURCES ${MAIN_DIR}/attention.cpp LIBS Qt6::Widgets)
HTTRAQT_OBJECTS(obj_droppedurls SOURCES ${MAIN_DIR}/droppedurls.cpp LIBS Qt6::Gui)
HTTRAQT_OBJECTS(obj_stoprequest SOURCES ${MAIN_DIR}/stoprequest.cpp LIBS Httrack::httrack)
HTTRAQT_OBJECTS(obj_loginbundle SOURCES ${MAIN_DIR}/loginbundle.cpp LIBS Qt6::Network Httrack::httrack)
HTTRAQT_OBJECTS(obj_limitfield SOURCES ${OPT_DIR}/limitfield.cpp LIBS Qt6::Widgets Httrack::httrack)
HTTRAQT_OBJECTS(obj_AcceptDialog SOURCES ${OPT_DIR}/AcceptDialog.cpp MOC ${OPT_DIR}/includes/AcceptDialog.h LIBS Qt6::Widgets Httrack::httrack)
IF(HTTRAQT_LOGIN_BROWSER_BUILT)
    HTTRAQT_OBJECTS(obj_browserlogin SOURCES ${MAIN_DIR}/browserlogin.cpp MOC ${MAIN_DIR}/includes/browserlogin.h
        LIBS Qt6::WebEngineWidgets Httrack::httrack)
ENDIF()

# obj_core holds the other sources. Only the app and whole-window tests link it.
SET(CORE_SOURCES ${MAIN_SOURCES} ${OPT_SOURCES})
LIST(REMOVE_ITEM CORE_SOURCES ${MAIN_DIR}/main.cpp ${HTTRAQT_SHARED_SOURCES})
HTTRAQT_OBJECTS(obj_core SOURCES ${CORE_SOURCES} ${APP_HEADERS_MOC} ${APP_RESOURCES_RCC}
    LIBS Qt6::Widgets Qt6::Network Httrack::httrack)

ADD_EXECUTABLE(${CMAKE_PROJECT_NAME}
    ${APP_SOURCES} 
    ${MAIN_DIR}/main.cpp
    ${APP_FORMS_HEADERS} 
)

IF(WIN32)
    # No console window opens behind the GUI.
    SET_TARGET_PROPERTIES(${CMAKE_PROJECT_NAME} PROPERTIES WIN32_EXECUTABLE TRUE)
    TARGET_SOURCES(${CMAKE_PROJECT_NAME} PRIVATE "${PROJECT_SOURCE_DIR}/distribution/windows/httraqt.rc")
ENDIF()

IF(APPLE)
    # HTTraQt.app carries the engine help and catalogs in Contents/Resources, where helpRoots() and langRoots() look first.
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
        MACOSX_BUNDLE_GUI_IDENTIFIER com.httrack.HTTraQt # the QSettings domain, so both share one plist
        MACOSX_BUNDLE_ICON_FILE HTTraQt.icns
        MACOSX_BUNDLE_SHORT_VERSION_STRING "${HTTRAQT_VERSION}"
        MACOSX_BUNDLE_BUNDLE_VERSION "${HTTRAQT_VERSION}")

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
        MESSAGE(WARNING "No engine catalogs in ${HTTRACK_LANGDIR}: the app is in English only")
    ENDIF()
ENDIF()


TARGET_LINK_LIBRARIES(${CMAKE_PROJECT_NAME} ${HTTRAQT_OBJECT_LIBS} ${Qt6Widgets_LIBRARIES} Qt6::Network Httrack::httrack keepawake)

IF(HTTRAQT_LOGIN_BROWSER_BUILT)
    TARGET_LINK_LIBRARIES(${CMAKE_PROJECT_NAME} Qt6::WebEngineWidgets)
ENDIF()

ENABLE_TESTING()
ADD_EXECUTABLE(cmdquote_test tests/cmdquote_test.cpp)
TARGET_LINK_LIBRARIES(cmdquote_test Qt6::Core Httrack::httrack)
ADD_TEST(NAME cmdquote COMMAND cmdquote_test)

ADD_EXECUTABLE(profile_test tests/profile_test.cpp)
TARGET_LINK_LIBRARIES(profile_test obj_options obj_acceptrows obj_proxyfield obj_scanrules obj_liveedit Qt6::Widgets Httrack::httrack)
ADD_TEST(NAME profile COMMAND profile_test)

# httraqt.h includes the generated ui_mainForm.h.
ADD_EXECUTABLE(translator_test tests/translator_test.cpp ${APP_FORMS_HEADERS})
TARGET_LINK_LIBRARIES(translator_test obj_translator Qt6::Widgets Httrack::httrack)
ADD_TEST(NAME translator COMMAND translator_test)
IF(EXISTS "${HTTRACK_LANGDIR}/English.txt")
    ADD_TEST(NAME translator_catalog COMMAND translator_test "${HTTRACK_LANGDIR}")
ELSE()
    MESSAGE(WARNING "No ${HTTRACK_LANGDIR}/English.txt: the translator_catalog test does not run")
ENDIF()

ADD_EXECUTABLE(limitfield_test tests/limitfield_test.cpp ${APP_FORMS_HEADERS})
TARGET_LINK_LIBRARIES(limitfield_test obj_limitfield Qt6::Widgets Httrack::httrack)
ADD_TEST(NAME limitfield COMMAND limitfield_test)

ADD_EXECUTABLE(acceptrows_test tests/acceptrows_test.cpp)
TARGET_LINK_LIBRARIES(acceptrows_test obj_acceptrows Qt6::Core Httrack::httrack)
ADD_TEST(NAME acceptrows COMMAND acceptrows_test)

ADD_EXECUTABLE(acceptdialog_test tests/acceptdialog_test.cpp ${APP_FORMS_HEADERS})
TARGET_LINK_LIBRARIES(acceptdialog_test obj_AcceptDialog obj_fitscreen obj_acceptrows obj_translator Qt6::Widgets Httrack::httrack)
ADD_TEST(NAME acceptdialog COMMAND acceptdialog_test)
SET_TESTS_PROPERTIES(acceptdialog PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)

ADD_EXECUTABLE(transferrow_test tests/transferrow_test.cpp ${APP_FORMS_HEADERS})
TARGET_LINK_LIBRARIES(transferrow_test obj_transferrow obj_translator Qt6::Widgets Httrack::httrack)
ADD_TEST(NAME transferrow COMMAND transferrow_test)

ADD_EXECUTABLE(transferdialog_test tests/transferdialog_test.cpp ${APP_FORMS_HEADERS})
TARGET_LINK_LIBRARIES(transferdialog_test obj_TransferDialog obj_transferrow obj_translator Qt6::Widgets Httrack::httrack)
ADD_TEST(NAME transferdialog COMMAND transferdialog_test)
SET_TESTS_PROPERTIES(transferdialog PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)

ADD_EXECUTABLE(logdialog_test tests/logdialog_test.cpp ${APP_FORMS_HEADERS})
TARGET_LINK_LIBRARIES(logdialog_test obj_LogDialog obj_translator Qt6::Widgets Httrack::httrack)
ADD_TEST(NAME logdialog COMMAND logdialog_test)
SET_TESTS_PROPERTIES(logdialog PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)

ADD_EXECUTABLE(linkdialog_test tests/linkdialog_test.cpp ${APP_FORMS_HEADERS})
TARGET_LINK_LIBRARIES(linkdialog_test obj_LinkDialog obj_translator obj_fitscreen Qt6::Widgets Httrack::httrack)
ADD_TEST(NAME linkdialog COMMAND linkdialog_test)
SET_TESTS_PROPERTIES(linkdialog PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)

ADD_EXECUTABLE(stoprequest_test tests/stoprequest_test.cpp)
TARGET_LINK_LIBRARIES(stoprequest_test obj_stoprequest Httrack::httrack)
ADD_TEST(NAME stoprequest COMMAND stoprequest_test)
SET_TESTS_PROPERTIES(limitfield PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)

ADD_EXECUTABLE(enginepause_test tests/enginepause_test.cpp)
TARGET_LINK_LIBRARIES(enginepause_test obj_enginepause Qt6::Core)
ADD_TEST(NAME enginepause COMMAND enginepause_test)

ADD_EXECUTABLE(droppedurls_test tests/droppedurls_test.cpp)
TARGET_LINK_LIBRARIES(droppedurls_test obj_droppedurls Qt6::Gui)
ADD_TEST(NAME droppedurls COMMAND droppedurls_test)
SET_TESTS_PROPERTIES(droppedurls PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)

ADD_EXECUTABLE(addurls_test tests/addurls_test.cpp)
TARGET_LINK_LIBRARIES(addurls_test obj_addurls Qt6::Core Httrack::httrack)
ADD_TEST(NAME addurls COMMAND addurls_test)

ADD_EXECUTABLE(cookiesjar_test tests/cookiesjar_test.cpp)
TARGET_LINK_LIBRARIES(cookiesjar_test obj_cookiesjar obj_projectfiles Qt6::Core)
ADD_TEST(NAME cookiesjar COMMAND cookiesjar_test)

ADD_EXECUTABLE(proxyfield_test tests/proxyfield_test.cpp)
TARGET_LINK_LIBRARIES(proxyfield_test obj_proxyfield Qt6::Core)
ADD_TEST(NAME proxyfield COMMAND proxyfield_test)

ADD_EXECUTABLE(systemproxy_test tests/systemproxy_test.cpp)
TARGET_LINK_LIBRARIES(systemproxy_test obj_systemproxy Qt6::Core)
ADD_TEST(NAME systemproxy COMMAND systemproxy_test)

ADD_EXECUTABLE(mirrorend_test tests/mirrorend_test.cpp)
TARGET_LINK_LIBRARIES(mirrorend_test obj_mirrorend obj_translator Qt6::Widgets Httrack::httrack)
ADD_TEST(NAME mirrorend COMMAND mirrorend_test)
SET_TESTS_PROPERTIES(mirrorend PROPERTIES TIMEOUT 120)

ADD_EXECUTABLE(urllogin_test tests/urllogin_test.cpp)
TARGET_LINK_LIBRARIES(urllogin_test obj_urllogin Qt6::Core Httrack::httrack)
ADD_TEST(NAME urllogin COMMAND urllogin_test)

ADD_EXECUTABLE(progresstext_test tests/progresstext_test.cpp)
TARGET_LINK_LIBRARIES(progresstext_test obj_progresstext Qt6::Core Httrack::httrack)
ADD_TEST(NAME progresstext COMMAND progresstext_test)

ADD_EXECUTABLE(enginelog_test tests/enginelog_test.cpp)
TARGET_LINK_LIBRARIES(enginelog_test obj_enginelog Qt6::Core Httrack::httrack)
ADD_TEST(NAME enginelog COMMAND enginelog_test)

ADD_EXECUTABLE(resourcedirs_test tests/resourcedirs_test.cpp)
TARGET_LINK_LIBRARIES(resourcedirs_test obj_resourcedirs Qt6::Core)
ADD_TEST(NAME resourcedirs COMMAND resourcedirs_test)

ADD_EXECUTABLE(qtcatalog_test tests/qtcatalog_test.cpp)
TARGET_LINK_LIBRARIES(qtcatalog_test obj_qtcatalog Qt6::Core)
ADD_TEST(NAME qtcatalog COMMAND qtcatalog_test)

ADD_EXECUTABLE(projectfiles_test tests/projectfiles_test.cpp)
TARGET_LINK_LIBRARIES(projectfiles_test obj_projectfiles Qt6::Core)
ADD_TEST(NAME projectfiles COMMAND projectfiles_test)
ADD_EXECUTABLE(engineinfo_test tests/engineinfo_test.cpp)
TARGET_LINK_LIBRARIES(engineinfo_test obj_engineinfo Qt6::Core Httrack::httrack)
ADD_TEST(NAME engineinfo COMMAND engineinfo_test)

ADD_EXECUTABLE(loginbundle_test tests/loginbundle_test.cpp)
TARGET_LINK_LIBRARIES(loginbundle_test obj_loginbundle obj_projectfiles Qt6::Network Httrack::httrack)
ADD_TEST(NAME loginbundle COMMAND loginbundle_test)

ADD_EXECUTABLE(relogin_test tests/relogin_test.cpp)
TARGET_LINK_LIBRARIES(relogin_test obj_relogin Qt6::Core)
ADD_TEST(NAME relogin COMMAND relogin_test)

ADD_EXECUTABLE(scanrules_test tests/scanrules_test.cpp)
TARGET_LINK_LIBRARIES(scanrules_test obj_scanrules Qt6::Core Httrack::httrack)
ADD_TEST(NAME scanrules COMMAND scanrules_test)

ADD_EXECUTABLE(liveedit_test tests/liveedit_test.cpp)
TARGET_LINK_LIBRARIES(liveedit_test obj_liveedit obj_options obj_acceptrows obj_proxyfield obj_scanrules Qt6::Widgets Httrack::httrack)
ADD_TEST(NAME liveedit COMMAND liveedit_test)

ADD_EXECUTABLE(keepawake_test tests/keepawake_test.cpp)
TARGET_LINK_LIBRARIES(keepawake_test keepawake Qt6::Core)
ADD_TEST(NAME keepawake COMMAND keepawake_test)
SET_TESTS_PROPERTIES(keepawake PROPERTIES SKIP_RETURN_CODE 77)
IF(UNIX AND NOT APPLE)
    FIND_PROGRAM(DBUS_RUN_SESSION dbus-run-session)

    IF(DBUS_RUN_SESSION)
        FOREACH(desktop gnome pm)
            ADD_TEST(NAME keepawake_${desktop} COMMAND ${DBUS_RUN_SESSION} -- $<TARGET_FILE:keepawake_test> ${desktop})
            # A dead system bus makes logind fail, so the PowerManagement fallback runs.
            SET_TESTS_PROPERTIES(keepawake_${desktop} PROPERTIES ENVIRONMENT "DBUS_SYSTEM_BUS_ADDRESS=unix:path=/nonexistent")
        ENDFOREACH()
    ELSE()
        MESSAGE(STATUS "dbus-run-session not found: the keepawake_gnome and keepawake_pm tests are off")
    ENDIF()
ENDIF()

# The options dialog needs the main window, so this test links the whole app.
ADD_EXECUTABLE(optionsdialog_test tests/optionsdialog_test.cpp ${APP_FORMS_HEADERS})
TARGET_LINK_LIBRARIES(optionsdialog_test ${HTTRAQT_OBJECT_LIBS} Qt6::Widgets Qt6::Network Httrack::httrack keepawake)
IF(HTTRAQT_LOGIN_BROWSER_BUILT)
    TARGET_LINK_LIBRARIES(optionsdialog_test Qt6::WebEngineWidgets)
ENDIF()
ADD_TEST(NAME optionsdialog COMMAND optionsdialog_test)
SET(DIALOG_TEST_HOME ${CMAKE_CURRENT_BINARY_DIR}/optionsdialog-home)
SET_TESTS_PROPERTIES(optionsdialog PROPERTIES ENVIRONMENT
    "QT_QPA_PLATFORM=offscreen;LC_ALL=C.UTF-8;HOME=${DIALOG_TEST_HOME};XDG_CONFIG_HOME=${DIALOG_TEST_HOME}/.config;CFFIXED_USER_HOME=${DIALOG_TEST_HOME}")

ADD_EXECUTABLE(tooltip_test tests/tooltip_test.cpp ${APP_FORMS_HEADERS})
TARGET_LINK_LIBRARIES(tooltip_test ${HTTRAQT_OBJECT_LIBS} Qt6::Widgets Qt6::Network Httrack::httrack keepawake)
IF(HTTRAQT_LOGIN_BROWSER_BUILT)
    TARGET_LINK_LIBRARIES(tooltip_test Qt6::WebEngineWidgets)
ENDIF()
ADD_TEST(NAME tooltip COMMAND tooltip_test)
SET(TOOLTIP_TEST_HOME ${CMAKE_CURRENT_BINARY_DIR}/tooltip-home)
SET_TESTS_PROPERTIES(tooltip PROPERTIES ENVIRONMENT
    "QT_QPA_PLATFORM=offscreen;LC_ALL=C.UTF-8;HOME=${TOOLTIP_TEST_HOME};XDG_CONFIG_HOME=${TOOLTIP_TEST_HOME}/.config;CFFIXED_USER_HOME=${TOOLTIP_TEST_HOME}")

# Each of these runs the whole main window against a private home.
# One name per line, in alphabetical order, so that parallel PRs do not conflict.
FOREACH(t
    actionpage
    addurllogin
    closewindow
    endoptions
    endpage
    endtitle
    f1help
    langfallback
    langswitch
    linkwizard
    mainwindow
    optfiles
    pausewizard
    progressrefresh
    progresstimer
    questionalert
    resetdefaults
    settingsimport
    skipbutton
    startwait
    transfersmenu
    treepane
    urllist
    waitend
    windowstate
    winsock
)
    ADD_EXECUTABLE(${t}_test tests/${t}_test.cpp ${APP_FORMS_HEADERS})
    ADD_DEPENDENCIES(${t}_test httraqt_generated)
    TARGET_LINK_LIBRARIES(${t}_test ${HTTRAQT_OBJECT_LIBS} Qt6::Widgets Qt6::Network Httrack::httrack keepawake)
    IF(HTTRAQT_LOGIN_BROWSER_BUILT)
        TARGET_LINK_LIBRARIES(${t}_test Qt6::WebEngineWidgets)
    ENDIF()
    ADD_TEST(NAME ${t} COMMAND ${t}_test)
    SET(home ${CMAKE_CURRENT_BINARY_DIR}/${t}-home)
    SET_TESTS_PROPERTIES(${t} PROPERTIES TIMEOUT 120 ENVIRONMENT
        "QT_QPA_PLATFORM=offscreen;HOME=${home};XDG_CONFIG_HOME=${home}/.config;CFFIXED_USER_HOME=${home}")
ENDFOREACH()
# A screen wider than the window's minimum, so that the saved size is not clamped.
SET(home ${CMAKE_CURRENT_BINARY_DIR}/windowstate-home)
SET_TESTS_PROPERTIES(windowstate PROPERTIES WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/tests ENVIRONMENT
    "QT_QPA_PLATFORM=offscreen:configfile=screen768.json;HOME=${home};XDG_CONFIG_HOME=${home}/.config;CFFIXED_USER_HOME=${home}")
FOREACH(m escape tray)
    ADD_TEST(NAME closewindow_${m} COMMAND closewindow_test ${m})
    SET(home ${CMAKE_CURRENT_BINARY_DIR}/closewindow_${m}-home)
    SET_TESTS_PROPERTIES(closewindow_${m} PROPERTIES TIMEOUT 120 ENVIRONMENT
        "QT_QPA_PLATFORM=offscreen;HOME=${home};XDG_CONFIG_HOME=${home}/.config;CFFIXED_USER_HOME=${home}")
ENDFOREACH()
TARGET_LINK_LIBRARIES(treepane_test Qt6::Test) # real key presses
IF(WIN32)
    TARGET_LINK_LIBRARIES(winsock_test ws2_32) # the test checks Winsock is not started before the mirror
ENDIF()
ADD_TEST(NAME langfallback_empty COMMAND langfallback_test empty)
SET(home ${CMAKE_CURRENT_BINARY_DIR}/langfallback_empty-home)
SET_TESTS_PROPERTIES(langfallback_empty PROPERTIES TIMEOUT 120 ENVIRONMENT
    "QT_QPA_PLATFORM=offscreen;HOME=${home};XDG_CONFIG_HOME=${home}/.config;CFFIXED_USER_HOME=${home}")
ADD_TEST(NAME mainwindow_start COMMAND mainwindow_test start)
SET(home ${CMAKE_CURRENT_BINARY_DIR}/mainwindow_start-home)
# Scale 2, so the test sees whether the @2x banner loads.
SET_TESTS_PROPERTIES(mainwindow_start PROPERTIES TIMEOUT 120 ENVIRONMENT
    "QT_QPA_PLATFORM=offscreen;QT_SCALE_FACTOR=2;HOME=${home};XDG_CONFIG_HOME=${home}/.config;CFFIXED_USER_HOME=${home}")

IF(NOT WIN32)
    ADD_EXECUTABLE(savefail_test tests/savefail_test.cpp ${APP_FORMS_HEADERS})
    TARGET_LINK_LIBRARIES(savefail_test ${HTTRAQT_OBJECT_LIBS} Qt6::Widgets Qt6::Network Httrack::httrack keepawake)
    IF(HTTRAQT_LOGIN_BROWSER_BUILT)
        TARGET_LINK_LIBRARIES(savefail_test Qt6::WebEngineWidgets)
    ENDIF()
    ADD_TEST(NAME savefail COMMAND savefail_test)
    SET(SAVEFAIL_TEST_HOME ${CMAKE_CURRENT_BINARY_DIR}/savefail-home)
    SET_TESTS_PROPERTIES(savefail PROPERTIES ENVIRONMENT
        "QT_QPA_PLATFORM=offscreen;HOME=${SAVEFAIL_TEST_HOME};XDG_CONFIG_HOME=${SAVEFAIL_TEST_HOME}/.config;CFFIXED_USER_HOME=${SAVEFAIL_TEST_HOME}")
ENDIF()

ADD_EXECUTABLE(fontsize_test tests/fontsize_test.cpp ${APP_FORMS_HEADERS})
TARGET_LINK_LIBRARIES(fontsize_test ${HTTRAQT_OBJECT_LIBS} Qt6::Widgets Qt6::Network Httrack::httrack keepawake)
IF(HTTRAQT_LOGIN_BROWSER_BUILT)
    TARGET_LINK_LIBRARIES(fontsize_test Qt6::WebEngineWidgets)
ENDIF()
ADD_TEST(NAME fontsize COMMAND fontsize_test)
ADD_TEST(NAME fontsize_de COMMAND fontsize_test Deutsch)
FOREACH(test fontsize fontsize_de)
    SET(FONT_TEST_HOME ${CMAKE_CURRENT_BINARY_DIR}/${test}-home)
    # Qt splits the platform argument at each colon, so a Windows drive letter cannot be in it.
    SET(FONT_TEST_ENV "QT_QPA_PLATFORM=offscreen:configfile=screen768.json;QT_FORCE_STDERR_LOGGING=1;LC_ALL=C.UTF-8;HOME=${FONT_TEST_HOME};XDG_CONFIG_HOME=${FONT_TEST_HOME}/.config;CFFIXED_USER_HOME=${FONT_TEST_HOME}")
    IF(WIN32)
        # Without a font folder, the offscreen platform on Windows draws every letter as a square box.
        FILE(TO_CMAKE_PATH "$ENV{SystemRoot}/Fonts" FONT_TEST_FONTS)
        LIST(APPEND FONT_TEST_ENV "QT_QPA_FONTDIR=${FONT_TEST_FONTS}")
    ENDIF()
    SET_TESTS_PROPERTIES(${test} PROPERTIES WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/tests ENVIRONMENT "${FONT_TEST_ENV}")
ENDFOREACH()

ADD_EXECUTABLE(launchcheck_test tests/launchcheck_test.cpp ${APP_FORMS_HEADERS})
TARGET_LINK_LIBRARIES(launchcheck_test ${HTTRAQT_OBJECT_LIBS} Qt6::Widgets Qt6::Network Httrack::httrack keepawake)
IF(HTTRAQT_LOGIN_BROWSER_BUILT)
    TARGET_LINK_LIBRARIES(launchcheck_test Qt6::WebEngineWidgets)
ENDIF()
FOREACH(mode refuse hostport login file intranet bundle)
    ADD_TEST(NAME launchcheck_${mode} COMMAND launchcheck_test ${mode})
    SET(LAUNCH_TEST_HOME ${CMAKE_CURRENT_BINARY_DIR}/launchcheck-${mode}-home)
    SET_TESTS_PROPERTIES(launchcheck_${mode} PROPERTIES WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/tests ENVIRONMENT
        "QT_QPA_PLATFORM=offscreen:configfile=screen1024.json;HOME=${LAUNCH_TEST_HOME};XDG_CONFIG_HOME=${LAUNCH_TEST_HOME}/.config;CFFIXED_USER_HOME=${LAUNCH_TEST_HOME}")
ENDFOREACH()

IF(HTTRAQT_LOGIN_BROWSER_BUILT)
    ADD_EXECUTABLE(loginbrowser_test tests/loginbrowser_test.cpp)
    TARGET_LINK_LIBRARIES(loginbrowser_test obj_browserlogin obj_loginbundle obj_projectfiles Qt6::WebEngineWidgets Httrack::httrack)
    ADD_TEST(NAME loginbrowser COMMAND loginbrowser_test)

    IF(NOT APPLE)
        SET_TESTS_PROPERTIES(loginbrowser PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)
    ENDIF()
ENDIF()

ADD_EXECUTABLE(endnotice_test tests/endnotice_test.cpp ${APP_FORMS_HEADERS})
TARGET_LINK_LIBRARIES(endnotice_test ${HTTRAQT_OBJECT_LIBS} Qt6::Widgets Qt6::Network Httrack::httrack keepawake)
IF(HTTRAQT_LOGIN_BROWSER_BUILT)
    TARGET_LINK_LIBRARIES(endnotice_test Qt6::WebEngineWidgets)
ENDIF()
FOREACH(saved off on)
    ADD_TEST(NAME endnotice_${saved} COMMAND endnotice_test ${saved})
    SET(END_TEST_HOME ${CMAKE_CURRENT_BINARY_DIR}/endnotice-${saved}-home)
    SET_TESTS_PROPERTIES(endnotice_${saved} PROPERTIES ENVIRONMENT
        "QT_QPA_PLATFORM=offscreen;HOME=${END_TEST_HOME};XDG_CONFIG_HOME=${END_TEST_HOME}/.config;CFFIXED_USER_HOME=${END_TEST_HOME}")
ENDFOREACH()

# Several targets list the same uic outputs. Making them once, before any of those targets,
# stops parallel builds racing to write one file, which Visual Studio reports as "Permission denied".
ADD_CUSTOM_TARGET(httraqt_generated DEPENDS ${APP_FORMS_HEADERS})
# One name per line, in alphabetical order, so that parallel PRs do not conflict.
SET(HTTRAQT_GENERATED_USERS ${CMAKE_PROJECT_NAME}
    acceptdialog_test
    endnotice_test
    fontsize_test
    launchcheck_test
    limitfield_test
    linkdialog_test
    logdialog_test
    optionsdialog_test
    tooltip_test
    transferdialog_test
    transferrow_test
    translator_test
)
FOREACH(user ${HTTRAQT_GENERATED_USERS})
    ADD_DEPENDENCIES(${user} httraqt_generated)
ENDFOREACH()

ADD_TEST(NAME cmdline COMMAND ${CMAKE_COMMAND} -DAPP=$<TARGET_FILE:${CMAKE_PROJECT_NAME}> -DVERSION=${HTTRAQT_VERSION} -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/cmdline.cmake)
SET(home ${CMAKE_CURRENT_BINARY_DIR}/cmdline-home)
SET_TESTS_PROPERTIES(cmdline PROPERTIES ENVIRONMENT
    "QT_QPA_PLATFORM=offscreen;HOME=${home};XDG_CONFIG_HOME=${home}/.config;CFFIXED_USER_HOME=${home}")
ADD_TEST(NAME asprintf_result COMMAND ${CMAKE_COMMAND} -DSRC=${CMAKE_CURRENT_SOURCE_DIR} -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/asprintf_result.cmake)
ADD_TEST(NAME selfhosted_routing COMMAND ${CMAKE_COMMAND} -DSRC=${CMAKE_CURRENT_SOURCE_DIR} -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/selfhosted_routing.cmake)

OPTION(HTTRAQT_SCREENSHOTS "Build httraqt-shots, which captures the documentation screenshots." OFF)
IF(HTTRAQT_SCREENSHOTS)
    ADD_EXECUTABLE(httraqt-shots EXCLUDE_FROM_ALL tools/screenshots/shoot.cpp ${APP_FORMS_HEADERS})
    TARGET_LINK_LIBRARIES(httraqt-shots ${HTTRAQT_OBJECT_LIBS} Qt6::Widgets Qt6::Network Httrack::httrack keepawake)
    ADD_DEPENDENCIES(httraqt-shots httraqt_generated)

    IF(HTTRAQT_LOGIN_BROWSER_BUILT)
        TARGET_LINK_LIBRARIES(httraqt-shots Qt6::WebEngineWidgets)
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

