# SPDX-License-Identifier: BSD-3-Clause
# zxhash - Fast non-cryptographic hash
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

# When these change, the results of zxhash did.
# "empty" is the first line of the reference values in docs/SPECIFICATION.md.
run(0 "^f3e371080608ba6d  empty\n$" empty)
run(0 "^f5ebcb65  empty\n$" -a 32 empty)
run(0 "^8f749651aa33915cf3e371080608ba6d  empty\n$" --algo 128 empty)
run(0 "^57b7d11e8cff0fda  big\n$" big)

set(INPUT big)
run(0 "^57b7d11e8cff0fda  -\n$")
run(0 "^57b7d11e8cff0fda  -\n$" -)
unset(INPUT)

foreach(bits 32 64 128)
    run(0 "  a b\n" -a${bits} empty "a b" big)
    file(WRITE "${DIR}/list" "${out}")
    run(0 "^empty: OK\na b: OK\nbig: OK\n$" -c list)
    run(0 "^$" -c -q list)
endforeach()
set(INPUT list)
run(0 "big: OK\n$" -c)

# The list cannot check itself.
file(WRITE "${DIR}/list-stdin" "f3e371080608ba6d  -\nf3e371080608ba6d  empty\n")
set(INPUT list-stdin)
run(1 "^-: FAILED to read\nempty: OK\n$" -c)
run(1 "^{\"file\":\"-\",\"status\":\"unreadable\"}\n$" -cqj)
unset(INPUT)

# One changed byte, then a missing file.
file(WRITE "${DIR}/a b" "zxhasi")
run(1 "^empty: OK\na b: FAILED\nbig: OK\n$" -c list)
run(1 "^a b: FAILED\n$" -c --quiet list)
file(REMOVE "${DIR}/a b")
run(1 "a b: FAILED to read\nbig: OK\n$" -c list)
run(1 "^[0-9a-f]+  empty\n$" missing empty)

# Lists: Windows line ends, upper case, damaged lines, nothing to check.
file(CONFIGURE OUTPUT "${DIR}/list" CONTENT "F3E371080608BA6D  empty\n\n"
    @ONLY NEWLINE_STYLE CRLF) # file(WRITE) would turn \r\n into \r\r\n on Windows
run(0 "^empty: OK\n$" -c list)
foreach(line "f3e371080608ba6  empty" "f3e371080608ba6d empty" "f3e371080608ba6d" "f3e371080608ba6d  "
             "f3e371080608ba6x  empty" "f3e371080608  empty" "0  f3e371080608ba6d  empty"
             "s  f3e371080608ba6d  empty" "s0 f3e371080608ba6d  empty" "sf3e371080608ba6d  empty"
             "ZXH64   s0  f3e371080608ba6d  empty"
             "ZXH64 (empty) = f3e371080608ba6" "ZXH64 (empty) = f3e371080608ba6x"
             "ZXH32 (empty) = f3e371080608ba6d" "ZXH48 (empty) = f3e371080608" "ZXH64 (empty)"
             "ZXH64 () = f3e371080608ba6d" "ZXH64 (empty = f3e371080608ba6d" "ZXH64 = f3e371080608ba6d"
             "ZXH64(empty) = f3e371080608ba6d" "ZXH64_s (empty) = f3e371080608ba6d"
             "XXH64 (empty) = f3e371080608ba6d")
    file(WRITE "${DIR}/list" "${line}\n")
    run(1 "^$" -c list)
    file(WRITE "${DIR}/list" "f3e371080608ba6d  empty\n${line}")
    run(1 "^empty: OK\n$" -c list)
endforeach()
run(1 "^$" -c empty)

if(NOT CMAKE_HOST_WIN32)
    file(WRITE "${DIR}/back\\slash" "x")
    run(0 "^.[0-9a-f]+  back....slash\n$|^.[0-9a-f]+  back..slash\n$" "back\\slash")
    file(WRITE "${DIR}/list" "${out}")
    run(0 "^.back..slash: OK\n$" -c list)
endif()

# A name with line breaks stays on one line: it cannot forge the result of another file.
set(forged [[x\ngood: OK\r\ny]])
file(WRITE "${DIR}/list" "\\f3e371080608ba6d  ${forged}\n")
run(1 "^.x.ngood: OK.r.ny: [^\n]*\n$" -c list)

