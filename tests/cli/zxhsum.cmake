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
        RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err ENCODING UTF8)
    if(NOT rc STREQUAL status OR NOT out MATCHES "${expected}")
        message(SEND_ERROR "zxhsum ${ARGN}\n status ${rc}, expected ${status}\n"
                           " stdout: ${out}\n expected: ${expected}\n stderr: ${err}")
    endif()
    set(out "${out}" PARENT_SCOPE)
    set(err "${err}" PARENT_SCOPE)
endfunction()

file(WRITE "${DIR}/empty" "")
file(WRITE "${DIR}/a b" "zxhash")
string(REPEAT "0123456789abcdef" 40000 big)  # more than one read
file(WRITE "${DIR}/big" "${big}")

# When these change, the results of zxhash did: raise RESULTS_VERSION in zxhsum.c as well.
# "empty" is the first line of the reference values in docs/SPECIFICATION.md.
run(0 "^ZXH64   v0.1  s0  db58c89da514b48d  empty\n$" empty)
run(0 "^ZXH32   v0.1  s0  7e4c7c10  empty\n$" -H 32 empty)
run(0 "^ZXH128  v0.1  s0  8d2c5ec385471948db58c89da514b48d  empty\n$" --hash 128 empty)
run(0 "^ZXH64   v0.1  s0  53238ae0788abced  big\n$" big)

set(INPUT big)
run(0 "^ZXH64   v0.1  s0  53238ae0788abced  -\n$")
run(0 "^ZXH64   v0.1  s0  53238ae0788abced  -\n$" -)
unset(INPUT)

foreach(bits 32 64 128)
    run(0 "  a b\n" -H${bits} empty "a b" big)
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
run(1 "^ZXH64   v0.1  s0  [0-9a-f]+  empty\n$" missing empty)

# Lists: Windows line ends, upper case, another version, damaged lines, nothing to check.
file(CONFIGURE OUTPUT "${DIR}/list" CONTENT "ZXH64   v0.1  s0  DB58C89DA514B48D  empty\n\n"
    @ONLY NEWLINE_STYLE CRLF) # file(WRITE) would turn \r\n into \r\r\n on Windows
run(0 "^empty: OK\n$" -c list)
file(WRITE "${DIR}/list" "ZXH64   v0.2  s0  00  empty\n")
run(1 "^empty: NOT CHECKED" -c list)
foreach(line "ZXH64   v0.1  s0  db58c89da514b48  empty" "ZXH64   v0.1  s0  db58c89da514b48d empty" "db58  empty"
             "ZXH64   v0.1  s0  db58c89da514b48d  " "ZXH48   v0.1  s0  db58c89da514  empty" "ZXH64   0.1  s0  db58c89da514b48d  empty"
             "ZXH64   v0.1  s0  db58c89da514b48x  empty")
    file(WRITE "${DIR}/list" "${line}\n")
    run(1 "^$" -c list)
    file(WRITE "${DIR}/list" "ZXH64   v0.1  s0  db58c89da514b48d  empty\n${line}")
    run(1 "^empty: OK\n$" -c list)
endforeach()
run(1 "^$" -c empty)

if(NOT CMAKE_HOST_WIN32)
    file(WRITE "${DIR}/back\\slash" "x")
    run(0 "^.ZXH64   v0.1  s0  [0-9a-f]+  back....slash\n$|^.ZXH64   v0.1  s0  [0-9a-f]+  back..slash\n$" "back\\slash")
    file(WRITE "${DIR}/list" "${out}")
    run(0 "^.back..slash: OK\n$" -c list)
endif()

# A name with line breaks stays on one line: it cannot forge the result of another file.
set(forged [[x\ngood: OK\r\ny]])
foreach(version v0.1 v0.2)
    file(WRITE "${DIR}/list" "\\ZXH64   ${version}  s0  db58c89da514b48d  ${forged}\n")
    run(1 "^.x.ngood: OK.r.ny: [^\n]*\n$" -c list)
endforeach()

# Names are UTF-8 on every system. Lists may start with a byte order mark or be in UTF-16.
set(name "é日😀")
file(WRITE "${DIR}/${name}" "")
run(0 "^ZXH64   v0.1  s0  db58c89da514b48d  ${name}\n$" "${name}")
string(ASCII 239 187 191 mark)
file(WRITE "${DIR}/list" "${mark}${out}")
run(0 "^${name}: OK\n$" -c list)
foreach(encoding utf16le utf16be)
    file(COPY "${CMAKE_CURRENT_LIST_DIR}/${encoding}.txt" DESTINATION "${DIR}")
    run(0 "^empty: OK\n${name}: OK\n$" -c ${encoding}.txt)
    # Its last two lines are damaged, by half a surrogate pair and by a missing last byte. They
    # must not check the files "empty?" and "empty".
    file(COPY "${CMAKE_CURRENT_LIST_DIR}/${encoding}-damaged.txt" DESTINATION "${DIR}")
    run(1 "^empty: OK\n$" -c ${encoding}-damaged.txt)
endforeach()

