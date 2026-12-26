# MachineInterface_UsageErrors_events (spec 067, T116; FR-019, D4, D7): the usage errors of `--events`.
#
#   `--events` with no value, with an empty value, with `fd:` and no number     status 1, a message that names --events on stderr (also with
#                                                                                -q), nothing rendered
#   `--events` twice, with the same destination and with another                 status 1; the first stream keeps its events: session, a
#                                                                                diagnostic RIE_CONSISTENCY / RIE_ERROR that names --events,
#                                                                                session_end 1; the second destination is not created
#   `--events` with -r, -c or -k                                                 status 1, the same diagnostic in the stream, nothing rendered
#   `--capabilities` with `--events`                                             status 1, a message that names --capabilities on stderr (also
#                                                                                with -q), nothing rendered, nothing on stdout
# and the controls: `--events` with a scene alone renders and has a stream of `session` and `session_end` (a check that refused the option
# always would pass the cases above). The destinations are paths, so the stream is read from a file.
#
#   cmake -DORENDER=<exe> -DSCENES=<dir> -DWORK=<dir> -DSHADERS=<path> -DORENDERHOME=<dir> -DDISPLAYS=<dir> -P test_usage_errors_events.cmake
cmake_minimum_required(VERSION 3.19)
include("${CMAKE_CURRENT_LIST_DIR}/capabilities_common.cmake")

foreach(_v ORENDER SCENES WORK SHADERS ORENDERHOME DISPLAYS)
    if(NOT DEFINED ${_v} OR "${${_v}}" STREQUAL "")
        message(FATAL_ERROR "UsageErrorsEvents: ${_v} is not set")
    endif()
endforeach()
foreach(_v ORENDER SCENES)
    if(NOT EXISTS "${${_v}}")
        message(FATAL_ERROR "UsageErrorsEvents: ${${_v}} does not exist")
    endif()
endforeach()

set(environment "SHADERS=${SHADERS}" "ORENDERHOME=${ORENDERHOME}" "DISPLAYS=${DISPLAYS}")

# fresh_directory(<name>): a directory of its own with the scene in it, so a case sees only its own files
function(fresh_directory name out)
    set(dir "${WORK}/${name}")
    mi_clear_directory("${dir}")
    file(COPY "${SCENES}/one_frame.rib" DESTINATION "${dir}")
    set(${out} "${dir}" PARENT_SCOPE)
endfunction()

# run_in(<dir> <label> <arguments...>): the program in <dir>; sets <label>_OUT, _ERR and _RC
# The token @EMPTY@ stands for an empty argument (an empty element would vanish from a list); a shell puts it back.
function(run_in dir label)
    execute_process(COMMAND sh -c [=[for a in "$@"; do if [ "$a" = "@EMPTY@" ]; then set -- "$@" ""; else set -- "$@" "$a"; fi; shift; done; exec "$@"]=]
        sh ${CMAKE_COMMAND} -E env ${environment} "${ORENDER}" ${ARGN}
        WORKING_DIRECTORY "${dir}"
        INPUT_FILE /dev/null
        TIMEOUT 30
        OUTPUT_VARIABLE out ERROR_VARIABLE err RESULT_VARIABLE rc)
    set(${label}_OUT "${out}" PARENT_SCOPE)
    set(${label}_ERR "${err}" PARENT_SCOPE)
    set(${label}_RC "${rc}" PARENT_SCOPE)
endfunction()

# stream_events(<out prefix> <file>): the lines of a JSON Lines file, one variable each, without any list splitting (a message holds ; and [ ])
#   <prefix>_COUNT, <prefix>_0, <prefix>_1, ...
function(stream_events prefix file)
    set(count 0)
    if(EXISTS "${file}")
        file(READ "${file}" text)
        while(NOT "${text}" STREQUAL "")
            string(FIND "${text}" "\n" at)
            if(at EQUAL -1)
                set(line "${text}")
                set(text "")
            else()
                string(SUBSTRING "${text}" 0 ${at} line)
                math(EXPR next "${at} + 1")
                string(SUBSTRING "${text}" ${next} -1 text)
            endif()
            if(NOT "${line}" STREQUAL "")
                set(${prefix}_${count} "${line}" PARENT_SCOPE)
                math(EXPR count "${count} + 1")
            endif()
        endwhile()
    endif()
    set(${prefix}_COUNT ${count} PARENT_SCOPE)
