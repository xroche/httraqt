# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Xavier Roche

# --version and --help print and exit 0, without opening the window.
foreach(arg --version --help)
    execute_process(COMMAND "${APP}" ${arg} RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err TIMEOUT 30)
    if(NOT rc STREQUAL "0")
        message(FATAL_ERROR "${arg} exited with '${rc}':\n${out}${err}")
    endif()
    set(out_${arg} "${out}")
endforeach()
if(NOT out_--version MATCHES "${VERSION}" OR NOT out_--version MATCHES "HTTrack engine [0-9]+\\.[0-9]+")
    message(FATAL_ERROR "--version must name HTTraQt ${VERSION} and the engine version:\n${out_--version}")
endif()
# An unknown option is ignored, so the window opens and runs until the timeout.
execute_process(COMMAND "${APP}" -psn_0_123 RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err TIMEOUT 5)
if(NOT rc MATCHES "timeout")
    message(FATAL_ERROR "an unknown option must start the window, got '${rc}':\n${out}${err}")
endif()
if(NOT out_--help MATCHES "--version" OR NOT out_--help MATCHES "project")
    message(FATAL_ERROR "--help must list the options and the project argument:\n${out_--help}")
endif()
