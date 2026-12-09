# Integration test for `minigit add <file>` (M3).
# Runs the real built minigit program, the same way a user would, and checks
# every case from the M3 goal. CTest passes:
#   -DMINIGIT=<path to the minigit program>  -DWORK_DIR=<scratch folder>

if(NOT MINIGIT OR NOT WORK_DIR)
    message(FATAL_ERROR "MINIGIT and WORK_DIR must be set")
endif()

# Runs minigit with the given arguments inside DIR and stores the results.
function(run_minigit DIR)
    execute_process(
        COMMAND "${MINIGIT}" ${ARGN}
        WORKING_DIRECTORY "${DIR}"
        RESULT_VARIABLE result
        OUTPUT_VARIABLE out
        ERROR_VARIABLE err)
    set(RESULT "${result}" PARENT_SCOPE)
    set(OUT "${out}" PARENT_SCOPE)
    set(ERR "${err}" PARENT_SCOPE)
endfunction()

function(expect CONDITION_TEXT)
    message(FATAL_ERROR "FAILED: ${CONDITION_TEXT}\n  exit code: ${RESULT}\n  stdout: ${OUT}\n  stderr: ${ERR}")
endfunction()

set(project "${WORK_DIR}/project")
file(REMOVE_RECURSE "${WORK_DIR}")
file(MAKE_DIRECTORY "${project}")
file(WRITE "${project}/notes.txt" "hello\n")
file(MAKE_DIRECTORY "${project}/src")
file(WRITE "${project}/src/a.txt" "in a subfolder\n")
file(MAKE_DIRECTORY "${project}/adir")
file(WRITE "${WORK_DIR}/outside.txt" "outside the project\n")

# Setup: the init integration test already covers init, so here it is only
# used to make a repository to add files to.
run_minigit("${project}" init)
if(NOT RESULT EQUAL 0)
    expect("init should exit 0 so add can be tested")
endif()

# 1. New file: copied into the stage, and its path added to the index
run_minigit("${project}" add notes.txt)
if(NOT RESULT EQUAL 0)
    expect("adding a new file should exit 0")
endif()
if(NOT EXISTS "${project}/.minigit/stage/notes.txt")
    expect("a new file should be copied into the stage")
endif()
file(READ "${project}/.minigit/stage/notes.txt" staged)
if(NOT staged STREQUAL "hello\n")
    expect("the staged copy should have the same content as the file")
endif()
file(READ "${project}/.minigit/index.txt" index)
if(NOT index STREQUAL "notes.txt\n")
    expect("the index should list the new file")
endif()
message(STATUS "PASS: add a new file")

# 2. Same file added again: staged copy is replaced, no duplicate in the index
file(WRITE "${project}/notes.txt" "changed\n")
run_minigit("${project}" add notes.txt)
if(NOT RESULT EQUAL 0)
    expect("adding the same file again should exit 0")
endif()
file(READ "${project}/.minigit/stage/notes.txt" staged)
if(NOT staged STREQUAL "changed\n")
    expect("adding the same file again should replace the staged copy")
endif()
file(READ "${project}/.minigit/index.txt" index)
if(NOT index STREQUAL "notes.txt\n")
    expect("adding the same file again should not duplicate it in the index")
endif()
message(STATUS "PASS: add the same file again")

# 3. File in a subfolder: staged at the same relative path, index uses /
run_minigit("${project}" add src/a.txt)
if(NOT RESULT EQUAL 0)
    expect("adding a file in a subfolder should exit 0")
endif()
if(NOT EXISTS "${project}/.minigit/stage/src/a.txt")
    expect("a file in a subfolder should be staged at the same relative path")
endif()
file(READ "${project}/.minigit/stage/src/a.txt" staged)
if(NOT staged STREQUAL "in a subfolder\n")
    expect("the staged subfolder file should have the same content")
endif()
file(READ "${project}/.minigit/index.txt" index)
if(NOT index STREQUAL "notes.txt\nsrc/a.txt\n")
    expect("the index should list the subfolder file with /")
endif()
message(STATUS "PASS: add a file in a subfolder")

# Remember the repository now, to check that the error cases change nothing
file(GLOB_RECURSE files_before RELATIVE "${project}" "${project}/.minigit/*")
file(READ "${project}/.minigit/index.txt" index_before)
file(READ "${project}/.minigit/stage/notes.txt" notes_before)

# 4. No file name: prints Error:, exits 1, changes nothing
run_minigit("${project}" add)
if(NOT RESULT EQUAL 1)
    expect("add with no file name should exit 1")
endif()
if(NOT ERR MATCHES "^Error: ")
    expect("add with no file name should print Error:")
endif()
message(STATUS "PASS: add with no file name")

# 5. Missing file, a folder, a path outside the project and a path inside
#    .minigit: each prints Error:, exits 1, changes nothing
foreach(bad missing.txt adir ../outside.txt .minigit/HEAD)
    run_minigit("${project}" add "${bad}")
    if(NOT RESULT EQUAL 1)
        expect("add ${bad} should exit 1")
    endif()
    if(NOT ERR MATCHES "^Error: ")
        expect("add ${bad} should print Error:")
    endif()
    message(STATUS "PASS: add ${bad} is rejected")
endforeach()

file(GLOB_RECURSE files_after RELATIVE "${project}" "${project}/.minigit/*")
file(READ "${project}/.minigit/index.txt" index_after)
file(READ "${project}/.minigit/stage/notes.txt" notes_after)
if(NOT files_after STREQUAL files_before)
    expect("the error cases should not add or remove files in .minigit")
endif()
if(NOT index_after STREQUAL index_before)
    expect("the error cases should not change the index")
endif()
if(NOT notes_after STREQUAL notes_before)
    expect("the error cases should not change the staged files")
endif()
message(STATUS "PASS: the error cases changed nothing")

# 6. Not a repository: prints Error:, exits 1, creates nothing
set(norepo "${WORK_DIR}/norepo")
file(MAKE_DIRECTORY "${norepo}")
file(WRITE "${norepo}/notes.txt" "hello\n")
run_minigit("${norepo}" add notes.txt)
if(NOT RESULT EQUAL 1)
    expect("add outside a repository should exit 1")
endif()
if(NOT ERR MATCHES "^Error: ")
    expect("add outside a repository should print Error:")
endif()
if(EXISTS "${norepo}/.minigit")
    expect("add outside a repository should not create .minigit")
endif()
message(STATUS "PASS: add outside a repository")

file(REMOVE_RECURSE "${WORK_DIR}")