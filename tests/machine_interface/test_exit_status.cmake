# MachineInterface_ExitStatus (spec 067, T058; FR-017, FR-018, SC-005, M6).
#
# One row for each way an orender run can end, as contracts/exit-status.md lists them. Each row runs orender once and checks two things, kept
# apart so that a failure says which:
#   - "<row>: status": the status of the run, by the contract's numbers (success 0, error 255);
#   - "<row>: table": that number is the number the table in src/orender/exitStatus.h gives the row's status name (the test reads the header).
# The rows:
#   success                    one_frame.rib                                                         0
#   parse error                syntax_error.rib                                                      255
#   stray character            `@` in the world block (GitHub #373 is on the tree)                  255
#   refused frame              Hider "photon" with Integrator "direct"                               255
#   every display failing      the display_fixture module with "string behaviour" ["fail"]          255
#   every display failing, no FrameBegin   the same scene without FrameBegin: the message names no frame               255
#   every display failing at its data call   "string behaviour" ["faildata"]: the first tile disables the only display (Frame 1: ...)   255
#   ... at its data call, no FrameBegin      the same scene without FrameBegin: the message names no frame                                  255
#   ErrorHandler "abort"       a syntax error under ErrorHandler "abort"                             255
#   -q with an error           syntax_error.rib with -q: nothing on stderr, the same status         255
#   a start-up error           -s to a port nobody listens on: the error is reported, the status    0
#   a damaged gzip scene (M6)  deflate bytes changed in the middle: a RIB error on stderr           255 (flex's own exit, 2, before the fix)
# The gzip scene is made here, from one_frame.rib: gzip, then eight bytes overwritten at half the file (T-h: damage in the middle makes
# gzread fail; a truncated file only returns less data and is an ordinary syntax error).
#
#   cmake -DORENDER=<exe> -DSCENES=<dir> -DWORK=<dir> -DSHADERS=<path> -DORENDERHOME=<dir> -DDISPLAYS=<dir> -DMODULES=<dir with
#         display_fixture.dsply> -DEXITSTATUS_H=<src/orender/exitStatus.h> -DGZIP=<gzip> -P test_exit_status.cmake
cmake_minimum_required(VERSION 3.19)
include("${CMAKE_CURRENT_LIST_DIR}/capabilities_common.cmake")

foreach(_v ORENDER SCENES WORK SHADERS ORENDERHOME DISPLAYS MODULES EXITSTATUS_H GZIP)
    if(NOT DEFINED ${_v} OR "${${_v}}" STREQUAL "")
        message(FATAL_ERROR "ExitStatus: ${_v} is not set")
    endif()
endforeach()
foreach(_v ORENDER SCENES MODULES)
    if(NOT EXISTS "${${_v}}")
        message(FATAL_ERROR "ExitStatus: ${${_v}} does not exist")
    endif()
endforeach()
if(NOT EXISTS "${MODULES}/display_fixture.dsply")
    message(FATAL_ERROR "ExitStatus: ${MODULES}/display_fixture.dsply does not exist")
endif()

mi_clear_directory("${WORK}")

# --- the table of src/orender/exitStatus.h: X(<name>, <number or expression>, "<meaning>") ----------------------------------------------
set(header "")
if(EXISTS "${EXITSTATUS_H}")
    file(READ "${EXITSTATUS_H}" header)
endif()
caps_nonempty("exitStatus.h is readable and not empty" "${header}")
foreach(name success usage error interrupted terminated)
    set(table_${name} "<absent>")
    if(header MATCHES "X\\(${name}, *([^,]+),")
        string(STRIP "${CMAKE_MATCH_1}" table_${name})
    endif()
endforeach()
# the three plain numbers of the contract; the other two are computed from the signal numbers, so only their names are checked
caps_check("table: success is 0" "${table_success}" "0")
caps_check("table: usage is 1" "${table_usage}" "1")
caps_check("table: error is 255" "${table_error}" "255")
foreach(name interrupted terminated)
    if("${table_${name}}" STREQUAL "<absent>")
        caps_true("table: ${name} has a row" 0)
    else()
        caps_true("table: ${name} has a row" 1)
    endif()
endforeach()