# Names are UTF-8 on every system. Lists may start with a byte order mark or be in UTF-16.
set(name "é日😀")
file(WRITE "${DIR}/${name}" "")
run(0 "^f3e371080608ba6d  ${name}\n$" "${name}")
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
    run(0 "^ZXHASH CLI v[^\n]*\nPrint or check [^\n]*\n\nUsage: " ${option})
endforeach()
foreach(option -V --version)
    run(0 "^ZXHASH CLI v[0-9.]+ \\(build [a-z0-9_]+ (32|64)-bit (LE|BE) \\+ [A-Z0-9-]+\\), by " ${option})
endforeach()

# Seeds: decimal or hexadecimal, up to 2^64 - 1; kept in the list, so that -c needs none.
foreach(seed 42 0x2a 0X2A)
    run(0 "^s42  651af56240bfc701  empty\n$" -s ${seed} empty)
endforeach()
run(0 "^f3e371080608ba6d  empty\n$" -s0 empty)
run(0 "^s18446744073709551615  [0-9a-f]+  empty\n$" --seed=0xffffffffffffffff -a128 empty)
file(WRITE "${DIR}/list" "${out}")
run(0 "^empty: OK\n$" -c list)
file(WRITE "${DIR}/list" "s43  651af56240bfc701  empty\ns  f3e371080608ba6d  empty\n")
run(1 "^empty: FAILED\n$" -c list)

# --tag, which -c reads as well.
file(WRITE "${DIR}/a b" "zxhash")
run(0 "^ZXH64 .empty. = f3e371080608ba6d\nZXH64 .a b. = [0-9a-f]+\n$" --tag empty "a b" -a64)
run(0 "^ZXH32 .empty. = f5ebcb65\n$" --tag -a 32 empty)
run(0 "^ZXH64_s42 .empty. = 651af56240bfc701\n$" --tag -s 42 empty)
file(WRITE "${DIR}/a) = f3e371080608ba6d" "x")
foreach(bits 32 64 128)
    foreach(seed 0 7)
        run(0 "^ZXH${bits}" --tag -a${bits} -s${seed} empty "a) = f3e371080608ba6d")
        file(WRITE "${DIR}/list" "${out}")
        run(0 "^empty: OK\na. = f3e371080608ba6d: OK\n$" -c list)
    endforeach()
endforeach()
file(WRITE "${DIR}/list" "ZXH64 (empty) = F3E371080608BA6D\ns42  651af56240bfc701  empty\nZXH64_s43 (empty) = 651af56240bfc701\n")
run(1 "^empty: OK\nempty: OK\nempty: FAILED\n$" -c list)
if(NOT CMAKE_HOST_WIN32)
    run(0 "^.ZXH64 .back..slash. = [0-9a-f]+\n$" --tag "back\\slash")
    file(WRITE "${DIR}/list" "${out}")
    run(0 "^.back..slash: OK\n$" -c list)
endif()
run(2 "^$" --tag -c list)
run(2 "^$" --tag -j empty)

# Options after files, grouped, with = or attached.
run(0 "^f5ebcb65  empty\n$" empty --algo=32)
file(WRITE "${DIR}/list" "f3e371080608ba6d  empty\n")
run(0 "^$" list -cq)

run(2 "^$" -a 65 empty)
run(2 "^$" -a)
run(2 "^$" -a "" empty)
foreach(seed "" -1 " 1" 1x 0x 0x-1 0x0x2a 18446744073709551616)
    run(2 "^$" "--seed=${seed}" empty)
endforeach()
run(2 "^$" --nope)
run(2 "^$" -cx list)
run(2 "^$" --check=1 list)
run(2 "^$" -c -a 64 list)
run(2 "^$" -c -s 1 list)

# Comments and empty lines.
file(WRITE "${DIR}/list" "# 100% intact\n\nf3e371080608ba6d  empty\n#\n")
run(0 "^empty: OK\n$" -c list)
file(WRITE "${DIR}/list" "# nothing else\n")
run(1 "^$" -c list)
file(WRITE "${DIR}/list" " # not at the start\nf3e371080608ba6d  empty\n")
run(1 "^empty: OK\n$" -c list)