if(CMAKE_HOST_WIN32) # elsewhere, the shell expands wildcards
    file(WRITE "${DIR}/1.iso" "")
    file(WRITE "${DIR}/2.iso" "")
    run(0 "  1.iso\n[^\n]*  2.iso\n$" "*.iso")
endif()

file(WRITE "${DIR}/-c" "")
run(0 "  -c\n$" -- -c)
foreach(option -h --help)
    run(0 "^Usage" ${option})
endforeach()
foreach(option -V --version)
    run(0 "^zxhsum v[0-9.]+ \\(build [a-z0-9_]+ (32|64)-bit (LE|BE), [a-z0-9-]+\\), by " ${option})
endforeach()

# Seeds: decimal or hexadecimal, up to 2^64 - 1; kept in the list, so that -c needs none.
foreach(seed 42 0x2a 0X2A)
    run(0 "^ZXH64   v0.1  s42  779bd45f6e290826  empty\n$" -s ${seed} empty)
endforeach()
run(0 "^ZXH64   v0.1  s0  db58c89da514b48d  empty\n$" -s0 empty)
run(0 "^ZXH128  v0.1  s18446744073709551615  [0-9a-f]+  empty\n$" --seed=0xffffffffffffffff -H128 empty)
file(WRITE "${DIR}/list" "${out}")
run(0 "^empty: OK\n$" -c list)
file(WRITE "${DIR}/list" "ZXH64   v0.1  s43  779bd45f6e290826  empty\nZXH64 v1.0 new 00  empty\nZXH64   v0.1  s  db58c89da514b48d  empty\n")
run(1 "^empty: FAILED\nempty: NOT CHECKED[^\n]*\n$" -c list)

# Options after files, grouped, with = or attached.
run(0 "^ZXH32   v0.1  s0  7e4c7c10  empty\n$" empty --hash=32)
file(WRITE "${DIR}/list" "ZXH64   v0.1  s0  db58c89da514b48d  empty\n")
run(0 "^$" list -cq)

run(2 "^$" -H 65 empty)
run(2 "^$" -H)
run(2 "^$" -H "" empty)
foreach(seed "" -1 " 1" 1x 0x 0x-1 18446744073709551616)
    run(2 "^$" "--seed=${seed}" empty)
endforeach()
run(2 "^$" --nope)
run(2 "^$" -cx list)
run(2 "^$" --check=1 list)
run(2 "^$" -q empty)
run(2 "^$" -c -H 64 list)
run(2 "^$" -c -s 1 list)

# Colors: none in a pipe unless asked for, and never in checksums, which -c reads back.
string(ASCII 27 esc)
file(WRITE "${DIR}/list" "ZXH64   v0.1  s0  db58c89da514b48d  empty\nZXH64   v0.1  s1  db58c89da514b48d  empty\nZXH64   v0.2  s0  00  empty\n")
foreach(color "" --color=auto --color=never)
    run(1 "^empty: OK\nempty: FAILED\nempty: NOT CHECKED[^\n${esc}]*\n$" -c ${color} list)
    if(err MATCHES "${esc}")
        message(SEND_ERROR "zxhsum -c ${color}: colors in stderr: ${err}")
    endif()
endforeach()
run(1 "^empty: ${esc}.1;32mOK${esc}.0m\nempty: ${esc}.1;31mFAILED${esc}.0m\nempty: ${esc}.1;33mNOT CHECKED[^\n${esc}]*${esc}.0m\n$"
    -c --color always list)
if(NOT err MATCHES "zxhsum: ${esc}.1;33mWARNING:${esc}.0m 1 corrupted")
    message(SEND_ERROR "zxhsum -c --color always: no colors in stderr: ${err}")
endif()
run(0 "^ZXH64   v0.1  s0  db58c89da514b48d  empty\n$" --color=always empty)
run(2 "^$" --color=blue -c list)
run(2 "^$" --color)

# JSON: one object per line, without colors.
run(0 "^{\"file\":\"empty\",\"function\":\"ZXH64\",\"version\":\"v0.1\",\"seed\":\"42\",\"checksum\":\"779bd45f6e290826\"}\n$"
    -j -s 42 empty)
run(0 "^{\"file\":\"${name}\"," --json --color=always "${name}")
run(1 "^{\"file\":\"empty\",\"status\":\"ok\"}\n{\"file\":\"empty\",\"status\":\"corrupted\"}\n{\"file\":\"empty\",\"status\":\"not_checked\"}\n$"
    -cj --color=always list)
run(1 "^{\"file\":\"empty\",\"status\":\"corrupted\"}\n{[^\n]*not_checked\"}\n$" -cqj list)
file(WRITE "${DIR}/list" "ZXH64   v0.1  s0  db58c89da514b48d  gone\n\\ZXH64   v0.2  s0  00  a\"\\\\\\n\n")
run(1 "^{\"file\":\"gone\",\"status\":\"unreadable\"}\n{\"file\":\"a.\"..?.?.?u000a\",\"status\":\"not_checked\"}\n$" -c -j list)
run(2 "^$" --json=1 empty)