set(number_success 0)
set(number_error 255)

# --- the scenes: one_frame.rib with one change each --------------------------------------------------------------------------------------
file(READ "${SCENES}/one_frame.rib" base)
file(COPY "${SCENES}/one_frame.rib" "${SCENES}/syntax_error.rib" DESTINATION "${WORK}")
string(REPLACE "Format 64 48 1" "Format 64 48 1\n    @" stray "${base}")
file(WRITE "${WORK}/stray.rib" "${stray}")
string(REPLACE "Format 64 48 1" "Format 64 48 1\n    Hider \"photon\"\n    Integrator \"direct\"" refused "${base}")
file(WRITE "${WORK}/refused.rib" "${refused}")
string(REPLACE "version 3.03" "version 3.03\nErrorHandler \"abort\"" abort "${base}")
string(REPLACE "Format 64 48 1" "Format 64 48 1\n    Frobnicate 1" abort "${abort}")
file(WRITE "${WORK}/abort.rib" "${abort}")
string(REPLACE "Display \"one_frame.tif\" \"file\" \"rgba\""
    "Display \"fixture.out\" \"display_fixture\" \"rgba\" \"string behaviour\" [\"fail\"]" faildisplay "${base}")
file(WRITE "${WORK}/fail_display.rib" "${faildisplay}")
# the same scene with no FrameBegin and FrameEnd: the frame has no number (the renderer holds -1), and the message says none
string(REPLACE "FrameBegin 1\n" "" faildisplay_bare "${faildisplay}")
string(REPLACE "FrameEnd" "" faildisplay_bare "${faildisplay_bare}")
file(WRITE "${WORK}/fail_display_bare.rib" "${faildisplay_bare}")
# a display whose data call fails (T072, "faildata"): it starts, the first tile disables it, the frame has no display left
string(REPLACE "\"string behaviour\" [\"fail\"]" "\"string behaviour\" [\"faildata\"]" faildata "${faildisplay}")
file(WRITE "${WORK}/fail_data.rib" "${faildata}")
string(REPLACE "\"string behaviour\" [\"fail\"]" "\"string behaviour\" [\"faildata\"]" faildata_bare "${faildisplay_bare}")
file(WRITE "${WORK}/fail_data_bare.rib" "${faildata_bare}")
file(MAKE_DIRECTORY "${WORK}/modules")
file(COPY "${MODULES}/display_fixture.dsply" DESTINATION "${WORK}/modules")

# the damaged gzip scene
execute_process(COMMAND "${GZIP}" -c "${WORK}/one_frame.rib" OUTPUT_FILE "${WORK}/good.rib.gz" RESULT_VARIABLE rc)
caps_check("gzip: the good scene is compressed" "${rc}" "0")
file(SIZE "${WORK}/good.rib.gz" gzSize)
if(gzSize GREATER 150)
    caps_true("gzip: the compressed scene is big enough to damage" 1)
else()
    caps_true("gzip: the compressed scene is big enough to damage" 0)
endif()
math(EXPR damageAt "${gzSize} / 2")
file(COPY_FILE "${WORK}/good.rib.gz" "${WORK}/damaged.rib.gz")
execute_process(COMMAND sh -c "printf '\\377\\377\\377\\377\\377\\377\\377\\377' | dd of=damaged.rib.gz bs=1 seek=${damageAt} conv=notrunc 2>/dev/null"
    WORKING_DIRECTORY "${WORK}" RESULT_VARIABLE rc)
caps_check("gzip: the scene is damaged" "${rc}" "0")
execute_process(COMMAND "${CMAKE_COMMAND}" -E compare_files "${WORK}/good.rib.gz" "${WORK}/damaged.rib.gz" RESULT_VARIABLE differ)
caps_check("gzip: the damaged scene differs from the good one" "${differ}" "1")
execute_process(COMMAND "${GZIP}" -t "${WORK}/damaged.rib.gz" RESULT_VARIABLE rc OUTPUT_QUIET ERROR_QUIET)
if("${rc}" STREQUAL "0")
    caps_true("gzip: gzip itself finds the damage" 0)
else()
    caps_true("gzip: gzip itself finds the damage" 1)
endif()

