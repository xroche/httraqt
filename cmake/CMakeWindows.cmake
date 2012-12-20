MESSAGE(STATUS "CMakeWindows included!")

# This forces Visual Studio 2008 SP1 to actually link to the versions of the
# libraries it ships with!  It's harmless on other platforms.
ADD_DEFINITIONS(-D_BIND_TO_CURRENT_VCLIBS_VERSION=1)

IF(MSVC)
	# If we want reliable stack traces, we need /Oy-
	# We do it only for RelWithDebInfo, because configuration is used with
	# the built-in crash reporter.
    SET( CMAKE_C_FLAGS_RELWITHDEBINFO_INIT "/MD /Zi /O2 /Ob1 /D NDEBUG /Oy-")
    SET( CMAKE_USER_MAKE_RULES_OVERRIDE "${CMAKE_C_FLAGS_RELWITHDEBINFO_INIT}")
    SET( CMAKE_USER_MAKE_RULES_OVERRIDE_CXX "${CMAKE_C_FLAGS_RELWITHDEBINFO_INIT}")
	
ENDIF()

#same should be implemented for win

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

LIST(
    APPEND EXTRA_LIBS "${QT_QTMAIN_LIBRARY}"
    winmm imm32 ws2_32 ole32 oleaut32 uuid gdi32 comdlg32 winspool
)
# Crash reporter, only Windows + MSVC supported for now.
# Must go before generating config.h, as ENABLE_CRASH_REPORTER
# goes in there.
IF(MSVC)
    OPTION(ENABLE_CRASH_REPORTER "Enable crash reporter (only for official builds)" OFF)
ENDIF(MSVC)

SET(TRANSLATIONS_DIR_REL "lang")

