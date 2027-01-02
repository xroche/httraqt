# FindHttrack.cmake aliases an imported target, which needs 3.18.
CMAKE_MINIMUM_REQUIRED(VERSION 3.18)
PROJECT(httraqt VERSION 3.53.0)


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

# Hide the APIs that Qt 6.4, the oldest Qt we build with, deprecates. Qt 6.4 reads only the _BEFORE spelling.
ADD_COMPILE_DEFINITIONS(QT_DISABLE_DEPRECATED_UP_TO=0x060400 QT_DISABLE_DEPRECATED_BEFORE=0x060400)
# QStringBuilder in every build type, so Debug also catches a dangling `auto` of a QString sum.
ADD_COMPILE_DEFINITIONS(QT_USE_QSTRINGBUILDER QT_NO_FOREACH QT_NO_CAST_FROM_BYTEARRAY QT_NO_URL_CAST_FROM_STRING QT_NO_CONTEXTLESS_CONNECT QT_NO_CAST_TO_ASCII $<$<NOT:$<CONFIG:Debug>>:QT_NO_DEBUG_OUTPUT>)

IF(MSVC)
  # /Wall floods on the Qt headers. Drop CMake's /GR so /GR- turns RTTI off. Exceptions stay on for the MSVC STL.
  # _CRT_SECURE_NO_WARNINGS silences the strcpy_s advice, as libhttrack.vcxproj does.
  STRING(REGEX REPLACE "/GR( |$)" "" CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS}")
  SET(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} /W3 /GR- /D_CRT_SECURE_NO_WARNINGS")
  # A Release build writes a PDB, which turns a crash report into source lines. /DEBUG turns /OPT:REF and /OPT:ICF off, so turn them back on.
  ADD_COMPILE_OPTIONS($<$<AND:$<CONFIG:Release>,$<COMPILE_LANGUAGE:C,CXX>>:/Zi>)
  ADD_LINK_OPTIONS("$<$<CONFIG:Release>:/DEBUG;/OPT:REF;/OPT:ICF>")
