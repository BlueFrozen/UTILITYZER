# Applies a patch to the current directory once: skipped when it is already applied (re-configures).
# Usage: cmake -DPATCH=<file> -P ApplyPatch.cmake   (run from the source tree to patch)
find_package(Git REQUIRED)
execute_process(COMMAND ${GIT_EXECUTABLE} apply --reverse --check ${PATCH}
                RESULT_VARIABLE already OUTPUT_QUIET ERROR_QUIET)
if(already EQUAL 0)
    message(STATUS "Patch already applied: ${PATCH}")
    return()
endif()
execute_process(COMMAND ${GIT_EXECUTABLE} apply ${PATCH} RESULT_VARIABLE failed)
if(NOT failed EQUAL 0)
    message(FATAL_ERROR "Could not apply ${PATCH}")
endif()
message(STATUS "Applied ${PATCH}")
