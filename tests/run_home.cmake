# Usage: cmake -DPREFIX=<build dir>/<name> -P run_home.cmake -- <command>...
# Runs the command with HOME and HTTRAQT_TEST_DIR in a new folder, deleted unless the test fails. Exit 77 means skip.
MATH(EXPR last "${CMAKE_ARGC} - 1")
FOREACH(i RANGE ${last})
    IF(DEFINED found)
        LIST(APPEND COMMAND "${CMAKE_ARGV${i}}")
    ELSEIF("${CMAKE_ARGV${i}}" STREQUAL "--")
        SET(found 1)
    ENDIF()
ENDFOREACH()

STRING(RANDOM LENGTH 8 ALPHABET 0123456789abcdef id)
SET(HOME "${PREFIX}-home-${id}")
IF(EXISTS "${HOME}")
    MESSAGE(FATAL_ERROR "${HOME} already exists")
ENDIF()
FILE(MAKE_DIRECTORY "${HOME}")
SET(ENV{HOME} "${HOME}")
SET(ENV{XDG_CONFIG_HOME} "${HOME}/.config")
SET(ENV{XDG_DATA_HOME} "${HOME}/.local/share") # the trash
FILE(MAKE_DIRECTORY "${HOME}/.local/share")
SET(ENV{CFFIXED_USER_HOME} "${HOME}") # macOS reads it only at process start
SET(ENV{HTTRAQT_TEST_DIR} "${HOME}")
EXECUTE_PROCESS(COMMAND ${COMMAND} RESULT_VARIABLE result)

IF(result STREQUAL "0" OR result STREQUAL "77")
    FILE(REMOVE_RECURSE "${HOME}")
ENDIF()
# Windows keeps the settings in the registry, which HOME does not move. This is the test-mode key (usersettings.cpp).
IF(CMAKE_HOST_WIN32)
    GET_FILENAME_COMPONENT(run "${HOME}" NAME)
    EXECUTE_PROCESS(COMMAND reg delete "HKCU\\Software\\HTTrack\\HTTraQt-test-${run}" /f OUTPUT_QUIET ERROR_QUIET)
ENDIF()

IF(result STREQUAL "77")
    MESSAGE(FATAL_ERROR "run_home: skipped") # SKIP_REGULAR_EXPRESSION, because a script can only exit 1 before CMake 3.29
ELSEIF(NOT result STREQUAL "0")
    MESSAGE(FATAL_ERROR "run_home: ${COMMAND} returned ${result}, files kept in ${HOME}")
ENDIF()