# expect_err(<regex>): stderr of the last run.
function(expect_err expected)
    if(NOT err MATCHES "${expected}")
        message(SEND_ERROR "stderr: ${err}\n expected: ${expected}")
    endif()
endfunction()

# --warn: line numbers count every line.
file(WRITE "${DIR}/list" "# comment\n\nbad\nf3e371080608ba6d  empty\nworse\n")
foreach(option -w --warn)
    run(1 "^empty: OK\n$" -c ${option} list)
    expect_err("^zxhsum: list:3: not understood\nzxhsum: list:5: not understood\nzxhsum: WARNING: 2 line")
endforeach()
run(1 "^empty: OK\n$" -c list)
expect_err("^zxhsum: WARNING: 2 line[^\n]*\n$")

# --status: errors only.
run(1 "^$" -c --status list)
expect_err("^$")
run(1 "^$" -cqwj --status list)
expect_err("^$")
file(WRITE "${DIR}/list" "f3e371080608ba6d  empty\n")
run(0 "^$" -c --status list)
expect_err("^$")
file(WRITE "${DIR}/list" "s1  f3e371080608ba6d  empty\n")
run(1 "^$" -c --status list)
expect_err("^$")
file(WRITE "${DIR}/list" "f3e371080608ba6d  gone\n")
run(1 "^$" -c --status list)
expect_err("^zxhsum: gone: [^\n]*\n$")

# --ignore-missing: at least one file per list.
run(1 "^$" -c --ignore-missing list)
expect_err("^zxhsum: list: all the files are missing\n$")
file(WRITE "${DIR}/some" "f3e371080608ba6d  gone\nf3e371080608ba6d  empty\n")
run(0 "^empty: OK\n$" -c --ignore-missing some)
expect_err("^$")
run(0 "^{\"file\":\"empty\",\"status\":\"ok\"}\n$" -cj --ignore-missing some)
run(1 "^empty: OK\n$" -c --ignore-missing some list)
file(APPEND "${DIR}/some" "s1  f3e371080608ba6d  empty\n")
run(1 "^empty: OK\nempty: FAILED\n$" -c --ignore-missing some)
file(WRITE "${DIR}/list" "f3e371080608ba6d  gone\nbad\n")
run(1 "^$" -c --ignore-missing list)
expect_err("1 line.*all the files are missing")
if(NOT CMAKE_HOST_WIN32) # other failures are not skipped
    file(WRITE "${DIR}/list" "f3e371080608ba6d  empty\nf3e371080608ba6d  empty/x\n")
    run(1 "^empty: OK\nempty/x: FAILED to read\n$" -c --ignore-missing list)
endif()

# --files-from.
file(WRITE "${DIR}/a b" "zxhash")
file(WRITE "${DIR}/#c" "")
file(WRITE "${DIR}/names" "empty\n\na b\n#c\n")
run(0 "^f3e371080608ba6d  empty\n[0-9a-f]+  a b\nf3e371080608ba6d  #c\n$"
    --files-from names)
file(WRITE "${DIR}/list" "${out}")
run(0 "^empty: OK\na b: OK\n#c: OK\n$" -c list)
run(0 "^s7  [0-9a-f]+  empty\n" names --files-from -a32 -s7)
run(0 "^{\"file\":\"empty\",\"function\"" --files-from -j names)
run(0 "^ZXH64 .empty. = f3e371080608ba6d\n" --files-from --tag names)
set(INPUT names)
run(0 "  empty\n[^\n]*  a b\n[^\n]*  #c\n$" --files-from)
run(0 "  empty\n[^\n]*  a b\n[^\n]*  #c\n$" --files-from -)
unset(INPUT)
file(CONFIGURE OUTPUT "${DIR}/names" CONTENT "gone\n${name}" @ONLY NEWLINE_STYLE CRLF)
run(1 "^f3e371080608ba6d  ${name}\n$" --files-from names)
expect_err("^zxhsum: gone: [^\n]*\n$")
file(WRITE "${DIR}/names" "${mark}empty\n")
run(0 "  empty\n$" --files-from names)
file(WRITE "${DIR}/names" "-\nempty\n")
set(INPUT names)
run(1 "^f3e371080608ba6d  empty\n$" --files-from)
unset(INPUT)
file(WRITE "${DIR}/names" "\n\n")
foreach(list empty names)
    run(1 "^$" --files-from ${list})
    expect_err("no file name found")
