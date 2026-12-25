# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Xavier Roche

# Only xroche's own pushes, manual runs and same-repo PRs may route to the self-hosted runners.
set(guard "vars.SELFHOSTED_ON == '1' && github.event_name != 'schedule' && github.actor == 'xroche' && github.triggering_actor == 'xroche'")
string(APPEND guard " && (github.event_name != 'pull_request' || (github.event.pull_request.head.repo.full_name == 'xroche/httraqt'")
string(APPEND guard " && github.event.pull_request.user.login == 'xroche'))")

file(GLOB workflows "${SRC}/.github/workflows/*.yml")
if(NOT workflows)
    message(FATAL_ERROR "no workflow under ${SRC}/.github/workflows")
endif()
set(routed 0)
foreach(wf ${workflows})
    file(STRINGS "${wf}" lines REGEX "selfhosted-linux")
    foreach(line IN LISTS lines)
        math(EXPR routed "${routed} + 1")
        string(FIND "${line}" "${guard} && 'selfhosted-linux' ||" at)
        if(at EQUAL -1)
            message(FATAL_ERROR "self-hosted routing without the owner-only guard in ${wf}:\n${line}")
        endif()
        if(NOT line MATCHES "matrix\\.login-browser == 'OFF' && ")
            message(FATAL_ERROR "only the leg without WebEngine may leave GitHub's runner:\n${line}")
        endif()
    endforeach()
endforeach()

# A lost routing line must be noticed too.
if(NOT routed EQUAL 1)
    message(FATAL_ERROR "expected 1 job routed to self-hosted runners, found ${routed}")
endif()
