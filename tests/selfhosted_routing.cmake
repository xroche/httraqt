# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Xavier Roche

# Every job runs on a GitHub-hosted label, except the one line below, which may send xroche's own runs elsewhere,
# and the jobs that reuse it through its YAML anchor.
set(routed [==[runner: &selfhosted ${{ vars.SELFHOSTED_ON == '1' && github.actor == 'xroche' && github.triggering_actor == 'xroche' && (github.event_name == 'push' || github.event_name == 'workflow_dispatch' || (github.event_name == 'pull_request' && github.event.pull_request.head.repo.full_name == 'xroche/httraqt' && github.event.pull_request.user.login == 'xroche')) && 'selfhosted-linux' || 'ubuntu-24.04' }}]==])

file(GLOB workflows "${SRC}/.github/workflows/*.yml" "${SRC}/.github/workflows/*.yaml")
set(count 0)
set(aliases 0)
foreach(wf ${workflows})
    # A matrix built by an expression has no runner lines to check.
    file(STRINGS "${wf}" computed REGEX "^ *(matrix|include):[ ]*\\$")
    if(computed)
        message(FATAL_ERROR "a matrix must list its values, in ${wf}:\n${computed}")
    endif()
    file(STRINGS "${wf}" lines REGEX "runs-on|^ *runner:")
    foreach(line IN LISTS lines)
        string(STRIP "${line}" line)
        if(line STREQUAL routed)
            math(EXPR count "${count} + 1")
        elseif(line STREQUAL "runs-on: *selfhosted")
            math(EXPR aliases "${aliases} + 1")
        elseif(line STREQUAL "runs-on: \${{ matrix.runner }}")
            # Every matrix runner value is checked as a label below.
        elseif(line MATCHES "^runner: ")
            if(NOT line MATCHES "^runner: (ubuntu|macos|windows)-[0-9.]+(-arm)?$")
                message(FATAL_ERROR "a matrix runner must be a GitHub-hosted label, in ${wf}:\n${line}")
            endif()
        elseif(NOT line MATCHES "^runs-on: (ubuntu|macos|windows)-[0-9.]+(-arm)?$")
            message(FATAL_ERROR "a job may leave GitHub's runners only through the owner-only line, in ${wf}:\n${line}")
        endif()
    endforeach()
endforeach()

# The line appears once and Orca and clang-tidy reuse it, so a lost, copied or new route is noticed too.
if(NOT count EQUAL 1 OR NOT aliases EQUAL 2)
    message(FATAL_ERROR "expected the owner-only line once and 2 jobs reusing it, found ${count} and ${aliases}")
endif()
