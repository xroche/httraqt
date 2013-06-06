
PROJECT(httraqt)
 

# ENABLE_TESTING()
# configure a header file to pass some of the CMake settings
# to the source code

#cat README | grep -E  '^[0-9]+\.[0-9]+\.[0-9]+' | head -n 1
EXECUTE_PROCESS (
   COMMAND cat README
   COMMAND grep -E  "^[0-9]+\\.[0-9]+\\.[0-9]+"
   COMMAND head -n 1
   WORKING_DIRECTORY ${PROJECT_SOURCE_DIR}
   RESULT_VARIABLE HTTQTVERSION
   OUTPUT_VARIABLE DESCRIBE_STRING
   OUTPUT_STRIP_TRAILING_WHITESPACE)

# SET (GIT_CMD "/usr/bin/git")
# 
# EXECUTE_PROCESS (
#    COMMAND ${GIT_CMD} describe --tags --abbrev=4 HEAD
#   WORKING_DIRECTORY ${PROJECT_SOURCE_DIR}
#   RESULT_VARIABLE HTTQTVERSION
#   OUTPUT_VARIABLE DESCRIBE_STRING
#   OUTPUT_STRIP_TRAILING_WHITESPACE)
     
IF(NOT DESCRIBE_STRING)
        SET(DESCRIBE_STRING "no valid git tag for ${PROJECT_NAME} found")
ELSE()
        STRING(REGEX MATCH "([0-9]+\\.[0-9]+\\.[0-9]+)" VERSION "${DESCRIBE_STRING}" )
        IF (NOT VERSION)
                SET(DESCRIBE_STRING "no valid git tag ${PROJECT_NAME}-x.x.x found")
        ENDIF()
ENDIF()

MESSAGE("-- Version info: ${VERSION}") 

EXECUTE_PROCESS (
      COMMAND date +"%d %b %Y"
      COMMAND sed -e "s/\"//g"
      OUTPUT_VARIABLE BUILD_DATE
      OUTPUT_STRIP_TRAILING_WHITESPACE)

MESSAGE("-- Version build date: ${BUILD_DATE}")

configure_file (
  "${PROJECT_SOURCE_DIR}/sources/version.h.in"
  "${PROJECT_SOURCE_DIR}/sources/version.h" )



INCLUDE(CheckIncludeFile)
INCLUDE(CheckIncludeFileCXX)
INCLUDE(TestCXXAcceptsFlag)
include(CheckCXXCompilerFlag)
include(FindPkgConfig)

INCLUDE(cmake/LibFindMacros.cmake)
INCLUDE(cmake/FindPthreads.cmake)
INCLUDE(cmake/SetDefaultGccFlags.cmake)


#SET(QT3SUPPORT OFF)

   
FIND_PACKAGE(Qt4 REQUIRED)

INCLUDE(FindQt4)
IF(NOT QT4_FOUND)
    MESSAGE(FATAL_ERROR "Qt4 could not be found. "
        "If it's INSTALLed in a non-standard location, specify the path to qmake in QT_QMAKE_EXECUTABLE. "
        "You can do it in interactive mode (ccmake instead of cmake) or using -DVAR=VAL syntax.")
ENDIF(NOT QT4_FOUND)


SET( HTTRACK_INCLUDES_DIR "" )
#option(QT3SUPPORT "Build the parts of project without Qt3" OFF)


#SET(CMAKE_BUILD_TYPE Debug)
# ST_SET_DEFAULT_BUILD_TYPE(Release)
IF(CMAKE_COMPILER_IS_GNUCC)
    ST_SET_DEFAULT_GCC_FLAGS()
ENDIF(CMAKE_COMPILER_IS_GNUCC)

## Compiler flags
# IF(CMAKE_COMPILER_IS_GNUCXX)
#     EXECUTE_PROCESS(COMMAND gcc -dumpversion OUTPUT_VARIABLE GCC_VERSION)
#     
#     SET(MAKEFLAGS ${MAKFLAGS} "-j${CPU_NUMBER}")
#     #EXPORT(MAKE make ${MAKEFLAGS})
# 
#     EXEC_PROGRAM(alias ARGS make='make ${MAKEFLAGS}')
#     
#     EXECUTE_PROCESS (
#       COMMAND alias make='make ${MAKEFLAGS}'
#     )
# 
# #     export(MAKEFLAGS -j4)
# #     option(build --j ${CPU_NUMBER})
# #     SET(MAKEOPTS ${MAKEOPTS} -j${CPU_NUMBER})
# #     MESSAGE("MAKEFLAGS =" ${MAKEFLAGS})
# ENDIF()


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


INCLUDE_DIRECTORIES(${QT_INCLUDES})
MESSAGE(STATUS "QT_INCLUDES ${QT_INCLUDES}")
LINK_DIRECTORIES(${QT_LIBRARY_DIR})
MESSAGE(STATUS "QT_LIBRARY_DIR ${QT_LIBRARY_DIR}")

