# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Xavier Roche

# Every job runs on a GitHub-hosted label, except through the pinned lines below, which may send xroche's own runs
# elsewhere, and the jobs that reuse the first one through its YAML anchor.
set(routed [==[runner: &selfhosted ${{ vars.SELFHOSTED_ON == '1' && github.actor == 'xroche' && github.triggering_actor == 'xroche' && (github.event_name == 'push' || github.event_name == 'workflow_dispatch' || (github.event_name == 'pull_request' && github.event.pull_request.head.repo.full_name == 'xroche/httraqt' && github.event.pull_request.user.login == 'xroche')) && 'selfhosted-linux' || 'ubuntu-24.04' }}]==])

file(GLOB workflows "${SRC}/.github/workflows/*.yml" "${SRC}/.github/workflows/*.yaml")
# The PR gate may follow clang-tidy there, so it needs no guard of its own.
set(gate [==[runs-on: ${{ github.event_name == 'pull_request' && needs.clang-tidy.outputs.environment == 'self-hosted' && 'selfhosted-linux' || 'ubuntu-24.04' }}]==])
# A flag per slot sends xroche's deb and rpm runs to their distro slot, without their container.
set(distro
    [==[runs-on: ${{ vars.SELFHOSTED_SID_ON == '1' && github.actor == 'xroche' && github.triggering_actor == 'xroche' && (github.event_name == 'push' || github.event_name == 'workflow_dispatch' || (github.event_name == 'pull_request' && github.event.pull_request.head.repo.full_name == 'xroche/httraqt' && github.event.pull_request.user.login == 'xroche')) && 'selfhosted-httraqt-sid' || 'ubuntu-24.04' }}]==]
    [==[runs-on: ${{ vars.SELFHOSTED_FEDORA_ON == '1' && github.actor == 'xroche' && github.triggering_actor == 'xroche' && (github.event_name == 'push' || github.event_name == 'workflow_dispatch' || (github.event_name == 'pull_request' && github.event.pull_request.head.repo.full_name == 'xroche/httraqt' && github.event.pull_request.user.login == 'xroche')) && 'selfhosted-httraqt-fedora' || 'ubuntu-24.04' }}]==]
    [==[container: ${{ !(vars.SELFHOSTED_SID_ON == '1' && github.actor == 'xroche' && github.triggering_actor == 'xroche' && (github.event_name == 'push' || github.event_name == 'workflow_dispatch' || (github.event_name == 'pull_request' && github.event.pull_request.head.repo.full_name == 'xroche/httraqt' && github.event.pull_request.user.login == 'xroche'))) && 'debian:sid' || '' }}]==]
    [==[container: ${{ !(vars.SELFHOSTED_FEDORA_ON == '1' && github.actor == 'xroche' && github.triggering_actor == 'xroche' && (github.event_name == 'push' || github.event_name == 'workflow_dispatch' || (github.event_name == 'pull_request' && github.event.pull_request.head.repo.full_name == 'xroche/httraqt' && github.event.pull_request.user.login == 'xroche'))) && 'fedora@sha256:a7d72ba2745b100a3351087472e5ee7b2450af7cf331e7673007e3817612839c' || '' }}]==]
)
set(count 0)
set(gates 0)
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
        list(FIND distro "${line}" distro_at)
        if(line STREQUAL routed)
            math(EXPR count "${count} + 1")
        elseif(NOT distro_at EQUAL -1)
            # Checked once each below.
        elseif(line STREQUAL gate)
            math(EXPR gates "${gates} + 1")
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

# The line appears once and Orca, clang-tidy and tsan reuse it, so a lost, copied or new route is noticed too.
if(NOT count EQUAL 1 OR NOT aliases EQUAL 3 OR NOT gates EQUAL 1)
    message(FATAL_ERROR "expected the owner-only line once, 3 jobs reusing it and 1 gate following clang-tidy, found ${count}, ${aliases} and ${gates}")
endif()

# The gate must still run, and fail, when a job it needs fails.
file(READ "${SRC}/.github/workflows/build.yml" build)
string(FIND "${build}" "  gate:\n    name: ci gate\n    if: always()\n" at)
if(at EQUAL -1)
    message(FATAL_ERROR "the ci gate job must run with if: always()")
endif()
foreach(want
        [==[    needs: [build, windows, deb, rpm, reuse, clang-tidy]]==]
        [==[          bad=$(jq -r 'to_entries[] | select(.key != "windows" and .value.result != "success") | "\(.key): \(.value.result)"' <<<"$NEEDS")]==]
        [==[          test -z "$bad" || { echo "$bad"; exit 1; }]==]
        [==[      environment: ${{ runner.environment }}]==])
    string(FIND "${build}" "\n${want}\n" at)
    if(at EQUAL -1)
        message(FATAL_ERROR "the ci gate must need every gating job and fail when one did not succeed; missing:\n${want}")
    endif()
endforeach()

# Only the four pinned lines may name a distro flag or label, in any workflow.
set(seen "")
foreach(wf ${workflows})
    file(STRINGS "${wf}" lines REGEX "SELFHOSTED_(SID|FEDORA)_ON|selfhosted-httraqt-(sid|fedora)")
    foreach(line IN LISTS lines)
        string(STRIP "${line}" line)
        list(FIND distro "${line}" at)
        if(at EQUAL -1)
            message(FATAL_ERROR "a distro slot may be reached only through the pinned lines, in ${wf}:\n${line}")
        endif()
        list(APPEND seen "${line}")
    endforeach()
endforeach()
list(LENGTH seen seen_count)
list(REMOVE_DUPLICATES seen)
list(LENGTH seen distinct)
if(NOT seen_count EQUAL 4 OR NOT distinct EQUAL 4)
    message(FATAL_ERROR "expected each of the 4 distro lines once, found ${seen_count} lines, ${distinct} distinct")
endif()

# Pin each line to its job, so a swap fails.
set(jobs deb rpm deb rpm)
foreach(want job IN ZIP_LISTS distro jobs)
    string(FIND "${build}" "\n  ${job}:\n" start)
    string(SUBSTRING "${build}" ${start} -1 body)
    string(REGEX MATCH "^\n  ${job}:\n(    [^\n]*\n|\n)*" body "${body}")
    string(FIND "${body}" "\n    ${want}\n" inside)
    if(inside EQUAL -1)
        message(FATAL_ERROR "expected this line in the ${job} job of build.yml:\n${want}")
    endif()
endforeach()
