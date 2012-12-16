IF(WIN32)
    CMAKE_MINIMUM_REQUIRED(VERSION 2.8.4)
ELSE()
    CMAKE_MINIMUM_REQUIRED(VERSION 2.6.0)
ENDIF()

SET(
    CMAKE_USER_MAKE_RULES_OVERRIDE
    "${CMAKE_SOURCE_DIR}/cmake/default_cflags.cmake"
)
SET(
    CMAKE_USER_MAKE_RULES_OVERRIDE_CXX
    "${CMAKE_SOURCE_DIR}/cmake/default_cxxflags.cmake"
)

PROJECT(httraqt)

MESSAGE("Project root directory: " ${PROJECT_SOURCE_DIR})
MESSAGE("Project binary directory: " ${PROJECT_BINARY_DIR})
 
# This forces Visual Studio 2008 SP1 to actually link to the versions of the
# libraries it ships with!  It's harmless on other platforms.
ADD_DEFINITIONS(-D_BIND_TO_CURRENT_VCLIBS_VERSION=1)

# IF(DEBUG_CLI)
#     ADD_DEFINITIONS(-DDEBUG_CLI)
# ENDIF(DEBUG_CLI)

# ENABLE_TESTING()

# An undocumented side-effect of CONFIGURE_FILE() is that it makes
# the whole project depend on the file we are parsing / copying.
CONFIGURE_FILE(
    "${PROJECT_SOURCE_DIR}/sources/version.h"
    "${PROJECT_BINARY_DIR}/sources/.version.h" COPYONLY
)

# Prevent this leftover from old builds to be used in favour
# of the one in ${PROJECT_SOURCE_DIR}
IF(NOT "${PROJECT_BINARY_DIR}" STREQUAL "${PROJECT_SOURCE_DIR}")
    FILE(REMOVE "${PROJECT_BINARY_DIR}/sources/version.h")
ENDIF()

# Extract VERSION and VERSION_QUAD from version.h
FILE(READ "${PROJECT_SOURCE_DIR}/sources/version.h" version_h_contents)
STRING(
    REGEX REPLACE
    ".*#define[ \\t]+VERSION[ \\t]+\"([^\"]*)\".*"
    "\\1" VERSION "${version_h_contents}"
)
IF("${VERSION}" STREQUAL "${version_h_contents}")
    MESSAGE(FATAL_ERROR "Failed to extract VERSION from version.h")
ENDIF()

FIND_PACKAGE(Git)

INCLUDE(CheckIncludeFile)
INCLUDE(CheckIncludeFileCXX)
INCLUDE(TestCXXAcceptsFlag)
INCLUDE(cmake/version.cmake)
INCLUDE(cmake/FindPthreads.cmake)
INCLUDE(cmake/SetDefaultBuildType.cmake)
INCLUDE(cmake/SetDefaultGccFlags.cmake)
INCLUDE(cmake/CopyToBuildDir.cmake)
INCLUDE(cmake/LibToDLL.cmake)

# FIND_PACKAGE(httrack-dev REQUIRED)
FIND_PACKAGE(Qt4 REQUIRED)

INCLUDE(FindQt4)
# IF(NOT QT4_FOUND)
#     MESSAGE(
#         FATAL_ERROR "Qt4 could not be found. "
#         "If it's installed in a non-standard location, specify the path to qmake in QT_QMAKE_EXECUTABLE. "
#         "You can do it in interactive mode (ccmake instead of cmake) or using -DVAR=VAL syntax."
#     )
# ENDIF(NOT QT4_FOUND)

SET ( HTTRACK_INCLUDES_DIR "" )

IF(UNIX)
    SET ( HT_DIR "/usr/includes/httrack/" )
    IF(EXISTS "${HT_DIR}" AND IS_DIRECTORY "${HT_DIR}")
        SET ( HTTRACK_INCLUDES_DIR "${HT_DIR}" )
    ENDIF()

    SET ( HT_DIR "/usr/local/include/httrack/" )
    IF(EXISTS "${HT_DIR}" AND IS_DIRECTORY "${HT_DIR}")
        SET ( HTTRACK_INCLUDES_DIR "${HT_DIR}" )
    ENDIF()

    IF( NOT HTTRACK_INCLUDES_DIR )
        MESSAGE(FATAL_ERROR "Please install the httrack package and try again")