SET ( OBJECTS_DIR temp )
SET ( MOC_DIR temp )
SET ( UI_HEADERS_DIR temp )
SET ( UI_SOURCES_DIR temp )


#ADD_SUBDIRECTORY(sources/httrack)
ADD_SUBDIRECTORY(sources/main)
ADD_SUBDIRECTORY(sources/options)
ADD_SUBDIRECTORY(sources/icons)


INCLUDE_DIRECTORIES( ${HTTRACK_INCLUDES_DIR}  ${CMAKE_SOURCE_DIR} $(APP_SOURCES)/sources/options/includes $(APP_SOURCES)/sources/main/includes )

#QT4_WRAP_CPP(APP_HEADERS_MOC ${HTTRACK_HEADERS} ${MAIN_HEADERS} ${OPT_HEADERS} )
QT4_WRAP_CPP(APP_HEADERS_MOC ${MAIN_HEADERS} ${OPT_HEADERS} )
QT4_WRAP_UI(APP_FORMS_HEADERS ${MAIN_FORMS} ${OPT_FORMS})
QT4_ADD_RESOURCES(APP_RESOURCES_RCC ${APP_RESOURCES})

INCLUDE_DIRECTORIES( ${HTTRACK_INCLUDES_DIR} ${CMAKE_SOURCE_DIR} ${CMAKE_CURRENT_BINARY_DIR})

SOURCE_GROUP( "Generated Files" FILES
    ${MOC_FILES_CPP}
    ${APP_FORMS_HEADERS}
    ${APP_RESOURCES_RCC}
)

INCLUDE(${QT_USE_FILE})
ADD_DEFINITIONS(${QT_DEFINITIONS} -DQT_PROJECT -DNO_QT3SUPPORT -DDISABLE_QT3SUPPORT)
#REMOVE_DEFINITIONS(-DQT3_SUPPORT)
#SET(QT_QT3SUPPORT_INCLUDE_DIR OFF)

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

ADD_CUSTOM_TARGET (tags
    COMMAND  ctags -R -f tags ${CMAKE_SOURCE_DIR}/sources/main ${CMAKE_SOURCE_DIR}/sources/options
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
)

INCLUDE_DIRECTORIES(${CMAKE_CURRENT_BINARY_DIR})


IF(UNIX)
    if (NOT APPLE)
        CMAKE_MINIMUM_REQUIRED(VERSION 2.6.0)
        INCLUDE(cmake/CMakeLinux.cmake)
    ELSE(NOT APPLE)  
        CMAKE_MINIMUM_REQUIRED(VERSION 2.6.0)
        INCLUDE(cmake/CMakeOSX.cmake)
    ENDIF()
ENDIF()


IF(WIN32)  
    CMAKE_MINIMUM_REQUIRED(VERSION 2.8.4)
    INCLUDE(cmake/CMakeWindows.cmake)
ENDIF()


SET(desktop desktop/httraqt.desktop)

# CONFIGURE_FILE(${CMAKE_BINARY_DIR}/sources/config.h.in ${CMAKE_BINARY_DIR}/sources/config.h @ONLY)

SET(CPACK_PACKAGE_VENDOR "KarboSoft")
#SET(CPACK_INSTALL_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/PackageScript.cmake")

# Source code packaging
# SET(CPACK_CMAKE_GENERATOR "")
# set(CPACK_DEB_COMPONENT_INSTALL ON)
# SET(CPACK_SOURCE_GENERATOR "TGZ")
# SET(CPACK_BINARY_PACKAGE "YES")

SET(CPACK_SOURCE_PACKAGE_FILE_NAME "httraqt-${VERSION}")
SET(CPACK_SOURCE_IGNORE_FILES
    "/\\\\.svn/"
    "/\\\\.kdev4/"
    "/\\\\.git/"
    "/pics/"
    "/build/"
    "~$"
    "\\\\.pcs$"
#     "TODO.txt"
#     "CMakeLists.txt.user"
#     "/doxygen/"
    "${CMAKE_BINARY_DIR}"
)

# Packaging
SET(CPACK_BUILD_CONFIG "Release_and_Debug")
SET(CPACK_PACKAGE_NAME ${CMAKE_PROJECT_NAME})


IF(UNIX)
    if (NOT APPLE)
        CMAKE_MINIMUM_REQUIRED(VERSION 2.6.0)
        INCLUDE(cmake/CPackLinux.cmake)
    ELSE(NOT APPLE)  
        CMAKE_MINIMUM_REQUIRED(VERSION 2.6.0)
        INCLUDE(cmake/CPackOSX.cmake)
    ENDIF()
ENDIF()


IF(WIN32)  
    CMAKE_MINIMUM_REQUIRED(VERSION 2.8.4)
    INCLUDE(cmake/CPackWindows.cmake)
ENDIF()