endfunction()

# field(<out> <line> <name>): a member of an event, or the empty string when the line has none
function(field out line name)
    string(JSON value ERROR_VARIABLE problem GET "${line}" "${name}")
    if(problem)
        set(value "")
    endif()
    set(${out} "${value}" PARENT_SCOPE)
endfunction()

# expect_refused(<what> <rc> <err> <out> <part>): the status is 1, stderr names <part>, stdout is empty
function(expect_refused what rc err out part)
    caps_check("${what}: status" "${rc}" "1")
    caps_contains("${what}: stderr names ${part}" "${err}" "${part}")
    caps_check("${what}: stdout" "${out}" "")
endfunction()

# expect_absent(<what> <path>): the file does not exist (a check that counts: a missing file passes, an existing one fails)
function(expect_absent what path)
    if(EXISTS "${path}")
        caps_check("${what}" "${path} exists" "it does not exist")
    else()
        caps_check("${what}" "absent" "absent")
    endif()
endfunction()

# --- a value that is missing or malformed -----------------------------------------------------------------------------------------

foreach(spec IN ITEMS "no value|NONE" "an empty value|EMPTY" "fd: without a number|fd:" "fd: with letters|fd:abc")
    string(REPLACE "|" ";" parts "${spec}")
    list(GET parts 0 what)
    list(GET parts 1 value)
    foreach(quiet IN ITEMS "" "-q")
        string(MAKE_C_IDENTIFIER "bad_${what}${quiet}" key)
        fresh_directory("${key}" dir)
        if(value STREQUAL "NONE")
            set(arguments ${quiet} one_frame.rib --events)
        elseif(value STREQUAL "EMPTY")
            set(arguments ${quiet} --events @EMPTY@ one_frame.rib)
        else()
            set(arguments ${quiet} --events "${value}" one_frame.rib)
        endif()
        run_in("${dir}" ${key} ${arguments})
        expect_refused("--events with ${what} ${quiet}" "${${key}_RC}" "${${key}_ERR}" "${${key}_OUT}" "--events")
        expect_absent("--events with ${what} ${quiet}: nothing is rendered" "${dir}/one_frame.tif")
    endforeach()
endforeach()

# --- --events twice ---------------------------------------------------------------------------------------------------------------

foreach(spec IN ITEMS "the same destination|a.jsonl|a.jsonl" "another destination|a.jsonl|b.jsonl")
    string(REPLACE "|" ";" parts "${spec}")
    list(GET parts 0 what)
    list(GET parts 1 first)
    list(GET parts 2 second)
    string(MAKE_C_IDENTIFIER "twice_${what}" key)
    fresh_directory("${key}" dir)
    run_in("${dir}" ${key} --events ${first} --events ${second} one_frame.rib)
    caps_check("--events twice, ${what}: status" "${${key}_RC}" "1")
    caps_contains("--events twice, ${what}: stderr names --events" "${${key}_ERR}" "--events")
    expect_absent("--events twice, ${what}: nothing is rendered" "${dir}/one_frame.tif")
    if(NOT first STREQUAL second)
        expect_absent("--events twice, ${what}: the second destination is not created" "${dir}/${second}")
    endif()
    stream_events(ev "${dir}/${first}")
    caps_true("--events twice, ${what}: the first stream has events (${ev_COUNT})" "${ev_COUNT}")
    if(ev_COUNT GREATER 0)
        field(first_type "${ev_0}" type)
        caps_check("--events twice, ${what}: the first event is session" "${first_type}" "session")
        math(EXPR last "${ev_COUNT} - 1")
        field(last_type "${ev_${last}}" type)
        field(last_exit "${ev_${last}}" exit)
        caps_check("--events twice, ${what}: the last event is session_end" "${last_type}" "session_end")
        caps_check("--events twice, ${what}: session_end exit" "${last_exit}" "1")
        set(found FALSE)
        foreach(i RANGE 0 ${last})
            field(t "${ev_${i}}" type)
            if(t STREQUAL "diagnostic")
                field(codeName "${ev_${i}}" codeName)
                field(severityName "${ev_${i}}" severityName)
                field(message "${ev_${i}}" message)
                if(codeName STREQUAL "RIE_CONSISTENCY" AND severityName STREQUAL "RIE_ERROR" AND message MATCHES "--events")
                    set(found TRUE)
                endif()
            endif()
        endforeach()
        caps_true("--events twice, ${what}: a diagnostic RIE_CONSISTENCY / RIE_ERROR names --events" "${found}")
    endif()