endforeach()
run(1 "^$" --files-from gone)
foreach(encoding utf16le utf16be) # lines 2 and 3 are damaged
    run(1 "^$" --files-from ${encoding}-damaged.txt)
    expect_err("${encoding}-damaged.txt:2: not understood\n.*${encoding}-damaged.txt:3: not understood\n$")
endforeach()
if(NOT CMAKE_HOST_WIN32)
    file(WRITE "${DIR}/names" "\\back\\\\slash\n")
    run(0 "back.*slash\n$" --files-from names)
    file(WRITE "${DIR}/names" "\\empt\\y\nempty\n") # unknown escape
    run(1 "^f3e371080608ba6d  empty\n$" --files-from names)
    expect_err("^zxhsum: names:1: not understood\n$")

    # Not escaped: another file than "empty".
    file(WRITE "${DIR}/\\empty" "x")
    file(WRITE "${DIR}/names" "\\empty\n")
    run(0 "^.[0-9a-f]+  ..empty\n$" --files-from names)
    if(out MATCHES "f3e371080608ba6d")
        message(SEND_ERROR "--files-from read another file: ${out}")
    endif()

    # A final carriage return is kept if that file exists.
    file(WRITE "${DIR}/empty\r" "x")
    file(WRITE "${DIR}/names" "empty\r\n#c\r\n\r\n")
    run(0 "^.[0-9a-f]+  empty.r\nf3e371080608ba6d  #c\n$" --files-from names)
    if(out MATCHES "f3e371080608ba6d  empty")
        message(SEND_ERROR "--files-from read another file: ${out}")
    endif()
    file(REMOVE "${DIR}/empty\r")
    run(0 "^f3e371080608ba6d  empty\nf3e371080608ba6d  #c\n$" --files-from names)

    # Also if it is a broken link.
    file(CREATE_LINK missing "${DIR}/empty\r" SYMBOLIC)
    file(WRITE "${DIR}/names" "empty\r\n")
    run(1 "^$" --files-from names)
    expect_err("empty.r: ")
    file(REMOVE "${DIR}/empty\r")

    # An escaped one always is.
    file(WRITE "${DIR}/names" "\\empty\\r\n")
    run(1 "^$" --files-from names)
    expect_err("empty.r: ")
    file(WRITE "${DIR}/names" "\\back\\\\slash\r\n")
    run(0 "back..slash\n$" --files-from names)
endif()

foreach(option -q -w --status --ignore-missing)
    run(2 "^$" ${option} empty)
    run(2 "^$" --files-from ${option} names)
endforeach()
run(2 "^$" -c --files-from list)
run(2 "^$" --files-from=names)

# Threads: the same output, in the same order. "large" is read by several threads, "big" is not.
string(REPEAT "0123456789abcdef" 400001 large)
file(WRITE "${DIR}/large" "${large}")
unset(large)
set(names large empty gone big "a b" large)
foreach(i RANGE 1 300)
    list(APPEND names "a b" empty)
endforeach()
run(1 "^[0-9a-f]+  large\n" -T 1 -a 128 ${names})
set(expected_out "${out}")
set(expected_err "${err}")
file(WRITE "${DIR}/list" "${out}bad\nf3e371080608ba6d  gone\ns1  f3e371080608ba6d  empty\n")
run(1 "" -c -w list)
set(expected_check_out "${out}")
set(expected_check_err "${err}")
foreach(threads 0 2 3 16)
    run(1 "" --threads=${threads} -a 128 ${names})
    if(NOT out STREQUAL expected_out OR NOT err STREQUAL expected_err)
        message(SEND_ERROR "-T ${threads}: another output\n${out}${err}")
    endif()
    run(1 "" -T${threads} -c -w list)
    if(NOT out STREQUAL expected_check_out OR NOT err STREQUAL expected_check_err)
        message(SEND_ERROR "-T ${threads} -c: another output\n${out}${err}")
    endif()
