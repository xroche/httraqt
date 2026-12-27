# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Xavier Roche

# A singleShot with no context object still fires after the objects its functor uses are gone.
file(GLOB_RECURSE srcs "${SRC}/sources/*.cpp" "${SRC}/sources/*.h" "${SRC}/tests/*.cpp" "${SRC}/tests/*.h")
foreach(f ${srcs})
    file(STRINGS "${f}" hits REGEX "singleShot\\([^,]+,[ \t]*(\\[|[A-Za-z_][A-Za-z0-9_:]*\\))")
    if(hits)
        list(APPEND bad "${f}: ${hits}")
    endif()
    # The application outlives a function's locals, so it cannot be the context of a functor that captures them by reference.
    file(STRINGS "${f}" hits REGEX "singleShot\\([^,]+,[ \t]*(&app|qApp)[ \t]*,[ \t]*\\[[^]]*&")
    if(hits)
        list(APPEND bad "${f}: ${hits}")
    endif()
endforeach()
if(bad)
    string(REPLACE ";" "\n" bad "${bad}")
    message(FATAL_ERROR "QTimer::singleShot without a context object, or with the application as context of a by-reference capture. Pass the object whose death should cancel it:\n${bad}")
endif()