endforeach()

# --- --events with -r, -c or -k ---------------------------------------------------------------------------------------------------

foreach(what IN ITEMS -r -c -k)
    if(what STREQUAL "-r")
        set(options -r)
    elseif(what STREQUAL "-c")
        set(options -c 5999)
    else()
        set(options -k localhost)
    endif()
    string(MAKE_C_IDENTIFIER "with_${what}" key)
    fresh_directory("${key}" dir)
    run_in("${dir}" ${key} --events ev.jsonl ${options} one_frame.rib)
    caps_check("--events with ${what}: status" "${${key}_RC}" "1")
    caps_contains("--events with ${what}: stderr names --events" "${${key}_ERR}" "--events")
    caps_contains("--events with ${what}: stderr names ${what}" "${${key}_ERR}" "${what}")
    expect_absent("--events with ${what}: nothing is rendered" "${dir}/one_frame.tif")
    stream_events(ev "${dir}/ev.jsonl")
    caps_true("--events with ${what}: the stream has events (${ev_COUNT})" "${ev_COUNT}")
    if(ev_COUNT GREATER 0)
        math(EXPR last "${ev_COUNT} - 1")
        field(last_type "${ev_${last}}" type)
        field(last_exit "${ev_${last}}" exit)
        caps_check("--events with ${what}: the last event is session_end" "${last_type}" "session_end")
        caps_check("--events with ${what}: session_end exit" "${last_exit}" "1")
        set(found FALSE)
        foreach(i RANGE 0 ${last})
            field(t "${ev_${i}}" type)
            if(t STREQUAL "diagnostic")
                field(codeName "${ev_${i}}" codeName)
                field(severityName "${ev_${i}}" severityName)
                if(codeName STREQUAL "RIE_CONSISTENCY" AND severityName STREQUAL "RIE_ERROR")
                    set(found TRUE)
                endif()
            endif()
        endforeach()
        caps_true("--events with ${what}: a diagnostic RIE_CONSISTENCY / RIE_ERROR is in the stream" "${found}")
    endif()
endforeach()

# --- --capabilities with --events -------------------------------------------------------------------------------------------------

foreach(quiet IN ITEMS "" "-q")
    foreach(order IN ITEMS "events first" "capabilities first")
        string(MAKE_C_IDENTIFIER "caps_${quiet}_${order}" key)
        fresh_directory("${key}" dir)
        if(order STREQUAL "events first")
            run_in("${dir}" ${key} ${quiet} --events ev.jsonl --capabilities)
        else()
            run_in("${dir}" ${key} ${quiet} --capabilities --events ev.jsonl)
        endif()
        caps_check("--capabilities with --events (${order}) ${quiet}: status" "${${key}_RC}" "1")
        caps_contains("--capabilities with --events (${order}) ${quiet}: stderr names --capabilities" "${${key}_ERR}" "--capabilities")
        caps_check("--capabilities with --events (${order}) ${quiet}: stdout" "${${key}_OUT}" "")
        file(GLOB images "${dir}/*.tif")
        caps_check("--capabilities with --events (${order}) ${quiet}: nothing rendered" "${images}" "")
    endforeach()
endforeach()

# --- the controls -----------------------------------------------------------------------------------------------------------------

fresh_directory("control" dir)
run_in("${dir}" control --events ev.jsonl one_frame.rib)
caps_check("control: --events with a scene, status" "${control_RC}" "0")
if(EXISTS "${dir}/one_frame.tif")
    caps_check("control: the scene was rendered" "yes" "yes")
else()
    caps_check("control: the scene was rendered" "one_frame.tif is missing" "yes")
endif()
stream_events(ev "${dir}/ev.jsonl")
caps_true("control: the stream has events (${ev_COUNT})" "${ev_COUNT}")
if(ev_COUNT GREATER 1)
    field(first_type "${ev_0}" type)
    math(EXPR last "${ev_COUNT} - 1")
    field(last_type "${ev_${last}}" type)
    field(last_exit "${ev_${last}}" exit)
    caps_check("control: the first event" "${first_type}" "session")
    caps_check("control: the last event" "${last_type}" "session_end")
    caps_check("control: session_end exit" "${last_exit}" "0")
endif()

caps_finish()