endforeach()
file(WRITE "${DIR}/names" "large\n-\nempty\n")
set(INPUT names)
run(1 "^[0-9a-f]+  large\nf3e371080608ba6d  empty\n$" -T4 --files-from)
set(INPUT big)
run(0 "^f3e371080608ba6d  empty\n57b7d11e8cff0fda  -\nf3e371080608ba6d  empty\n$" -T4 empty - empty)
unset(INPUT)
# No more threads than files that may be open. Emulators need some, and ctest leaves 3 open.
if(NOT CMAKE_HOST_WIN32 AND NOT EMULATOR)
    set(names "")
    foreach(i RANGE 1 64)
        list(APPEND names large)
    endforeach()
    string(REPLACE ";" "\n" lines "${names}")
    file(WRITE "${DIR}/names" "${lines}\n")
    foreach(limit 5 10)
        foreach(args "${names}" "--files-from;names")
            execute_process(
                COMMAND sh -c "exec 3>&- 4>&- && ulimit -n ${limit} && exec \"$@\"" sh "${ZXHSUM}" -T 64 ${args}
                WORKING_DIRECTORY "${DIR}"
                RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err)
            string(REGEX MATCHALL "  large\n" out "${out}")
            list(LENGTH out count)
            if(NOT rc STREQUAL 0 OR NOT count EQUAL 64)
                message(SEND_ERROR "-T 64, ${limit} open files: status ${rc}, ${count} hashes\n${err}")
            endif()
        endforeach()
    endforeach()
endif()
# On macOS, /dev/fd/3 shares the position of the open file.
if(NOT CMAKE_HOST_WIN32 AND NOT EMULATOR)
    foreach(threads 1 4)
        execute_process(
            COMMAND sh -c "exec 3<large && dd bs=1000 count=1 <&3 >skipped && exec \"$@\"" sh
                "${ZXHSUM}" -T ${threads} /dev/fd/3 empty /dev/fd/3
            WORKING_DIRECTORY "${DIR}"
            RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_QUIET)
        if(threads EQUAL 1)
            set(expected_out "${rc} ${out}")
        elseif(NOT "${rc} ${out}" STREQUAL expected_out)
            message(SEND_ERROR "-T ${threads}, open file: ${rc} ${out}\n expected: ${expected_out}")
        endif()
    endforeach()
endif()
# No result waits for a list or a slow file. Seen on the errors, which are not buffered.
if(NOT CMAKE_HOST_WIN32 AND NOT EMULATOR)
    set(line "zxhsum: gone: [^\n]*\n")
    set(run_slow "mkfifo err slow && { \"$0\" -T 2 \"$@\" 2>err & } && exec 4<err 3>slow")
    foreach(args "--files-from;slow" "gone;gone;gone;slow")
        file(REMOVE "${DIR}/err" "${DIR}/slow")
        execute_process(
            COMMAND sh -c "${run_slow} && for i in 1 2 3; do
                case $1 in --*) echo gone >&3 ;; esac; read -r line <&4 && echo \"$line\"; done"
                "${ZXHSUM}" ${args}
            WORKING_DIRECTORY "${DIR}" TIMEOUT 20
            RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err)
        if(NOT rc STREQUAL 0 OR NOT out MATCHES "^${line}${line}${line}([0-9a-f]+  slow\n)?$")
            message(SEND_ERROR "-T 2 ${args}: late results, ${rc}\n${out}${err}")
        endif()
    endforeach()
endif()
# Fewer threads with little memory, where ulimit -v works.
if(NOT CMAKE_HOST_WIN32 AND NOT EMULATOR)
    foreach(limit 20000 50000 200000)
        foreach(threads 1 256)
            execute_process(
                COMMAND sh -c "ulimit -v ${limit} && exec \"$@\"" sh "${ZXHSUM}" -T ${threads}
                    empty large empty
                WORKING_DIRECTORY "${DIR}"
                RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err)
            if(threads EQUAL 1)
                set(expected_rc "${rc}")
                set(expected_out "${out}")
            elseif(expected_rc STREQUAL 0 AND NOT "${rc} ${out}" STREQUAL "0 ${expected_out}")
                message(SEND_ERROR "-T ${threads}, ${limit} KB: status ${rc}\n${out}${err}")
            endif()
        endforeach()
    endforeach()
endif()
foreach(threads -1 1x 257 "")
    run(2 "^$" "--threads=${threads}" empty)