ELSE()
  SET(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wall -Werror=return-type")
  ADD_COMPILE_OPTIONS($<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions> $<$<COMPILE_LANGUAGE:CXX>:-fno-rtti>)
  IF(APPLE)
    # make-app.sh moves the debug info into a dSYM, to read crash reports.
    ADD_COMPILE_OPTIONS($<$<CONFIG:Release>:-g>)
  ENDIF()
ENDIF()

SET(CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")

INCLUDE(OutOfSourceBuild) # Disallow in-source builds

SET(APP_RESOURCES  "${PROJECT_SOURCE_DIR}/sources/httraqt.qrc")


SET(HTTRAQT_VERSION ${PROJECT_VERSION})
IF("${PROJECT_VERSION_TWEAK}" STREQUAL "")
    SET(HTTRAQT_VERSION_TWEAK 0)
ELSE()
    SET(HTTRAQT_VERSION_TWEAK ${PROJECT_VERSION_TWEAK})
ENDIF()
MESSAGE("-- Version info: ${HTTRAQT_VERSION}")

# STRING(TIMESTAMP) honors SOURCE_DATE_EPOCH and ignores the locale.
STRING(TIMESTAMP BUILD_DATE "%d %b %Y" UTC)
STRING(TIMESTAMP BUILD_YEAR "%Y" UTC)

MESSAGE("-- Version build date: ${BUILD_DATE}")

configure_file (
  "${PROJECT_SOURCE_DIR}/sources/version.h.in"
  "${CMAKE_CURRENT_BINARY_DIR}/version.h" )

# Distro packages set it empty, because they build release tarballs.
SET(HTTRAQT_VERSION_LABEL "dev" CACHE STRING "Pre-release label shown after the version, such as alpha3. A final release sets it empty.")
IF(NOT HTTRAQT_VERSION_LABEL MATCHES "^[A-Za-z0-9.]*$")
    MESSAGE(FATAL_ERROR "HTTRAQT_VERSION_LABEL '${HTTRAQT_VERSION_LABEL}' may hold only letters, digits and dots")
ENDIF()
FIND_PACKAGE(Git QUIET)
# The commit moves without a reconfigure, so every build rewrites the label.
ADD_CUSTOM_TARGET(httraqt_versionfull
    COMMAND ${CMAKE_COMMAND} -DTREE=${PROJECT_SOURCE_DIR} -DOUT=${CMAKE_CURRENT_BINARY_DIR}/versionfull.h
        -DVERSION=${HTTRAQT_VERSION} "-DLABEL=${HTTRAQT_VERSION_LABEL}" "-DGIT=${GIT_EXECUTABLE}"
        -P ${PROJECT_SOURCE_DIR}/cmake/VersionLabel.cmake
    BYPRODUCTS ${CMAKE_CURRENT_BINARY_DIR}/versionfull.h)

MESSAGE(STATUS "Build type: ${CMAKE_BUILD_TYPE}, CMAKE_CXX_FLAGS: ${CMAKE_CXX_FLAGS}")

FIND_PACKAGE (Qt6 REQUIRED COMPONENTS Widgets Network)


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

INCLUDE_DIRECTORIES(${Qt6Widgets_INCLUDE_DIRS})
MESSAGE(STATUS "QT_INCLUDES  ${Qt6Widgets_INCLUDE_DIRS}")


  
ADD_SUBDIRECTORY(sources/main)
ADD_SUBDIRECTORY(sources/options)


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
IF(WIN32)
    TARGET_LINK_LIBRARIES(obj_projectfiles PUBLIC advapi32)
ENDIF()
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
    mnemonic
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
HTTRAQT_OBJECTS(obj_focusring SOURCES ${MAIN_DIR}/focusring.cpp LIBS Qt6::Widgets)
HTTRAQT_OBJECTS(obj_emphasis SOURCES ${MAIN_DIR}/emphasis.cpp LIBS Qt6::Widgets)
HTTRAQT_OBJECTS(obj_foldericon SOURCES ${MAIN_DIR}/foldericon.cpp LIBS Qt6::Core)
IF(WIN32)
    TARGET_LINK_LIBRARIES(obj_foldericon PUBLIC shell32)
ELSEIF(APPLE)
    ENABLE_LANGUAGE(OBJCXX)
    TARGET_SOURCES(obj_foldericon PRIVATE ${MAIN_DIR}/foldericon_mac.mm)
    SET_SOURCE_FILES_PROPERTIES(${MAIN_DIR}/foldericon_mac.mm PROPERTIES COMPILE_OPTIONS -fobjc-arc)
    TARGET_LINK_LIBRARIES(obj_foldericon PUBLIC "-framework AppKit")
ENDIF()
IF(WIN32)
    HTTRAQT_OBJECTS(obj_crashreport SOURCES ${MAIN_DIR}/crashreport.cpp ${MAIN_DIR}/crashreport_win.cpp LIBS Qt6::Core Httrack::httrack)
    TARGET_LINK_LIBRARIES(obj_crashreport PUBLIC dbghelp)
ELSE()
    HTTRAQT_OBJECTS(obj_crashreport SOURCES ${MAIN_DIR}/crashreport.cpp ${MAIN_DIR}/crashreport_posix.cpp LIBS Qt6::Core Httrack::httrack)
ENDIF()
HTTRAQT_OBJECTS(obj_crashdialog SOURCES ${MAIN_DIR}/crashdialog.cpp MOC ${MAIN_DIR}/includes/crashdialog.h LIBS Qt6::Widgets Httrack::httrack)
HTTRAQT_OBJECTS(obj_attention SOURCES ${MAIN_DIR}/attention.cpp LIBS Qt6::Widgets)
HTTRAQT_OBJECTS(obj_readablehelp SOURCES ${MAIN_DIR}/readablehelp.cpp LIBS Qt6::Widgets)
HTTRAQT_OBJECTS(obj_droppedurls SOURCES ${MAIN_DIR}/droppedurls.cpp LIBS Qt6::Gui obj_projectfiles obj_scanrules Httrack::httrack)
HTTRAQT_OBJECTS(obj_stoprequest SOURCES ${MAIN_DIR}/stoprequest.cpp LIBS Httrack::httrack)
HTTRAQT_OBJECTS(obj_loginbundle SOURCES ${MAIN_DIR}/loginbundle.cpp LIBS Qt6::Network Httrack::httrack)
HTTRAQT_OBJECTS(obj_limitfield SOURCES ${OPT_DIR}/limitfield.cpp LIBS Qt6::Widgets Httrack::httrack)
HTTRAQT_OBJECTS(obj_loginbackend SOURCES ${MAIN_DIR}/loginbackend.cpp MOC ${MAIN_DIR}/includes/loginbackend.h
    LIBS Qt6::Widgets Qt6::Network Httrack::httrack)
HTTRAQT_OBJECTS(obj_AcceptDialog SOURCES ${OPT_DIR}/AcceptDialog.cpp MOC ${OPT_DIR}/includes/AcceptDialog.h LIBS Qt6::Widgets Httrack::httrack)
IF(HTTRAQT_LOGIN_BROWSER_BUILT)
    HTTRAQT_OBJECTS(obj_browserlogin SOURCES ${MAIN_DIR}/browserlogin.cpp MOC ${MAIN_DIR}/includes/browserlogin.h
        LIBS Qt6::WebEngineWidgets Httrack::httrack)
    HTTRAQT_OBJECTS(obj_qtbrowserlogin SOURCES ${MAIN_DIR}/qtbrowserlogin.cpp ${MAIN_DIR}/qtbrowserlogin_filterblock.cpp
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
    SET(ICNS "${PROJECT_SOURCE_DIR}/distribution/macos/HTTraQt.icns")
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

    # The browser-login backend on WKWebView. make-app.sh puts it in Contents/PlugIns.
    GET_TARGET_PROPERTY(HTTRACK_HEADER_DIRS Httrack::httrack INTERFACE_INCLUDE_DIRECTORIES)
    FOREACH(dir ${HTTRACK_HEADER_DIRS})
        IF(EXISTS "${dir}/htsbrowserlogin.h")
            SET(HTTRAQT_WK_BACKEND_BUILT ON)
        ENDIF()
    ENDFOREACH()
    IF(HTTRAQT_WK_BACKEND_BUILT)
        MESSAGE(STATUS "WKWebView login backend: on")
    ELSE()
        MESSAGE(WARNING "No htsbrowserlogin.h in ${HTTRACK_HEADER_DIRS}: the app has no WKWebView login backend")
    ENDIF()
ENDIF()

IF(HTTRAQT_WK_BACKEND_BUILT)
    ENABLE_LANGUAGE(OBJCXX)
    SET(WK_SOURCE ${PROJECT_SOURCE_DIR}/sources/browserlogin-wk/wkbrowserlogin.mm)
    # KEEP and FRESH need macOS 14, and the backend refuses them on 12 and 13.
    SET(WK_MIN_MACOS 12.0)
    IF(CMAKE_OSX_DEPLOYMENT_TARGET AND CMAKE_OSX_DEPLOYMENT_TARGET VERSION_GREATER WK_MIN_MACOS)
        SET(WK_MIN_MACOS ${CMAKE_OSX_DEPLOYMENT_TARGET})
    ENDIF()
    FUNCTION(HTTRAQT_WK_OPTIONS NAME)
        TARGET_INCLUDE_DIRECTORIES(${NAME} PRIVATE ${HTTRACK_HEADER_DIRS})
        TARGET_COMPILE_OPTIONS(${NAME} PRIVATE -fobjc-arc -Wall -Wextra -mmacosx-version-min=${WK_MIN_MACOS})
        TARGET_LINK_OPTIONS(${NAME} PRIVATE -mmacosx-version-min=${WK_MIN_MACOS})
        TARGET_LINK_LIBRARIES(${NAME} PRIVATE "-framework AppKit" "-framework WebKit" "-framework Security")
        SET_TARGET_PROPERTIES(${NAME} PROPERTIES OBJCXX_STANDARD 17)
    ENDFUNCTION()
    FUNCTION(HTTRAQT_WK_BACKEND NAME)
        SET(exports ${CMAKE_CURRENT_BINARY_DIR}/${NAME}.exports)
        STRING(REPLACE ";" "\n" lines "${ARGN}")
        FILE(WRITE ${exports} "${lines}\n")
        ADD_LIBRARY(${NAME} SHARED ${WK_SOURCE})
        HTTRAQT_WK_OPTIONS(${NAME})
        TARGET_COMPILE_OPTIONS(${NAME} PRIVATE -fvisibility=hidden)
        TARGET_LINK_OPTIONS(${NAME} PRIVATE "LINKER:-exported_symbols_list,${exports}")
        SET_TARGET_PROPERTIES(${NAME} PROPERTIES LINK_DEPENDS ${exports})
    ENDFUNCTION()
    HTTRAQT_WK_BACKEND(htsbrowserlogin-wk _hts_browser_login_get)
    ADD_DEPENDENCIES(${CMAKE_PROJECT_NAME} htsbrowserlogin-wk)
    ADD_EXECUTABLE(wkloadcheck tests/wkloadcheck.c)
    TARGET_INCLUDE_DIRECTORIES(wkloadcheck PRIVATE ${HTTRACK_HEADER_DIRS})
ENDIF()


TARGET_LINK_LIBRARIES(${CMAKE_PROJECT_NAME} ${HTTRAQT_OBJECT_LIBS} ${Qt6Widgets_LIBRARIES} Qt6::Network Httrack::httrack keepawake)

IF(HTTRAQT_LOGIN_BROWSER_BUILT)
    TARGET_LINK_LIBRARIES(${CMAKE_PROJECT_NAME} Qt6::WebEngineWidgets)
ENDIF()

# Several targets list the same uic outputs. Making them once, before any of those targets,
# stops parallel builds racing to write one file, which Visual Studio reports as "Permission denied".
ADD_CUSTOM_TARGET(httraqt_generated DEPENDS ${APP_FORMS_HEADERS})
ADD_DEPENDENCIES(httraqt_generated httraqt_versionfull)
ADD_DEPENDENCIES(${CMAKE_PROJECT_NAME} httraqt_generated)

OPTION(BUILD_TESTING "Build the tests." ON)
IF(BUILD_TESTING)
FIND_PACKAGE(Qt6 REQUIRED COMPONENTS Test)
ENABLE_TESTING()

# Test NAME runs COMMAND, or else <EXE>_test (EXE defaults to NAME), which the first test using it builds.
# APP links the whole app and FORMS adds the uic headers. HOME gives each run of the test its own home, deleted after it.
# WRAP is a command that runs <EXE>_test.
FUNCTION(HTTRAQT_ADD_TEST NAME)
    CMAKE_PARSE_ARGUMENTS(ARG "APP;FORMS" "EXE;HOME" "ARGS;COMMAND;LIBS;ENV;PROPERTIES;WRAP" ${ARGN})
    IF(NOT ARG_EXE)
        SET(ARG_EXE ${NAME})
    ENDIF()
    SET(exe ${ARG_EXE}_test)
    IF(NOT ARG_COMMAND AND NOT TARGET ${exe})
        IF(ARG_APP OR ARG_FORMS)
            ADD_EXECUTABLE(${exe} tests/${exe}.cpp ${APP_FORMS_HEADERS})
            ADD_DEPENDENCIES(${exe} httraqt_generated)
        ELSE()
            ADD_EXECUTABLE(${exe} tests/${exe}.cpp)
        ENDIF()
        IF(ARG_APP)
            TARGET_LINK_LIBRARIES(${exe} ${HTTRAQT_OBJECT_LIBS} Qt6::Widgets Qt6::Network Httrack::httrack keepawake)
        ENDIF()
        IF(ARG_LIBS)
            TARGET_LINK_LIBRARIES(${exe} ${ARG_LIBS})
        ENDIF()
        IF(ARG_APP AND HTTRAQT_LOGIN_BROWSER_BUILT)
            TARGET_LINK_LIBRARIES(${exe} Qt6::WebEngineWidgets)
        ENDIF()
    ENDIF()
    IF(NOT ARG_COMMAND)
        SET(ARG_COMMAND ${ARG_WRAP} $<TARGET_FILE:${exe}> ${ARG_ARGS})
    ENDIF()
    IF(ARG_HOME)
        SET(ARG_COMMAND ${CMAKE_COMMAND} -DPREFIX=${CMAKE_CURRENT_BINARY_DIR}/${ARG_HOME}
            -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/run_home.cmake -- ${ARG_COMMAND})
        LIST(APPEND ARG_PROPERTIES SKIP_REGULAR_EXPRESSION "run_home: skipped")
    ENDIF()
    ADD_TEST(NAME ${NAME} COMMAND ${ARG_COMMAND})
    IF(ARG_ENV)
        SET_TESTS_PROPERTIES(${NAME} PROPERTIES ENVIRONMENT "${ARG_ENV}")
    ENDIF()
    IF(ARG_PROPERTIES)
        SET_TESTS_PROPERTIES(${NAME} PROPERTIES ${ARG_PROPERTIES})
    ENDIF()
ENDFUNCTION()

SET(TEST_C_LOCALE LC_ALL=C.UTF-8 LANGUAGE=)

HTTRAQT_ADD_TEST(cmdquote LIBS Qt6::Core Httrack::httrack)
HTTRAQT_ADD_TEST(profile LIBS obj_options obj_acceptrows obj_proxyfield obj_scanrules obj_liveedit Qt6::Widgets Httrack::httrack)
HTTRAQT_ADD_TEST(optionsgolden LIBS obj_options obj_acceptrows obj_proxyfield obj_scanrules obj_liveedit Qt6::Widgets Httrack::httrack
    ARGS ${CMAKE_CURRENT_SOURCE_DIR}/tests/profiles)

# httraqt.h includes the generated ui_mainForm.h.
HTTRAQT_ADD_TEST(translator FORMS LIBS obj_translator Qt6::Widgets Httrack::httrack)
IF(EXISTS "${HTTRACK_LANGDIR}/English.txt")
    HTTRAQT_ADD_TEST(translator_catalog EXE translator ARGS "${HTTRACK_LANGDIR}")
ELSE()
    MESSAGE(WARNING "No ${HTTRACK_LANGDIR}/English.txt: the translator_catalog test does not run")
ENDIF()

HTTRAQT_ADD_TEST(limitfield FORMS LIBS obj_limitfield Qt6::Widgets Httrack::httrack ENV QT_QPA_PLATFORM=offscreen ${TEST_C_LOCALE})
HTTRAQT_ADD_TEST(limitfield_system_comma EXE limitfield ARGS --system-comma ENV QT_QPA_PLATFORM=offscreen LC_ALL=fr_FR.UTF-8)
HTTRAQT_ADD_TEST(emphasis LIBS obj_emphasis Qt6::Widgets ENV QT_QPA_PLATFORM=offscreen)
HTTRAQT_ADD_TEST(readablehelp LIBS obj_readablehelp Qt6::Widgets Qt6::Test ENV QT_QPA_PLATFORM=offscreen)
HTTRAQT_ADD_TEST(acceptrows LIBS obj_acceptrows Qt6::Core Httrack::httrack)
HTTRAQT_ADD_TEST(acceptdialog FORMS LIBS obj_AcceptDialog obj_mnemonic obj_fitscreen obj_acceptrows obj_translator Qt6::Widgets Httrack::httrack
    ENV QT_QPA_PLATFORM=offscreen)
HTTRAQT_ADD_TEST(transferrow FORMS LIBS obj_transferrow obj_translator Qt6::Widgets Httrack::httrack)
HTTRAQT_ADD_TEST(transferdialog FORMS LIBS obj_TransferDialog obj_mnemonic obj_transferrow obj_translator Qt6::Widgets Httrack::httrack
    ENV QT_QPA_PLATFORM=offscreen)
HTTRAQT_ADD_TEST(logdialog FORMS LIBS obj_LogDialog obj_mnemonic obj_translator Qt6::Widgets Qt6::Test Httrack::httrack ENV QT_QPA_PLATFORM=offscreen)
HTTRAQT_ADD_TEST(crashdialog LIBS obj_crashdialog obj_engineinfo obj_mnemonic obj_translator obj_fitscreen obj_focusring Qt6::Widgets
    Httrack::httrack ENV QT_QPA_PLATFORM=offscreen)
HTTRAQT_ADD_TEST(linkdialog FORMS LIBS obj_LinkDialog obj_mnemonic obj_translator obj_fitscreen Qt6::Widgets Httrack::httrack
    ENV QT_QPA_PLATFORM=offscreen)
HTTRAQT_ADD_TEST(stoprequest LIBS obj_stoprequest Httrack::httrack)
HTTRAQT_ADD_TEST(enginepause LIBS obj_enginepause Qt6::Core)
HTTRAQT_ADD_TEST(droppedurls LIBS obj_droppedurls obj_projectfiles obj_scanrules Qt6::Gui Httrack::httrack ENV QT_QPA_PLATFORM=offscreen)
HTTRAQT_ADD_TEST(addurls LIBS obj_addurls Qt6::Core Httrack::httrack)
HTTRAQT_ADD_TEST(cookiesjar LIBS obj_cookiesjar obj_projectfiles Qt6::Core)
HTTRAQT_ADD_TEST(proxyfield LIBS obj_proxyfield Qt6::Core)
HTTRAQT_ADD_TEST(mnemonic LIBS obj_mnemonic obj_translator Qt6::Widgets Httrack::httrack ENV QT_QPA_PLATFORM=offscreen)
HTTRAQT_ADD_TEST(systemproxy LIBS obj_systemproxy Qt6::Core)
HTTRAQT_ADD_TEST(mirrorend LIBS obj_mirrorend obj_translator Qt6::Widgets Httrack::httrack PROPERTIES TIMEOUT 120)
HTTRAQT_ADD_TEST(urllogin LIBS obj_urllogin Qt6::Core Httrack::httrack)
HTTRAQT_ADD_TEST(progresstext LIBS obj_progresstext obj_translator Qt6::Widgets Httrack::httrack)
HTTRAQT_ADD_TEST(enginelog LIBS obj_enginelog Qt6::Core Httrack::httrack)

HTTRAQT_ADD_TEST(resourcedirs LIBS obj_resourcedirs Qt6::Core)
IF(EXISTS "${HTTRACK_HTMLDIR}/index.html")
    HTTRAQT_ADD_TEST(help_anchors EXE resourcedirs ARGS "${HTTRACK_HTMLDIR}")
ELSE()
    MESSAGE(WARNING "No ${HTTRACK_HTMLDIR}/index.html: the help_anchors test does not run")
ENDIF()

HTTRAQT_ADD_TEST(qtcatalog LIBS obj_qtcatalog Qt6::Core)
HTTRAQT_ADD_TEST(projectfiles LIBS obj_projectfiles Qt6::Core HOME projectfiles)
IF(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    # Without statx, so CI kernels also run the name_to_handle_at fallback.
    ADD_EXECUTABLE(projectfiles_nostatx_test tests/projectfiles_test.cpp ${MAIN_DIR}/projectfiles.cpp)
    TARGET_COMPILE_DEFINITIONS(projectfiles_nostatx_test PRIVATE HTTRAQT_NO_STATX_MNT_ID)
    TARGET_LINK_LIBRARIES(projectfiles_nostatx_test Qt6::Core)
    HTTRAQT_ADD_TEST(projectfiles_nostatx EXE projectfiles_nostatx HOME projectfiles_nostatx)
ENDIF()
HTTRAQT_ADD_TEST(engineinfo LIBS obj_engineinfo Qt6::Core Httrack::httrack)
# A release tarball has no .github/ folder.
IF(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/.github/ISSUE_TEMPLATE/bug.yml)
    HTTRAQT_ADD_TEST(bugreport LIBS obj_engineinfo Qt6::Core Httrack::httrack ARGS ${CMAKE_CURRENT_SOURCE_DIR}/.github/ISSUE_TEMPLATE/bug.yml)
ENDIF()
HTTRAQT_ADD_TEST(loginbundle LIBS obj_loginbundle obj_projectfiles obj_scanrules Qt6::Network Httrack::httrack)
HTTRAQT_ADD_TEST(relogin LIBS obj_relogin Qt6::Core)
# A loadable backend for the loader checks. FAKE_BL_MODE picks what its entry point returns.
ADD_LIBRARY(fakebrowserlogin MODULE tests/fakebrowserlogin.cpp)
TARGET_LINK_LIBRARIES(fakebrowserlogin PRIVATE Qt6::Core)
# A unique symbol, which a Debug build gets from std::map, makes dlclose() keep the library.
IF(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    TARGET_COMPILE_OPTIONS(fakebrowserlogin PRIVATE -fno-gnu-unique)
ENDIF()
ADD_LIBRARY(fakebrowserlogin_noentry MODULE tests/fakebrowserlogin.cpp)
TARGET_LINK_LIBRARIES(fakebrowserlogin_noentry PRIVATE Qt6::Core)
TARGET_COMPILE_DEFINITIONS(fakebrowserlogin_noentry PRIVATE FAKE_BL_NO_ENTRY)
FOREACH(fake fakebrowserlogin fakebrowserlogin_noentry)
    # A backend never links libhttrack.
    TARGET_INCLUDE_DIRECTORIES(${fake} PRIVATE $<TARGET_PROPERTY:Httrack::httrack,INTERFACE_INCLUDE_DIRECTORIES>)
ENDFOREACH()
HTTRAQT_ADD_TEST(loginbackend LIBS obj_loginbackend obj_loginbundle obj_projectfiles obj_scanrules Qt6::Widgets Qt6::Network
    Httrack::httrack ENV QT_QPA_PLATFORM=offscreen)
TARGET_COMPILE_DEFINITIONS(loginbackend_test PRIVATE FAKE_LOGIN_LIBRARY="$<TARGET_FILE:fakebrowserlogin>"
    FAKE_NO_ENTRY_LIBRARY="$<TARGET_FILE:fakebrowserlogin_noentry>")
ADD_DEPENDENCIES(loginbackend_test fakebrowserlogin fakebrowserlogin_noentry)
HTTRAQT_ADD_TEST(scanrules LIBS obj_scanrules Qt6::Core Httrack::httrack)
HTTRAQT_ADD_TEST(liveedit LIBS obj_liveedit obj_options obj_acceptrows obj_proxyfield obj_scanrules Qt6::Widgets Httrack::httrack)

HTTRAQT_ADD_TEST(keepawake LIBS keepawake Qt6::Core PROPERTIES SKIP_RETURN_CODE 77)
IF(UNIX AND NOT APPLE)
    FIND_PROGRAM(DBUS_RUN_SESSION dbus-run-session)

    IF(DBUS_RUN_SESSION)
        FOREACH(desktop gnome pm)
            # A dead system bus makes logind fail, so the PowerManagement fallback runs.
            HTTRAQT_ADD_TEST(keepawake_${desktop} COMMAND ${DBUS_RUN_SESSION} -- $<TARGET_FILE:keepawake_test> ${desktop}
                ENV "DBUS_SYSTEM_BUS_ADDRESS=unix:path=/nonexistent")
        ENDFOREACH()
    ELSE()
        MESSAGE(STATUS "dbus-run-session not found: the keepawake_gnome and keepawake_pm tests are off")
    ENDIF()
ENDIF()

# The options dialog needs the main window, so this test links the whole app.
HTTRAQT_ADD_TEST(optionsdialog APP LIBS Qt6::Test HOME optionsdialog ENV QT_QPA_PLATFORM=offscreen ${TEST_C_LOCALE}
    PROPERTIES TIMEOUT 120)
HTTRAQT_ADD_TEST(optionsfocus APP LIBS Qt6::Test HOME optionsfocus ENV QT_QPA_PLATFORM=offscreen ${TEST_C_LOCALE}
    PROPERTIES TIMEOUT 120)
HTTRAQT_ADD_TEST(tooltip APP HOME tooltip ENV QT_QPA_PLATFORM=offscreen ${TEST_C_LOCALE})

# Each of these runs the whole main window against a private home.
# One name per line, in alphabetical order, so that parallel PRs do not conflict.
FOREACH(t
    a11ycontrast
    a11ynames
    a11ykeys
    actionpage
    addurllogin
    altletters
    announce
    buildoptions
    closewindow
    deleteproject
    dialogfocus
    dialogfree
    endoptions
    endpage
    endtitle
    f1help
    firstrun
    foldericon
    langfallback
    langswitch
    linkwizard
    loginhost
    logoptions
    mainwindow
    menus
    optfiles
    pageaccessors
    pathdrops
    pausebutton
    pausewizard
    progresspage
    progressrefresh
    progresstimer
    questionalert
    resetdefaults
    schedule
    settingsimport
    skipbutton
    startwait
    stopagain
    stopearly
    transfersmenu
    transfertable
    treeopen
    treepane
    typecheck
    uitranslate
    urlbox_plaintext
    urllist
    waitend
    winsock
    wizarddiscard
    wizardflow
)
    HTTRAQT_ADD_TEST(${t} APP HOME ${t} ENV QT_QPA_PLATFORM=offscreen ${TEST_C_LOCALE} PROPERTIES TIMEOUT 120)
ENDFOREACH()
# A test has no app bundle, so it gives the macOS code the icon from the source tree.
IF(APPLE)
    TARGET_COMPILE_DEFINITIONS(foldericon_test PRIVATE HTTRAQT_TEST_ICNS="${PROJECT_SOURCE_DIR}/distribution/macos/HTTraQt.icns")
ENDIF()
# A screen wider than the window's minimum, so that the saved size is not clamped.
HTTRAQT_ADD_TEST(windowstate APP HOME windowstate ENV QT_QPA_PLATFORM=offscreen:configfile=screen768.json
    PROPERTIES TIMEOUT 120 WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/tests)
TARGET_COMPILE_DEFINITIONS(uitranslate_test PRIVATE UI_SOURCES="${CMAKE_CURRENT_SOURCE_DIR}/sources")
# German too, because a word French shares with English hides there.
HTTRAQT_ADD_TEST(uitranslate_de EXE uitranslate ARGS Deutsch HOME uitranslate_de
    ENV QT_QPA_PLATFORM=offscreen ${TEST_C_LOCALE} PROPERTIES TIMEOUT 120)
FOREACH(m escape tray)
    HTTRAQT_ADD_TEST(closewindow_${m} EXE closewindow ARGS ${m} HOME closewindow_${m}
        ENV QT_QPA_PLATFORM=offscreen ${TEST_C_LOCALE} PROPERTIES TIMEOUT 120)
ENDFOREACH()
TARGET_LINK_LIBRARIES(treepane_test Qt6::Test) # real key presses
TARGET_LINK_LIBRARIES(mainwindow_test Qt6::Test)
TARGET_LINK_LIBRARIES(menus_test Qt6::Test)
TARGET_LINK_LIBRARIES(treeopen_test Qt6::Test)
TARGET_LINK_LIBRARIES(dialogfocus_test Qt6::Test)
TARGET_LINK_LIBRARIES(a11ykeys_test Qt6::Test)
TARGET_LINK_LIBRARIES(urlbox_plaintext_test Qt6::Test)
IF(WIN32)
    TARGET_LINK_LIBRARIES(winsock_test ws2_32) # the test checks Winsock is not started before the mirror
ENDIF()
# A TSan build fails these tests on a race with our code on both sides.
IF(CMAKE_CXX_FLAGS MATCHES "-fsanitize=thread")
    FIND_PACKAGE(Python3 REQUIRED COMPONENTS Interpreter)
    SET(TSAN_WRAP ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/tsan_check.py --)
    HTTRAQT_ADD_TEST(enginerace APP HOME enginerace WRAP ${TSAN_WRAP} ENV QT_QPA_PLATFORM=offscreen ${TEST_C_LOCALE}
        PROPERTIES TIMEOUT 300 LABELS tsan)
    HTTRAQT_ADD_TEST(enginerace_ended EXE enginerace ARGS ended HOME enginerace_ended WRAP ${TSAN_WRAP}
        ENV QT_QPA_PLATFORM=offscreen ${TEST_C_LOCALE} PROPERTIES TIMEOUT 120 LABELS tsan)
ENDIF()
HTTRAQT_ADD_TEST(langfallback_empty EXE langfallback ARGS empty HOME langfallback_empty
    ENV QT_QPA_PLATFORM=offscreen PROPERTIES TIMEOUT 120)
# Scale 2, so the test sees whether the @2x banner loads.
HTTRAQT_ADD_TEST(mainwindow_start EXE mainwindow ARGS start HOME mainwindow_start
    ENV QT_QPA_PLATFORM=offscreen QT_SCALE_FACTOR=2 PROPERTIES TIMEOUT 120)

IF(NOT WIN32)
    HTTRAQT_ADD_TEST(savefail APP HOME savefail ENV QT_QPA_PLATFORM=offscreen)
ENDIF()

# Qt splits the platform argument at each colon, so a Windows drive letter cannot be in it.
SET(FONT_TEST_ENV QT_QPA_PLATFORM=offscreen:configfile=screen768.json QT_FORCE_STDERR_LOGGING=1 ${TEST_C_LOCALE})
IF(WIN32)
    # Without a font folder, the offscreen platform on Windows draws every letter as a square box.
    FILE(TO_CMAKE_PATH "$ENV{SystemRoot}/Fonts" FONT_TEST_FONTS)
    LIST(APPEND FONT_TEST_ENV "QT_QPA_FONTDIR=${FONT_TEST_FONTS}")
ENDIF()
HTTRAQT_ADD_TEST(fontsize APP HOME fontsize ENV ${FONT_TEST_ENV} PROPERTIES WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/tests)
HTTRAQT_ADD_TEST(fontsize_de EXE fontsize ARGS Deutsch HOME fontsize_de ENV ${FONT_TEST_ENV}
    PROPERTIES WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/tests)

FOREACH(mode refuse hostport login file intranet bundle userdef rules rulesmany roothts profile profileok)
    HTTRAQT_ADD_TEST(launchcheck_${mode} EXE launchcheck ARGS ${mode} APP HOME launchcheck-${mode}
        ENV QT_QPA_PLATFORM=offscreen:configfile=screen1024.json ${TEST_C_LOCALE}
        PROPERTIES WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/tests)
ENDFOREACH()

SET(HTTRACK_BROWSERLOGIN_DIR "" CACHE PATH "httrack's tests/browserlogin folder, for the loginflow and blsuite tests")
SET(HTTRAQT_BLSUITE_WEBVIEW2 "" CACHE FILEPATH "WhttBrowserLogin.dll with the test table, for the blsuite_webview2 tests")
FIND_PACKAGE(Python3 COMPONENTS Interpreter)

IF(HTTRAQT_LOGIN_BROWSER_BUILT)
    HTTRAQT_ADD_TEST(loginbrowser LIBS obj_browserlogin obj_loginbundle obj_projectfiles obj_scanrules Qt6::WebEngineWidgets Httrack::httrack)

    # Only this copy of the backend has the test table, so the app never exports it.
    ADD_LIBRARY(obj_qtbrowserlogin_test OBJECT ${MAIN_DIR}/qtbrowserlogin.cpp ${MAIN_DIR}/qtbrowserlogin_filterblock.cpp)
    TARGET_LINK_LIBRARIES(obj_qtbrowserlogin_test PRIVATE Qt6::WebEngineWidgets Httrack::httrack)
    HTTRAQT_ADD_TEST(qtbrowserlogin LIBS obj_qtbrowserlogin_test obj_loginbundle obj_projectfiles obj_scanrules
        Qt6::WebEngineWidgets Qt6::Test Httrack::httrack PROPERTIES TIMEOUT 300)
    # A test that ends the application runs in its own process.
    SET(qtbrowserlogin_modes qtbrowserlogin_run_exit qtbrowserlogin_quit qtbrowserlogin_quit_in_callback
        qtbrowserlogin_quit_in_forget qtbrowserlogin_quit_in_alert qtbrowserlogin_quit_while_open
        qtbrowserlogin_absent_runtime)
    HTTRAQT_ADD_TEST(qtbrowserlogin_run_exit EXE qtbrowserlogin ARGS --run-exit PROPERTIES TIMEOUT 120)
    HTTRAQT_ADD_TEST(qtbrowserlogin_quit EXE qtbrowserlogin ARGS --quit PROPERTIES TIMEOUT 120)
    HTTRAQT_ADD_TEST(qtbrowserlogin_quit_in_callback EXE qtbrowserlogin ARGS --quit-in-callback PROPERTIES TIMEOUT 120)
    HTTRAQT_ADD_TEST(qtbrowserlogin_quit_in_forget EXE qtbrowserlogin ARGS --quit-in-forget PROPERTIES TIMEOUT 120)
    HTTRAQT_ADD_TEST(qtbrowserlogin_quit_in_alert EXE qtbrowserlogin ARGS --quit-in-alert PROPERTIES TIMEOUT 120)
    HTTRAQT_ADD_TEST(qtbrowserlogin_quit_while_open EXE qtbrowserlogin ARGS --quit-while-open PROPERTIES TIMEOUT 120)
    HTTRAQT_ADD_TEST(qtbrowserlogin_absent_runtime EXE qtbrowserlogin ARGS --absent-runtime PROPERTIES TIMEOUT 120)
    IF(NOT APPLE)
        # macOS runs every test through the event filters already.
        HTTRAQT_ADD_TEST(qtbrowserlogin_filter EXE qtbrowserlogin ARGS --filter-block PROPERTIES TIMEOUT 120)
        LIST(APPEND qtbrowserlogin_modes qtbrowserlogin_filter)
    ENDIF()
    IF(UNIX AND NOT APPLE)
        # Offscreen has no foreign windows, so this one runs on xcb under a virtual X server.
        HTTRAQT_ADD_TEST(qtbrowserlogin_foreign_xcb COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/tests/xcb_run.sh
            $<TARGET_FILE:qtbrowserlogin_test> --foreign-parent PROPERTIES TIMEOUT 120 SKIP_RETURN_CODE 77)
        LIST(APPEND qtbrowserlogin_modes qtbrowserlogin_foreign_xcb)
    ENDIF()
    FOREACH(target obj_qtbrowserlogin_test qtbrowserlogin_test)
        TARGET_COMPILE_DEFINITIONS(${target} PRIVATE HTS_BROWSER_LOGIN_TEST)
        TARGET_INCLUDE_DIRECTORIES(${target} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests/browserlogin)
    ENDFOREACH()

    IF(NOT APPLE)
        SET_TESTS_PROPERTIES(loginbrowser qtbrowserlogin ${qtbrowserlogin_modes} PROPERTIES
            ENVIRONMENT QT_QPA_PLATFORM=offscreen)
    ENDIF()

    HTTRAQT_ADD_TEST(reloginclear APP HOME reloginclear ENV QT_QPA_PLATFORM=offscreen ${TEST_C_LOCALE}
        PROPERTIES TIMEOUT 300)

    IF(NOT EXISTS "${HTTRACK_BROWSERLOGIN_DIR}/blserver.py")
        MESSAGE(WARNING "No blserver.py in HTTRACK_BROWSERLOGIN_DIR: the loginflow tests do not run")
    ELSEIF(NOT Python3_Interpreter_FOUND)
        MESSAGE(WARNING "No Python 3 interpreter: the loginflow tests do not run")
    ENDIF()
    FOREACH(mode login nologin nodisk https)
        HTTRAQT_ADD_TEST(loginflow_${mode} EXE loginflow ARGS ${mode} "${HTTRACK_BROWSERLOGIN_DIR}" "${Python3_EXECUTABLE}"
            APP HOME loginflow_${mode}
            ENV QT_QPA_PLATFORM=offscreen ${TEST_C_LOCALE} PROPERTIES TIMEOUT 300 SKIP_RETURN_CODE 77)
    ENDFOREACH()

    # The tests that open a web page. The sanitizer job runs them apart, see build.yml.
    SET_TESTS_PROPERTIES(addurllogin fontsize fontsize_de loginbrowser loginflow_https loginflow_login loginflow_nodisk loginflow_nologin
        reloginclear qtbrowserlogin ${qtbrowserlogin_modes}
        PROPERTIES LABELS webengine)
ENDIF()

# httrack's conformance suite, built from the httrack clone rather than a copy.
IF(HTTRAQT_LOGIN_BROWSER_BUILT OR HTTRAQT_BLSUITE_WEBVIEW2)
    IF(NOT EXISTS "${HTTRACK_BROWSERLOGIN_DIR}/blsuite.c")
        MESSAGE(WARNING "No blsuite.c in HTTRACK_BROWSERLOGIN_DIR: the blsuite tests do not run")
    ELSEIF(NOT Python3_Interpreter_FOUND)
        MESSAGE(WARNING "No Python 3 interpreter: the blsuite tests do not run")
    ELSE()
        FIND_PACKAGE(Threads REQUIRED)
        ADD_LIBRARY(obj_blsuite OBJECT ${HTTRACK_BROWSERLOGIN_DIR}/blsuite.c)
        TARGET_LINK_LIBRARIES(obj_blsuite PUBLIC Httrack::httrack Threads::Threads)
        TARGET_INCLUDE_DIRECTORIES(obj_blsuite PUBLIC ${HTTRACK_BROWSERLOGIN_DIR})
        # httrack owns this file, so its warnings are reported there rather than failing our build.
        SET_TARGET_PROPERTIES(obj_blsuite PROPERTIES COMPILE_WARNING_AS_ERROR OFF)
        SET(blsuite_args "${HTTRACK_BROWSERLOGIN_DIR}" "${Python3_EXECUTABLE}")
        # exit_watch fails a hang at exit long before the ctest timeout.
        SET(blsuite_watch WRAP ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/exit_watch.py "^(PASS|FAIL) summary:" --)
        IF(HTTRAQT_LOGIN_BROWSER_BUILT)
            HTTRAQT_ADD_TEST(blsuite_qt EXE blsuite ARGS ${blsuite_args} HOME blsuite_qt ${blsuite_watch}
                LIBS obj_blsuite obj_qtbrowserlogin_test obj_loginbundle obj_projectfiles obj_scanrules Qt6::WebEngineWidgets
                Httrack::httrack PROPERTIES TIMEOUT 1200)
            HTTRAQT_ADD_TEST(blsuite_qt_absent EXE blsuite ARGS ${blsuite_args} --absent-leg HOME blsuite_qt_absent ${blsuite_watch}
                PROPERTIES TIMEOUT 300)
            SET(blsuite_qt_tests blsuite_qt blsuite_qt_absent)
            SET_TESTS_PROPERTIES(${blsuite_qt_tests} PROPERTIES LABELS webengine)
            IF(NOT APPLE)
                SET_TESTS_PROPERTIES(${blsuite_qt_tests} PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;${TEST_C_LOCALE}")
            ENDIF()
        ENDIF()
        IF(HTTRAQT_BLSUITE_WEBVIEW2)
            # The windows platform, not offscreen, so COM starts as it does in the app.
            SET(wv2_args ${blsuite_args} --backend "${HTTRAQT_BLSUITE_WEBVIEW2}")
            HTTRAQT_ADD_TEST(blsuite_webview2 EXE blsuite ARGS ${wv2_args} HOME blsuite_webview2 ${blsuite_watch} ENV ${TEST_C_LOCALE}
                LIBS obj_blsuite Qt6::Widgets Httrack::httrack PROPERTIES TIMEOUT 1200)
            HTTRAQT_ADD_TEST(blsuite_webview2_absent EXE blsuite ARGS ${wv2_args} --absent-leg HOME blsuite_webview2_absent ${blsuite_watch}
                ENV ${TEST_C_LOCALE} PROPERTIES TIMEOUT 300)
            SET_TESTS_PROPERTIES(blsuite_webview2 blsuite_webview2_absent PROPERTIES LABELS webengine) # they open a browser
        ENDIF()
        TARGET_COMPILE_DEFINITIONS(blsuite_test PRIVATE HTS_BROWSER_LOGIN_TEST)
        IF(WIN32)
            TARGET_LINK_LIBRARIES(blsuite_test shell32)
        ENDIF()
    ENDIF()
ENDIF()

FOREACH(saved off on)
    HTTRAQT_ADD_TEST(endnotice_${saved} EXE endnotice ARGS ${saved} APP HOME endnotice-${saved} ENV QT_QPA_PLATFORM=offscreen ${TEST_C_LOCALE})
ENDFOREACH()

FIND_PACKAGE(Python3 COMPONENTS Interpreter)
IF(Python3_Interpreter_FOUND)
    HTTRAQT_ADD_TEST(smoke_mirror COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/smoke_mirror.py
        $<TARGET_FILE:${CMAKE_PROJECT_NAME}> HOME smoke_mirror ENV QT_QPA_PLATFORM=offscreen
        PROPERTIES TIMEOUT 900)
    HTTRAQT_ADD_TEST(crashreport COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/crashreport_test.py
        $<TARGET_FILE:${CMAKE_PROJECT_NAME}> HOME crashreport PROPERTIES TIMEOUT 600)
    HTTRAQT_ADD_TEST(prune_locales COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/prune_locales_test.py)
    HTTRAQT_ADD_TEST(whatsnew COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/whatsnew_test.py)
    HTTRAQT_ADD_TEST(exit_watch COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/exit_watch_test.py)
    # A distro tarball leaves out .github, which this test reads.
    IF(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/.github/workflows)
        HTTRAQT_ADD_TEST(release_assets COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/release_assets_test.py)
    ENDIF()
    FIND_PACKAGE(Git)
    IF(GIT_FOUND)
        HTTRAQT_ADD_TEST(gen_reuse_toml COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/gen_reuse_toml_test.py)
    ELSE()
        MESSAGE(STATUS "No git: the gen_reuse_toml test does not run")
    ENDIF()
ELSE()
    MESSAGE(WARNING "No Python 3 interpreter: the smoke_mirror and prune_locales tests do not run")
ENDIF()
HTTRAQT_ADD_TEST(cmdline COMMAND ${CMAKE_COMMAND} -DAPP=$<TARGET_FILE:${CMAKE_PROJECT_NAME}> -DVERSION=${HTTRAQT_VERSION}
    "-DLABEL=${HTTRAQT_VERSION_LABEL}"
    -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/cmdline.cmake HOME cmdline ENV QT_QPA_PLATFORM=offscreen)
HTTRAQT_ADD_TEST(asprintf_result COMMAND ${CMAKE_COMMAND} -DSRC=${CMAKE_CURRENT_SOURCE_DIR} -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/asprintf_result.cmake)
HTTRAQT_ADD_TEST(singleshot_context COMMAND ${CMAKE_COMMAND} -DSRC=${CMAKE_CURRENT_SOURCE_DIR} -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/singleshot_context.cmake)
# These check files a distro tarball may leave out, so they run only when those files exist.
IF(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/debian/changelog)
    HTTRAQT_ADD_TEST(version_sync COMMAND ${CMAKE_COMMAND} -DSRC=${CMAKE_CURRENT_SOURCE_DIR} -DVERSION=${PROJECT_VERSION}
        -DTMP=${CMAKE_CURRENT_BINARY_DIR}/version_sync "-DGIT=${GIT_EXECUTABLE}" -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/version_sync.cmake)
ENDIF()
IF(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/.github/workflows)
    HTTRAQT_ADD_TEST(selfhosted_routing COMMAND ${CMAKE_COMMAND} -DSRC=${CMAKE_CURRENT_SOURCE_DIR}
        -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/selfhosted_routing.cmake)
ENDIF()

IF(HTTRAQT_WK_BACKEND_BUILT)
    # The backend's own checks, compiled into the test with its source. An empty pin trusts no server.
    ADD_EXECUTABLE(wkbrowserlogin_test tests/wkbrowserlogin_test.mm)
    HTTRAQT_WK_OPTIONS(wkbrowserlogin_test)
    FILE(WRITE ${CMAKE_CURRENT_BINARY_DIR}/wkunit/wktestpin.h "#define HTS_BL_TEST_CERT_SHA256 \"\"\n")
    TARGET_INCLUDE_DIRECTORIES(wkbrowserlogin_test PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/wkunit)
    HTTRAQT_ADD_TEST(wkbrowserlogin COMMAND $<TARGET_FILE:wkbrowserlogin_test> HOME wkbrowserlogin PROPERTIES TIMEOUT 300)
    SET(wk_test_targets wkbrowserlogin_test)

    # httrack's tests/browserlogin, for the conformance suite. Only this test copy has the test table.
    IF(HTTRACK_BROWSERLOGIN_DIR)
        # The test copy pins the suite's certificate, compiled in so no shipped build can be told to trust it.
        FIND_PROGRAM(OPENSSL_PROGRAM openssl REQUIRED)
        SET(der ${CMAKE_CURRENT_BINARY_DIR}/blsuite-testcert.der)
        EXECUTE_PROCESS(COMMAND ${OPENSSL_PROGRAM} x509 -in ${HTTRACK_BROWSERLOGIN_DIR}/testcert.pem -outform DER -out ${der}
            RESULT_VARIABLE rc)
        IF(NOT rc EQUAL 0)
            MESSAGE(FATAL_ERROR "openssl could not read ${HTTRACK_BROWSERLOGIN_DIR}/testcert.pem")
        ENDIF()
        FILE(SHA256 ${der} pin)
        STRING(TOUPPER ${pin} pin)
        FILE(WRITE ${CMAKE_CURRENT_BINARY_DIR}/wktest/wktestpin.h "#define HTS_BL_TEST_CERT_SHA256 \"${pin}\"\n")
        SET_PROPERTY(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${HTTRACK_BROWSERLOGIN_DIR}/testcert.pem)
        MESSAGE(STATUS "Browser-login test certificate SHA-256: ${pin}")

        HTTRAQT_WK_BACKEND(htsbrowserlogin-wk-test _hts_browser_login_get _hts_browser_login_get_test)
        TARGET_INCLUDE_DIRECTORIES(htsbrowserlogin-wk-test PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/wktest)
        LIST(APPEND wk_test_targets htsbrowserlogin-wk-test)

        ADD_EXECUTABLE(wkblsuite tests/wkblsuite.mm ${HTTRACK_BROWSERLOGIN_DIR}/blsuite.c)
        TARGET_INCLUDE_DIRECTORIES(wkblsuite PRIVATE ${HTTRACK_BROWSERLOGIN_DIR} ${HTTRACK_HEADER_DIRS})
        TARGET_COMPILE_OPTIONS(wkblsuite PRIVATE $<$<COMPILE_LANGUAGE:OBJCXX>:-fobjc-arc>)
        TARGET_LINK_LIBRARIES(wkblsuite PRIVATE "-framework AppKit")
        ADD_DEPENDENCIES(wkblsuite htsbrowserlogin-wk-test)
    ENDIF()

    FOREACH(target ${wk_test_targets})
        TARGET_COMPILE_DEFINITIONS(${target} PRIVATE HTS_BROWSER_LOGIN_TEST)
        TARGET_INCLUDE_DIRECTORIES(${target} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests/browserlogin)
    ENDFOREACH()
ENDIF()
ENDIF() # BUILD_TESTING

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
# Win32 configuration
IF(WIN32)
    IF(NOT MSVC)
        SET(CMAKE_EXE_LINKER_FLAGS "-Wl,--enable-runtime-pseudo-reloc" CACHE STRING "" FORCE)
        SET(CMAKE_SHARED_LINKER_FLAGS "-Wl,--enable-runtime-pseudo-reloc -Wl,--export-all-symbols" CACHE STRING "" FORCE)
    ENDIF()
ENDIF()

IF(UNIX AND NOT APPLE)
    INCLUDE(GNUInstallDirs)
    INSTALL(PROGRAMS "${CMAKE_CURRENT_BINARY_DIR}/httraqt" DESTINATION ${CMAKE_INSTALL_BINDIR} COMPONENT applications)
    INSTALL(DIRECTORY "${PROJECT_SOURCE_DIR}/icons" DESTINATION ${CMAKE_INSTALL_DATADIR} FILES_MATCHING PATTERN "*.*")
    INSTALL(FILES "${PROJECT_SOURCE_DIR}/desktop/httraqt.desktop"
        DESTINATION ${CMAKE_INSTALL_DATADIR}/applications
        PERMISSIONS OWNER_READ GROUP_READ WORLD_READ)
    INSTALL(FILES "${PROJECT_SOURCE_DIR}/desktop/httraqt-mime.xml"
        DESTINATION ${CMAKE_INSTALL_DATADIR}/mime/packages
        RENAME httraqt.xml
        PERMISSIONS OWNER_READ GROUP_READ WORLD_READ)
    INSTALL(FILES "${PROJECT_SOURCE_DIR}/desktop/httraqt.metainfo.xml"
        DESTINATION ${CMAKE_INSTALL_DATADIR}/metainfo
        RENAME io.github.xroche.httraqt.metainfo.xml
        PERMISSIONS OWNER_READ GROUP_READ WORLD_READ)
    INSTALL(FILES "${PROJECT_SOURCE_DIR}/man/httraqt.1" DESTINATION ${CMAKE_INSTALL_MANDIR}/man1)
    INSTALL(FILES "${PROJECT_SOURCE_DIR}/NEWS.md" DESTINATION ${CMAKE_INSTALL_DOCDIR})
ENDIF()