#         RETURN()
    ENDIF()

    MESSAGE("httrack header directory found: " ${HTTRACK_INCLUDES_DIR})

#     FIND_LIBRARY(
#         HTTRACK_LIBRARY NAMES httrack libhttrack.lib
#         PATHS /usr/local/lib /usr/lib
#         HINTS ${jpeg_dirs1} ${jpeg_dirs2} ${STAGING_LIBS_DIR}
#         DOC "Path to jpeg library."
#     )
#     IF(NOT HTTRACK_LIBRARY)
#         MESSAGE(
#             FATAL_ERROR
#             "Could not find httrack library.\n"
#             "You may need to install a package named libhttrack-dev or similarly."
#         )
#     ENDIF()
    
    EXEC_PROGRAM(cat ARGS /proc/cpuinfo | grep 'model name' | sed -e 's/.*: //' | wc -l
                OUTPUT_VARIABLE CPU_NUMBER)
    SET(CPU_NUMBER "${CPU_NUMBER}")

    MESSAGE("Detected CPU number = " ${CPU_NUMBER})
ENDIF()

#same should be implemented for win
IF(WIN32)
#     FIND_PATH(
#         DEPS_BUILD_DIR build-qt.bat
#         HINTS "${build_outer_dir}/httraqt-deps-build"
#         DOC "Build directory for HTTraQt dependencies."
#     )
#     IF(NOT DEPS_BUILD_DIR)
#         MESSAGE(
#             FATAL_ERROR "The build directory for HTTraQt dependencies could not be found! "
#             "You can specify it manually in DEPS_BUILD_DIR variable. Make sure you build the dependencies first!"
#         )
#     ENDIF()
#     SET(STAGING_LIBS_DIR "${DEPS_BUILD_DIR}/staging/libs")
#...
    IF (NOT EXISTS "${QT_QMAKE_EXECUTABLE}")
        FILE(GLOB qt_dirs1 "${build_outer_dir}/qt-win-*-4.[0-9]*")
        FILE(GLOB qt_dirs2 "${build_outer_dir}/qt-everywhere-*-4.[0-9]*")
        FILE(GLOB qt_dirs3 "${source_outer_dir}/qt-win-*-4.[0-9]*")
        FILE(GLOB qt_dirs4 "${source_outer_dir}/qt-everywhere-*-4.[0-9]*")
        FILE(GLOB qt_dirs5 "C:/Qt/4.*.*")
        FILE(GLOB qt_dirs6 "C:/Qt/20*/qt")
        FIND_PROGRAM(
            QT_QMAKE_EXECUTABLE qmake
            PATHS dummy_dir ${qt_dirs1} ${qt_dirs2} ${qt_dirs3}
            ${qt_dirs4} ${qt_dirs5} ${qt_dirs6}
            PATH_SUFFIXES bin
        )
    ENDIF()
ENDIF()

#SET(CMAKE_BUILD_TYPE Debug)
ST_SET_DEFAULT_BUILD_TYPE(Release)
IF(CMAKE_COMPILER_IS_GNUCC)
    ST_SET_DEFAULT_GCC_FLAGS()
ENDIF(CMAKE_COMPILER_IS_GNUCC)