endforeach()
run(2 "^$" empty -T)

# Colors: none in a pipe unless asked for, and never in hashes, which -c reads back.
string(ASCII 27 esc)
file(WRITE "${DIR}/list" "f3e371080608ba6d  empty\ns1  f3e371080608ba6d  empty\nf3e371080608ba6d  gone\n")
foreach(color "" --color=auto --color=never)
    run(1 "^empty: OK\nempty: FAILED\ngone: FAILED to read\n$" -c ${color} list)
    if(err MATCHES "${esc}")
        message(SEND_ERROR "zxhsum -c ${color}: colors in stderr: ${err}")
    endif()
endforeach()
run(1 "^empty: ${esc}.1;32mOK${esc}.0m\nempty: ${esc}.1;31mFAILED${esc}.0m\ngone: ${esc}.1;31mFAILED to read${esc}.0m\n$"
    -c --color always list)
if(NOT err MATCHES "zxhsum: ${esc}.1;33mWARNING:${esc}.0m 1 corrupted")
    message(SEND_ERROR "zxhsum -c --color always: no colors in stderr: ${err}")
endif()
run(0 "^f3e371080608ba6d  empty\n$" --color=always empty)
run(2 "^$" --color=blue -c list)
run(2 "^$" --color)

# JSON: one object per line, without colors.
run(0 "^{\"file\":\"empty\",\"function\":\"ZXH64\",\"seed\":\"42\",\"hash\":\"651af56240bfc701\"}\n$"
    -j -s 42 empty)
run(0 "^{\"file\":\"${name}\"," --json --color=always "${name}")
run(1 "^{\"file\":\"empty\",\"status\":\"ok\"}\n{\"file\":\"empty\",\"status\":\"corrupted\"}\n{\"file\":\"gone\",\"status\":\"unreadable\"}\n$"
    -cj --color=always list)
run(1 "^{\"file\":\"empty\",\"status\":\"corrupted\"}\n{[^\n]*unreadable\"}\n$" -cqj list)
file(WRITE "${DIR}/list" "\\f3e371080608ba6d  a\"\\\\\\n\n")
run(1 "^{\"file\":\"a.\"..?.?.?u000a\",\"status\":\"unreadable\"}\n$" -c -j list)
run(2 "^$" --json=1 empty)

# Benchmark: the speeds vary, not the lines. Each run takes about a second.
set(speed " +[0-9.]+ MB/s +[0-9.]+ hashes/s\n")
run(0 "^ZXHASH CLI v[^\n]*\nSample: 102400 bytes, best of 1 run.s.\nZXH32${speed}ZXH64${speed}ZXH128${speed}$"
    --bench --iterations=1)
run(0 "^ZXHASH CLI v[^\n]*\nbig: 640000 bytes, best of 3 run.s.\nZXH32${speed}$" -b -a 32 big)
set(INPUT big)
run(1 "^{\"file\":\"-\",\"size\":640000,\"function\":\"ZXH128\",\"seed\":\"7\",\"backend\":\"[a-z0-9]+\",\"threads\":1,\"iterations\":1,\"speed_mbps\":[0-9.]+,\"hashes_per_second\":[0-9.]+}\n$"
    -bj -i1 -a128 -s7 - empty gone)
unset(INPUT)
expect_err("^zxhsum: empty: nothing to measure[^\n]*\nzxhsum: gone: [^\n]*\n$")
# Threads: a system without them runs one.
run(0 "^ZXHASH CLI v[^\n]*\nbig: 640000 bytes, (3 threads, )?best of 2 run.s.\nZXH64${speed}$"
    -b -T 3 -i 2 -a 64 big)
set(line "\"size\":[0-9]+,\"function\":\"ZXH32\",[^\n]*,\"threads\":[13],\"iterations\":1,[^\n]*}\n")
run(0 "^{\"file\":\"big\",${line}{\"file\":\"a b\",${line}$" -bj -T3 -i1 -a32 big "a b")
foreach(count 0 -1 1x 1001 "")
    run(2 "^$" -b "--iterations=${count}")
endforeach()
run(2 "^$" -b -i)
run(2 "^$" -i 3 empty)
foreach(option -c --files-from --tag -q)
    run(2 "^$" -b ${option} empty)
endforeach()
