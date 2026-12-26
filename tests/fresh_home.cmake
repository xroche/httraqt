# Usage: cmake -DHOME=<dir> -P fresh_home.cmake. Gives a GUI test the settings of a first run.
FILE(REMOVE_RECURSE "${HOME}")

# Windows keeps the settings in the registry, which HOME does not move. This is the test-mode key (usersettings.cpp).
IF(CMAKE_HOST_WIN32)
    SET(KEY "HKCU\\Software\\HTTrack\\HTTraQt-test")
    EXECUTE_PROCESS(COMMAND reg delete "${KEY}" /f OUTPUT_QUIET ERROR_QUIET)
    EXECUTE_PROCESS(COMMAND reg query "${KEY}" RESULT_VARIABLE STILL_THERE OUTPUT_QUIET ERROR_QUIET)

    IF(STILL_THERE EQUAL 0)
        MESSAGE(FATAL_ERROR "cannot delete ${KEY}")
    ENDIF()
ENDIF()