## Compiler flags
IF(CMAKE_COMPILER_IS_GNUCXX)
    EXECUTE_PROCESS(COMMAND gcc -dumpversion OUTPUT_VARIABLE GCC_VERSION)
    IF(GCC_VERSION VERSION_GREATER 4.3 OR GCC_VERSION VERSION_EQUAL 4.3)
        SET (CMAKE_CXX_FLAGS "-std=c++0x ${CMAKE_CXX_FLAGS} -g -ftest-coverage -fprofile-arcs")
        MESSAGE(STATUS "GCC version greater 4.3, C++0x activated.")
    ELSE()
        MESSAGE(FATAL_ERROR "C++0x needed. Therefore a gcc compiler with a version higher than 4.3 is needed.")
        RETURN()
    ENDIF()
    
    SET(MAKEFLAGS ${MAKFLAGS} "-j${CPU_NUMBER}")
    #EXPORT(MAKE make ${MAKEFLAGS})

    EXEC_PROGRAM(alias ARGS make='make ${MAKEFLAGS}')
    
    EXECUTE_PROCESS (
      COMMAND alias make='make ${MAKEFLAGS}'
    )

#     export(MAKEFLAGS -j4)
#     option(build --j ${CPU_NUMBER})
#     SET(MAKEOPTS ${MAKEOPTS} -j${CPU_NUMBER})
#     MESSAGE("MAKEFLAGS =" ${MAKEFLAGS})
ENDIF()


IF(UNIX)
    FindPthreads()
    IF(PTHREADS_FOUND)
        ADD_DEFINITIONS(${PTHREADS_CFLAGS})
        LINK_LIBRARIES(${PTHREADS_LIBS})
    ELSE(PTHREADS_FOUND)
        MESSAGE(
            FATAL_ERROR
            "Could not detect threading flags.\n"
            "Try specifying them manually in PTHREADS_CFLAGS and PTHREADS_LIBS."
        )
    ENDIF(PTHREADS_FOUND)
ELSEIF(MINGW)
    ADD_DEFINITIONS(-mthreads)
    LINK_LIBRARIES(-mthreads)
ELSEIF(WIN32)
    ADD_DEFINITIONS(-DNOMINMAX)
ENDIF(UNIX)


# IF(DEBUG)
#     SET(CMAKE_BUILD_TYPE Debug)
# ELSE(DEBUG)
#     SET(CMAKE_BUILD_TYPE Release)
# ENDIF(DEBUG)

# IF(ADVDEBUG)
#     ADD_DEFINITIONS(-DADVDEBUG)
# ENDIF(ADVDEBUG)

CHECK_INCLUDE_FILE(stdint.h HAVE_STDINT_H)
IF(NOT HAVE_STDINT_H)
    CONFIGURE_FILE(compat/pstdint.h "${CMAKE_CURRENT_BINARY_DIR}/stdint.h" COPYONLY)
    INCLUDE_DIRECTORIES("${CMAKE_CURRENT_BINARY_DIR}")
ELSE(NOT HAVE_STDINT_H)
    FILE(REMOVE "${CMAKE_CURRENT_BINARY_DIR}/stdint.h")
ENDIF(NOT HAVE_STDINT_H)

ADD_DEFINITIONS(
    ${QT_DEFINITIONS} -DBOOST_MULTI_INDEX_DISABLE_SERIALIZATION
)

INCLUDE_DIRECTORIES(${QT_INCLUDES})
LINK_DIRECTORIES(${QT_LIBRARY_DIR})

IF(WIN32)
    LIST(
        APPEND EXTRA_LIBS "${QT_QTMAIN_LIBRARY}"
        winmm imm32 ws2_32 ole32 oleaut32 uuid gdi32 comdlg32 winspool
    )
ENDIF()

# Crash reporter, only Windows + MSVC supported for now.
# Must go before generating config.h, as ENABLE_CRASH_REPORTER
# goes in there.
IF(MSVC)
    OPTION(ENABLE_CRASH_REPORTER "Enable crash reporter (only for official builds)" OFF)
ENDIF(MSVC)


SET ( OBJECTS_DIR temp )
SET ( MOC_DIR temp )
SET ( UI_HEADERS_DIR temp )
SET ( UI_SOURCES_DIR temp )

#ADD_SUBDIRECTORY(sources/httrack)
ADD_SUBDIRECTORY(sources/main)
ADD_SUBDIRECTORY(sources/options)
ADD_SUBDIRECTORY(sources/icons)


