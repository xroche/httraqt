# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Xavier Roche

# --version and --help print and exit 0.
foreach(arg --version --help --help-all -v -h)
    execute_process(COMMAND "${APP}" ${arg} RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err TIMEOUT 30)
    if(NOT rc STREQUAL "0")
        message(FATAL_ERROR "${arg} exited with '${rc}':\n${out}${err}")
    endif()
    set(out_${arg} "${out}")
endforeach()
string(REPLACE "." "\\." version_re "${VERSION}")
if(NOT out_--version MATCHES "${version_re}" OR NOT out_--version MATCHES "HTTrack engine [0-9]+\\.[0-9]+")
    message(FATAL_ERROR "--version must name HTTraQt ${VERSION} and the engine version:\n${out_--version}")
endif()
if(NOT out_--help MATCHES "--version" OR NOT out_--help MATCHES "\\[project\\]")
    message(FATAL_ERROR "--help must list the options and the project argument:\n${out_--help}")
endif()

# An unknown option is ignored, so the window opens and runs until the timeout.
foreach(args "-bogus" "-hello" "x.whtt;-verbose")
    execute_process(COMMAND "${APP}" ${args} RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err TIMEOUT 5)
    if(NOT rc MATCHES "timeout")
        message(FATAL_ERROR "'${args}' must start the window, got '${rc}':\n${out}${err}")
    endif()
endforeach()