# --- the rows --------------------------------------------------------------------------------------------------------------------------
set(environment "SHADERS=${SHADERS}" "ORENDERHOME=${ORENDERHOME}" "DISPLAYS=${DISPLAYS}")

# row(<row> <status name> <expected stderr part or -> <environment list> <arguments...>)
function(row what name errPart env)
    string(MAKE_C_IDENTIFIER "${what}" label)
    caps_run(${label} "${env}" ${ARGN})
    caps_check("${what}: status" "${${label}_RC}" "${number_${name}}")
    caps_check("${what}: table" "${table_${name}}" "${number_${name}}")
    if(NOT "${errPart}" STREQUAL "-")
        caps_contains("${what}: stderr has [${errPart}]" "${${label}_ERR}" "${errPart}")
    endif()
    caps_check("${what}: stdout" "${${label}_OUT}" "")
    set(${label}_ERR "${${label}_ERR}" PARENT_SCOPE)
endfunction()

row("success" success - "${environment}" one_frame.rib)
if(EXISTS "${WORK}/one_frame.tif")
    caps_true("success: the image is written" 1)
else()
    caps_true("success: the image is written" 0)
endif()
row("parse error" error "RIB Parse error" "${environment}" syntax_error.rib)
row("stray character" error "RIB Parse error" "${environment}" stray.rib)
row("refused frame" error "cannot run integrator" "${environment}" refused.rib)
# the fifth exception of FR-001: one error, on one line, naming the frame when the scene numbers its frames (FrameBegin 1) and naming
# none when it does not
set(failing_environment "SHADERS=${SHADERS};ORENDERHOME=${ORENDERHOME};DISPLAYS=${WORK}/modules")
row("every display failing" error "Frame 1: every display failed to start, no image is written" "${failing_environment}" fail_display.rib)
caps_nonempty("every display failing: a message on stderr" "${every_display_failing_ERR}")
string(REGEX MATCHALL "\n" lines "${every_display_failing_ERR}")
list(LENGTH lines numLines)
caps_check("every display failing: one line on stderr" "${numLines}" "1")
row("every display failing, no FrameBegin" error "Every display failed to start, no image is written" "${failing_environment}" fail_display_bare.rib)
caps_lacks("every display failing, no FrameBegin: no frame number" "${every_display_failing__no_FrameBegin_ERR}" "Frame")
string(REGEX MATCHALL "\n" lines "${every_display_failing__no_FrameBegin_ERR}")
list(LENGTH lines numLines)
caps_check("every display failing, no FrameBegin: one line on stderr" "${numLines}" "1")
row("every display failing at its data call" error "Frame 1: every display failed, the image is not complete" "${failing_environment}" fail_data.rib)
string(REGEX MATCHALL "\n" lines "${every_display_failing_at_its_data_call_ERR}")
list(LENGTH lines numLines)
caps_check("every display failing at its data call: one line on stderr" "${numLines}" "1")
row("every display failing at its data call, no FrameBegin" error "Every display failed, the image is not complete" "${failing_environment}" fail_data_bare.rib)
caps_lacks("every display failing at its data call, no FrameBegin: no frame number" "${every_display_failing_at_its_data_call__no_FrameBegin_ERR}" "Frame")
string(REGEX MATCHALL "\n" lines "${every_display_failing_at_its_data_call__no_FrameBegin_ERR}")
list(LENGTH lines numLines)
caps_check("every display failing at its data call, no FrameBegin: one line on stderr" "${numLines}" "1")
row("ErrorHandler abort" error - "${environment}" abort.rib)
row("quiet with an error" error - "${environment}" -q syntax_error.rib)
caps_check("quiet with an error: stderr" "${quiet_with_an_error_ERR}" "")
# the render servers cannot be reached: the message is printed, the frames render, and the status stays 0 (the man page's last sentence)
row("start-up error" success "Failed to connect" "${environment}" -s 127.0.0.1:1 one_frame.rib)
row("damaged gzip scene" error "damaged.rib.gz" "${environment}" damaged.rib.gz)
caps_lacks("damaged gzip scene: no flex text" "${damaged_gzip_scene_ERR}" "flex")

caps_finish()