INCLUDE_DIRECTORIES( ${HTTRACK_INCLUDES_DIR}  ${CMAKE_SOURCE_DIR} $(APP_SOURCES)/sources/options/includes $(APP_SOURCES)/sources/main/includes )
#include_directories( ${CMAKE_SOURCE_DIR} $(APP_SOURCES)/sources/options/includes $(APP_SOURCES)/sources/main/includes )

#QT4_WRAP_CPP(APP_HEADERS_MOC ${HTTRACK_HEADERS} ${MAIN_HEADERS} ${OPT_HEADERS} )
QT4_WRAP_CPP(APP_HEADERS_MOC ${MAIN_HEADERS} ${OPT_HEADERS} )
QT4_WRAP_UI(APP_FORMS_HEADERS ${MAIN_FORMS} ${OPT_FORMS})
QT4_ADD_RESOURCES(APP_RESOURCES_RCC ${APP_RESOURCES})

INCLUDE_DIRECTORIES( ${HTTRACK_INCLUDES_DIR} ${CMAKE_SOURCE_DIR} ${CMAKE_CURRENT_BINARY_DIR})
#INCLUDE_DIRECTORIES( ${CMAKE_SOURCE_DIR} ${CMAKE_CURRENT_BINARY_DIR})

#SET(QT_USE_QTNETWORK TRUE)
#SET(QT_USE_QTXML TRUE)

SOURCE_GROUP( "Generated Files" FILES
    ${MOC_FILES_CPP}
    ${APP_FORMS_HEADERS}
    ${APP_RESOURCES_RCC}
)

INCLUDE(${QT_USE_FILE})
ADD_DEFINITIONS(${QT_DEFINITIONS} -DQT_PROJECT)

ADD_EXECUTABLE(${CMAKE_PROJECT_NAME}
    ${APP_SOURCES} 
#    ${HTTRACK_SOURCES}
    ${MAIN_SOURCES}
    ${OPT_SOURCES}
    ${APP_HEADERS_MOC} 
    ${APP_FORMS_HEADERS} 
    ${APP_RESOURCES_RCC}
)

TARGET_LINK_LIBRARIES(${CMAKE_PROJECT_NAME} ${QT_LIBRARIES} httrack)
#TARGET_LINK_LIBRARIES(${CMAKE_PROJECT_NAME} ${QT_LIBRARIES} )

ADD_CUSTOM_TARGET (tags
    COMMAND  ctags -R -f tags ${CMAKE_SOURCE_DIR}/sources/main ${CMAKE_SOURCE_DIR}/sources/options
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
)

INCLUDE_DIRECTORIES(${CMAKE_CURRENT_BINARY_DIR})

# let CMake generate the version file using the version.h.in template
ADD_CUSTOM_TARGET(version
    ${CMAKE_COMMAND} 
#     -D GITCMD=${GIT_EXECUTABLE}
    -D PROJECT_NAME=${CMAKE_PROJECT_NAME}
    -D SRC=${CMAKE_SOURCE_DIR}/sources/version.h.in
    -D DST=${CMAKE_BINARY_DIR}/sources/version.h
    -P ${CMAKE_SOURCE_DIR}/cmake/version.cmake)

ADD_DEPENDENCIES(${CMAKE_PROJECT_NAME} version)


INSTALL(TARGETS ${CMAKE_PROJECT_NAME} RUNTIME DESTINATION bin)

# Source code packaging
SET(CPACK_CMAKE_GENERATOR "")
SET(CPACK_SOURCE_GENERATOR "TGZ")

SET(CPACK_SOURCE_PACKAGE_FILE_NAME "httraqt-${VERSION}")
SET(
    CPACK_SOURCE_IGNORE_FILES
    "/\\\\.svn/"
    "/\\\\.git/"
    "~$"
    "\\\\.pcs$"
#     "TODO.txt"
#     "CMakeLists.txt.user"
#     "/doxygen/"
    "${CMAKE_BINARY_DIR}"
)
# INCLUDE(CPack)

