# SPDX-License-Identifier: BSD-3-Clause
# zxhash - Fast non-cryptographic checksum
#
# Copyright (c) Bertrand Lebonnois.
#
# Runs zxhsum on small files: cmake -DZXHSUM=<program> [-DEMULATOR=<command>] -DDIR=<dir> -P

file(REMOVE_RECURSE "${DIR}")
file(MAKE_DIRECTORY "${DIR}")

# run(<exit status> <expected in stdout, a regex> <args>...); INPUT names the standard input.
function(run status expected)
    set(input "")
    if(INPUT)
        set(input INPUT_FILE "${DIR}/${INPUT}")
    endif()
    execute_process(COMMAND ${EMULATOR} "${ZXHSUM}" ${ARGN} ${input}
        WORKING_DIRECTORY "${DIR}"
        RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err)
    if(NOT rc STREQUAL status OR NOT out MATCHES "${expected}")
        message(SEND_ERROR "zxhsum ${ARGN}\n status ${rc}, expected ${status}\n"
                           " stdout: ${out}\n expected: ${expected}\n stderr: ${err}")
    endif()
    set(out "${out}" PARENT_SCOPE)
endfunction()

file(WRITE "${DIR}/empty" "")
file(WRITE "${DIR}/a b" "zxhash")
string(REPEAT "0123456789abcdef" 40000 big)  # more than one read
file(WRITE "${DIR}/big" "${big}")

# When these change, the results of zxhash did: raise RESULTS_VERSION in zxhsum.c as well.
# "empty" is the first line of the reference values in docs/SPECIFICATION.md.
run(0 "^zxh64-v1:db58c89da514b48d  empty\n$" empty)
run(0 "^zxh32-v1:7e4c7c10  empty\n$" -a 32 empty)
run(0 "^zxh128-v1:8d2c5ec385471948db58c89da514b48d  empty\n$" --algo 128 empty)
run(0 "^zxh64-v1:53238ae0788abced  big\n$" big)

set(INPUT big)
run(0 "^zxh64-v1:53238ae0788abced  -\n$")
run(0 "^zxh64-v1:53238ae0788abced  -\n$" -)
unset(INPUT)

foreach(bits 32 64 128)
    run(0 "  a b\n" -a ${bits} empty "a b" big)
    file(WRITE "${DIR}/list" "${out}")
    run(0 "^empty: OK\na b: OK\nbig: OK\n$" -c list)
    run(0 "^$" -c -q list)
endforeach()
set(INPUT list)
run(0 "big: OK\n$" -c)
unset(INPUT)

# One changed byte, then a missing file.
file(WRITE "${DIR}/a b" "zxhasi")
run(1 "^empty: OK\na b: FAILED\nbig: OK\n$" -c list)
run(1 "^a b: FAILED\n$" -c --quiet list)
file(REMOVE "${DIR}/a b")
run(1 "a b: FAILED to read\nbig: OK\n$" -c list)
run(1 "^zxh64-v1:[0-9a-f]+  empty\n$" missing empty)

# Lists: Windows line ends, upper case, another version, damaged lines, nothing to check.
file(WRITE "${DIR}/list" "zxh64-v1:DB58C89DA514B48D  empty\r\n\r\n")
run(0 "^empty: OK\n$" -c list)
file(WRITE "${DIR}/list" "zxh64-v2:00  empty\n")
run(1 "^empty: NOT CHECKED" -c list)
foreach(line "zxh64-v1:db58c89da514b48  empty" "zxh64-v1:db58c89da514b48d empty" "db58  empty"
             "zxh64-v1:db58c89da514b48d  " "zxh48-v1:db58c89da514  empty" "zxh64-v0:00  empty"
             "zxh64-v1:db58c89da514b48x  empty")
    file(WRITE "${DIR}/list" "${line}\n")
    run(1 "^$" -c list)
    file(WRITE "${DIR}/list" "zxh64-v1:db58c89da514b48d  empty\n${line}")
    run(1 "^empty: OK\n$" -c list)
endforeach()
run(1 "^$" -c empty)

if(NOT CMAKE_HOST_WIN32)
    file(WRITE "${DIR}/back\\slash" "x")
    run(0 "^.zxh64-v1:[0-9a-f]+  back....slash\n$|^.zxh64-v1:[0-9a-f]+  back..slash\n$" "back\\slash")
    file(WRITE "${DIR}/list" "${out}")
    run(0 "^back.slash: OK\n$" -c list)
endif()

file(WRITE "${DIR}/-c" "")
run(0 "  -c\n$" -- -c)
run(0 "Usage" --help)
run(0 "^zxhsum [0-9.]+ \\([a-z0-9-]+\\)\n$" -V)
run(2 "^$" -a 65 empty)
run(2 "^$" -a)
run(2 "^$" --nope)
run(2 "^$" -q empty)
run(2 "^$" -c -a 64 list)
