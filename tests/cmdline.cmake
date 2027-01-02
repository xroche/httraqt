# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Xavier Roche

# A regression that opens the window still quits.
set(ENV{HTTRAQT_QUIT_AFTER_MS} 2000)

# --version and --help print and exit 0, before the quit hook.
foreach(arg --version --help --help-all -v -h)
    execute_process(COMMAND "${APP}" ${arg} RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err TIMEOUT 30)
    if(NOT rc STREQUAL "0")
        message(FATAL_ERROR "${arg} exited with '${rc}':\n${out}${err}")
    endif()
    if("${out}${err}" MATCHES "httraqt: quit hook")
        message(FATAL_ERROR "${arg} opened the window:\n${out}${err}")
    endif()
    set(out_${arg} "${out}")
endforeach()
string(REPLACE "." "\\." version_re "${VERSION}")
# A pre-release adds its label and maybe the commit, and a final release shows the bare number.
if(NOT LABEL STREQUAL "")
    string(APPEND version_re "-${LABEL}( \\([0-9a-f]+\\))?")
endif()
if(NOT out_--version MATCHES "httraqt ${version_re}, HTTrack engine [0-9]+\\.[0-9]+")
    message(FATAL_ERROR "--version must name HTTraQt ${VERSION} with label '${LABEL}' and the engine version:\n${out_--version}")
endif()
if(NOT out_--help MATCHES "--version" OR NOT out_--help MATCHES "\\[project\\]")
    message(FATAL_ERROR "--help must list the options and the project argument:\n${out_--help}")
endif()

# An unknown option is ignored, so the window opens and runs until the quit hook closes it.
foreach(args "-bogus" "-hello" "x.whtt;-verbose")
    execute_process(COMMAND "${APP}" ${args} RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err TIMEOUT 60)
    if(NOT rc STREQUAL "0" OR NOT err MATCHES "httraqt: quit hook")
        message(FATAL_ERROR "'${args}' must run the window until the quit hook, got '${rc}':\n${out}${err}")
    endif()
endforeach()