# Dummy test of CPack
# SET(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Test of packaging with cpack")
SET(CPACK_PACKAGE_VENDOR "KarboSoft")
SET(CPACK_INSTALL_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/PackageScript.cmake")

# Packaging
SET(CPACK_BUILD_CONFIG "Release_and_Debug")
SET(CPACK_PACKAGE_NAME ${CMAKE_PROJECT_NAME})
SET(CPACK_GENERATOR "DEB")
SET(CPACK_DEBIAN_PACKAGE_MAINTAINER "Eduard Kalinowski <eduard_kalinowski@yahoo.de>")
SET(CPACK_DEBIAN_PACKAGE_SECTION "network")
SET(CPACK_PACKAGE_DESCRIPTION_SUMMARY "HTTraQt GUI")
SET(CPACK_PACKAGE_DESCRIPTION "HTTraQt GUI")
#SET(CPACK_PACKAGE_DESCRIPTION_FILE "${CMAKE_SOURCE_DIR}/README")
#SET(CPACK_RESOURCE_FILE_LICENSE "${CMAKE_SOURCE_DIR}/COPYING")
#SET(CPACK_DEBIAN_PACKAGE_ARCHITECTURE "i386" )

string(TOLOWER "${CPACK_PACKAGE_NAME}" CPACK_PACKAGE_NAME_LOWERCASE)
find_program(DPKG_PROGRAM dpkg DOC "dpkg program of Debian-based systems")
if(DPKG_PROGRAM)
  execute_process(
    COMMAND ${DPKG_PROGRAM} --print-architecture
    OUTPUT_VARIABLE CPACK_DEBIAN_PACKAGE_ARCHITECTURE
    OUTPUT_STRIP_TRAILING_WHITESPACE
  )
  set(CPACK_PACKAGE_FILE_NAME
"${CPACK_PACKAGE_NAME_LOWERCASE}_${PROJECT_VERSION}-${PROJECT_VERSION_REVISION}_${CPACK_DEBIAN_PACKAGE_ARCHITECTURE}")

else(DPKG_PROGRAM)
  set(CPACK_PACKAGE_FILE_NAME
"${CPACK_PACKAGE_NAME_LOWERCASE}_${PROJECT_VERSION}-${PROJECT_VERSION_REVISION}_${CMAKE_SYSTEM_NAME}")
endif(DPKG_PROGRAM)

SET(CPACK_STRIP_FILES TRUE)
SET(CPACK_SOURCE_STRIP_FILES "")
SET(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)


EXECUTE_PROCESS (
  COMMAND date +"%d/%b/%Y"
  OUTPUT_VARIABLE BUILD_DATE
  OUTPUT_STRIP_TRAILING_WHITESPACE)
  
ADD_DEFINITIONS(-DBUILD_DATE=${BUILD_DATE})


# EXECUTE_PROCESS (
#     COMMAND ${CMAKE_PROJECT_NAME} describe --tags --match "${CMAKE_PROJECT_NAME}*"
#     OUTPUT_VARIABLE DESCRIBE_STRING
#     OUTPUT_STRIP_TRAILING_WHITESPACE)
# MESSAGE(STATUS ${CMAKE_PROJECT_NAME} " DESCRIBE_STRING=" ${DESCRIBE_STRING})

STRING(REGEX MATCH "([0-9]+\\.[0-9]+\\.[0-9]+).*" CPACK_DEBIAN_PACKAGE_VERSION "${DESCRIBE_STRING}")
SET(CPACK_PACKAGE_FILE_NAME ${CPACK_PACKAGE_NAME}-${CPACK_DEBIAN_PACKAGE_VERSION})
SET(CPACK_PACKAGE_FILE_NAME ${CPACK_PACKAGE_FILE_NAME}${FEATURE_STRING})
SET(CPACK_PACKAGE_FILE_NAME ${CPACK_PACKAGE_FILE_NAME}-${CPACK_DEBIAN_PACKAGE_ARCHITECTURE})

INCLUDE(CPack)


