# RibBinary_BindingsControls_<Case>_<Language> (spec 073, T085; FR-026): the output controls of the Python and Lua bindings.
#
#   Precedence   `Begin` resolves the stored Option("rib", ...), then RIFORMAT, RICOMPRESSION and RIASCIISTYLE, then the default; a format set after Begin
#                applies to the next Begin
#   NotWritten   the three controls are stored and never written into the file; any other `rib` key is written as before
#   BinaryMode   the streams of binary output are opened in binary mode (a file, standard output, a pipe); a binary file with a 0x0a, a 0x0d and a 0x1a byte
#                is intact; the text path still opens its streams in text mode
#   Gzip         Python writes gzip through its gzip module; Lua has none: one warning and an uncompressed file
#   LuaNoPack    Lua without string.pack: `format "binary"` is one warning and a text file (Q4)
#   Style        no style: the two-space indent of today; `indented`: a tab a block; `wide` alone: flush left; a binary file has no indent
#   Unknown      an unrecognised value is one warning and the default
#
#   cmake -DCASE=<name> -DLANGUAGE=Python|Lua -DPYTHON=<exe> -DLUA=<exe> -DTOOL=<rib_binary_tool> -DDATA=<tests/rib_binary/bindings> -DWORK=<dir>
#         -DPRMAN_PYTHON_DIR=<dir> -DPRMAN_LUA_DIR=<dir> -P test_bindings_controls.cmake
cmake_minimum_required(VERSION 3.19)

foreach(_v CASE LANGUAGE DATA WORK TOOL PRMAN_PYTHON_DIR PRMAN_LUA_DIR)
    if(NOT DEFINED ${_v} OR "${${_v}}" STREQUAL "")
        message(FATAL_ERROR "BindingsControls: ${_v} is not set")
    endif()
endforeach()
include("${DATA}/bindings_common.cmake")
file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}")

# The scene the controls are read from: a Format call two blocks deep, so that the indent of a text file shows
set(BODY "FrameBegin\ti:1" "WorldBegin" "Format\ti:1\ti:1\tf:1.0" "WorldEnd" "FrameEnd")

# ctl_calls(<file> <options> <body>...): Option("rib", ...) calls, given as `key=value` joined by +, then Begin(@OUT@), the body, End
function(ctl_calls file options)
    set(lines)
    if(NOT options STREQUAL "")
        string(REPLACE "+" ";" each "${options}")
        foreach(option IN LISTS each)
            string(REGEX MATCH "^([^=]*)=(.*)$" unused "${option}")
            list(APPEND lines "Option\ts:rib\td:${CMAKE_MATCH_1}=s:${CMAKE_MATCH_2}")
        endforeach()
    endif()
    list(APPEND lines "Begin\ts:@OUT@")
    list(APPEND lines ${ARGN})
    list(APPEND lines "End")
    bb_calls("${file}" ${lines})
endfunction()

# ctl_describe(<var> <file>): gzip, binary, or text:spaces, text:tabs or text:flush by the indent of the Format line
function(ctl_describe var file)
    bb_kind(kind "${file}")
    if(NOT kind STREQUAL "text")
        set(${var} "${kind}" PARENT_SCOPE)
        return()
    endif()
    file(STRINGS "${file}" lines)
    set(found "none")
    foreach(line IN LISTS lines)
        if(line MATCHES "^([ \t]*)Format ")
            set(lead "${CMAKE_MATCH_1}")
            if(lead STREQUAL "    ")
                set(found spaces)
            elseif(lead STREQUAL "\t\t")
                set(found tabs)
            elseif(lead STREQUAL "")
                set(found flush)
            else()
                set(found "odd")
            endif()
        endif()
    endforeach()
    set(${var} "text:${found}" PARENT_SCOPE)
endfunction()

# ctl_row(<name> <options> <environment> <expected> <warnings>): one run and its description
function(ctl_row name options environment expected warnings)
    ctl_calls("${WORK}/${name}.calls" "${options}" ${BODY})
    string(REPLACE "+" ";" env "${environment}")
    bb_run(r ${LANGUAGE} "${WORK}/${name}.calls" "${WORK}/${name}.rib" ENV ${env})
    bb_check("${name}: exit status (${r_ERR})" "${r_RC}" 0)
    ctl_describe(got "${WORK}/${name}.rib")
    bb_check("${name} [options ${options}] [environment ${environment}]" "${got}" "${expected}")
    bb_warnings(count "${r_ERR}")
    bb_check("${name}: warnings (${r_ERR})" "${count}" "${warnings}")
endfunction()

# --- option, then environment, then default
function(case_Precedence)
    ctl_row(default "" "" text:spaces 0)
    # the format
    ctl_row(format_env "" "RIFORMAT=binary" binary 0)
    ctl_row(format_option_over_env "format=binary" "RIFORMAT=ascii" binary 0)
    ctl_row(format_option_ascii_over_env "format=ascii" "RIFORMAT=binary" text:spaces 0)
    ctl_row(format_env_ascii "" "RIFORMAT=ascii" text:spaces 0)
    ctl_row(format_typed_key "string format=binary" "" binary 0)
    # the style
    ctl_row(style_option_over_env "asciistyle=indented" "RIASCIISTYLE=wide" text:tabs 0)
    ctl_row(style_option_wide_over_env "asciistyle=wide" "RIASCIISTYLE=indented" text:flush 0)
    ctl_row(style_env_indented "" "RIASCIISTYLE=indented" text:tabs 0)
    ctl_row(style_env_wide "" "RIASCIISTYLE=wide" text:flush 0)
    ctl_row(style_both_names "asciistyle=indented,wide" "" text:tabs 0)
    ctl_row(style_ignored_by_binary "format=binary+asciistyle=indented" "" binary 0)
    # the compression: Python has gzip, Lua does not (one warning, an uncompressed file, the style as it would be)
    if(LANGUAGE STREQUAL "Python")
        set(gzipped gzip)
        set(gzip_warnings 0)
    else()
        set(gzipped text:spaces)
        set(gzip_warnings 1)
    endif()
    ctl_row(gzip_option "compression=gzip" "" "${gzipped}" ${gzip_warnings})
    ctl_row(gzip_env "" "RICOMPRESSION=gzip" "${gzipped}" ${gzip_warnings})
    ctl_row(gzip_option_none_over_env "compression=none" "RICOMPRESSION=gzip" text:spaces 0)
    ctl_row(gzip_option_over_env_none "compression=gzip" "RICOMPRESSION=none" "${gzipped}" ${gzip_warnings})
    ctl_row(gzip_env_none "" "RICOMPRESSION=none" text:spaces 0)

    # a control set after Begin applies to the next Begin, and the file written is not changed
    bb_calls("${WORK}/later.calls"
             "Begin\ts:@OUT@.1.rib"
             "Option\ts:rib\td:format=s:binary"
             "Format\ti:1\ti:1\tf:1.0"
             "End"
             "Begin\ts:@OUT@.2.rib"
             "Format\ti:1\ti:1\tf:1.0"
             "End")
    bb_run(later ${LANGUAGE} "${WORK}/later.calls" "${WORK}/later")
    bb_check("a later Option: exit status (${later_ERR})" "${later_RC}" 0)
    bb_kind(first "${WORK}/later.1.rib")
    bb_kind(second "${WORK}/later.2.rib")
    bb_check("the file open when the format was set stays text" "${first}" text)
    bb_check("the next Begin writes binary" "${second}" binary)
endfunction()

# --- the controls are not in the file
function(case_NotWritten)
    bb_calls("${WORK}/calls.txt"
             "Option\ts:rib\td:string compression=s:none"
             "Option\ts:rib\td:other=s:before"
             "Begin\ts:@OUT@"
             "Option\ts:rib\td:asciistyle=s:indented"
             "Option\ts:rib\td:string format=s:binary"
             "Option\ts:rib\td:compression=s:none"
             "Option\ts:rib\td:other=s:after"
             "Format\ti:1\ti:1\tf:1.0"
             "End")
    bb_run(r ${LANGUAGE} "${WORK}/calls.txt" "${WORK}/x.rib")
    bb_check("exit status (${r_ERR})" "${r_RC}" 0)
    bb_kind(kind "${WORK}/x.rib")
    bb_check("the file open when the controls were set stays text" "${kind}" text)
    file(READ "${WORK}/x.rib" text)
    bb_absent("format is not written" "${text}" "format")
    bb_absent("asciistyle is not written" "${text}" "asciistyle")
    bb_absent("compression is not written" "${text}" "compression")
    bb_absent("a key given before Begin is not written (as today)" "${text}" "before")
    bb_matches("any other rib key is written" "${text}" "Option \"rib\" \"other\" \\[\"after\"\\]")
    string(REGEX MATCHALL "Option" options "${text}")
    list(LENGTH options n)
    bb_check("one Option statement in the file" "${n}" 1)
    # a value given as a list of one string is taken too
    bb_calls("${WORK}/list.txt" "Option\ts:rib\td:format=a:s:binary" "Begin\ts:@OUT@" "Format\ti:1\ti:1\tf:1.0" "End")
    bb_run(l ${LANGUAGE} "${WORK}/list.txt" "${WORK}/list.rib")
    bb_kind(list_kind "${WORK}/list.rib")
    bb_check("format given as a list of one string (${l_ERR})" "${list_kind}" binary)
endfunction()

# the bytes 0x0a, 0x0d and 0x1a as integers: 80 0a 80 0d 80 1a, which a stream in text mode would change on a platform that has one
set(TRICKY "Translate\ti:10\ti:13\ti:26")
set(TRICKY_HEX "a600800a800d801a")

function(case_BinaryMode)
    ctl_calls("${WORK}/file.calls" "" "${TRICKY}")
    set(both "80" "0a")
    # a file
    bb_run(file ${LANGUAGE} "${WORK}/file.calls" "${WORK}/file.rib" MODES "${WORK}/file.modes" ENV RIFORMAT=binary)
    bb_check("file: exit status (${file_ERR})" "${file_RC}" 0)
    bb_split(f "${WORK}/file.rib")
    bb_matches("file: the bytes 0a 0d 1a are intact" "${f_BODY}" "${TRICKY_HEX}$")
    file(READ "${WORK}/file.modes" modes)
    bb_matches("file: opened in binary mode" "${modes}" "open wb\n")
    bb_absent("file: not opened in text mode" "${modes}" "open w\n")
    bb_nlog(file_log "${WORK}/file.rib")
    bb_check("file: reads back" "${file_log}" "Translate 10 13 26\n")
    # the text path keeps the mode it has always had
    bb_run(textfile ${LANGUAGE} "${WORK}/file.calls" "${WORK}/text.rib" MODES "${WORK}/text.modes")
    file(READ "${WORK}/text.modes" text_modes)
    bb_matches("text file: opened in text mode, as before" "${text_modes}" "open w\n")
    # standard output
    bb_calls("${WORK}/stdout.calls" "Begin\tn:" "${TRICKY}" "End")
    bb_run(out ${LANGUAGE} "${WORK}/stdout.calls" "${WORK}/unused" STDOUT "${WORK}/stdout.rib" ENV RIFORMAT=binary)
    bb_check("standard output: exit status (${out_ERR})" "${out_RC}" 0)
    bb_split(o "${WORK}/stdout.rib")
    bb_matches("standard output: the bytes 0a 0d 1a are intact" "${o_BODY}" "${TRICKY_HEX}$")
    # a pipe: cat copies what it receives to its own standard output
    bb_calls("${WORK}/pipe.calls" "Begin\ts:cat" "${TRICKY}" "End")
    bb_run(pipe ${LANGUAGE} "${WORK}/pipe.calls" "${WORK}/unused" MODES "${WORK}/pipe.modes" STDOUT "${WORK}/pipe.rib" ENV RIFORMAT=binary)
    bb_check("pipe: exit status (${pipe_ERR})" "${pipe_RC}" 0)
    bb_split(p "${WORK}/pipe.rib")
    bb_matches("pipe: the bytes 0a 0d 1a are intact" "${p_BODY}" "${TRICKY_HEX}$")
    file(READ "${WORK}/pipe.modes" pipe_modes)
    if(LANGUAGE STREQUAL "Python")
        bb_matches("pipe: a binary pipe is not a text pipe" "${pipe_modes}" "popen text=False")
    else()
        bb_matches("pipe: opened for writing" "${pipe_modes}" "popen w")
    endif()
    bb_run(textpipe ${LANGUAGE} "${WORK}/pipe.calls" "${WORK}/unused" MODES "${WORK}/textpipe.modes" STDOUT "${WORK}/textpipe.rib")
    if(LANGUAGE STREQUAL "Python")
        file(READ "${WORK}/textpipe.modes" textpipe_modes)
        bb_matches("text pipe: a text pipe, as before" "${textpipe_modes}" "popen text=True")
    endif()
endfunction()

# --- gzip
function(case_Gzip)
    ctl_calls("${WORK}/gz.calls" "" ${BODY})
    set(python_read "${PYTHON}" -c "import gzip, sys\nsys.stdout.buffer.write(gzip.open(sys.argv[1], 'rb').read())")
    foreach(format text binary)
        set(env RICOMPRESSION=gzip)
        if(format STREQUAL "binary")
            list(APPEND env RIFORMAT=binary)
        endif()
        bb_run(plain_${format} ${LANGUAGE} "${WORK}/gz.calls" "${WORK}/plain_${format}.rib" ENV ${env} RICOMPRESSION=none)
        bb_run(gz_${format} ${LANGUAGE} "${WORK}/gz.calls" "${WORK}/gz_${format}.rib" MODES "${WORK}/gz_${format}.modes" ENV ${env})
        bb_check("${format}: exit status (${gz_${format}_ERR})" "${gz_${format}_RC}" 0)
        bb_warnings(count "${gz_${format}_ERR}")
        bb_kind(kind "${WORK}/gz_${format}.rib")
        if(LANGUAGE STREQUAL "Python")
            bb_check("${format}: the file is gzip" "${kind}" gzip)
            bb_check("${format}: no warning" "${count}" 0)
            file(READ "${WORK}/gz_${format}.modes" modes)
            bb_matches("${format}: written through the gzip module" "${modes}" "gzip.open wb")
            # the gzip module reads it back, and what it holds is the bytes an uncompressed run writes (the date line aside)
            execute_process(COMMAND ${python_read} "${WORK}/gz_${format}.rib" OUTPUT_FILE "${WORK}/gz_${format}.out" RESULT_VARIABLE rc ERROR_VARIABLE err)
            bb_check("${format}: the gzip module reads the file (${err})" "${rc}" 0)
            bb_split(a "${WORK}/gz_${format}.out")
            bb_split(b "${WORK}/plain_${format}.rib")
            bb_check("${format}: the decompressed bytes equal an uncompressed run's" "${a_BODY}" "${b_BODY}")
            bb_check("${format}: the decompressed header equals it too" "${a_LINE2}" "${b_LINE2}")
        else()
            bb_check("${format}: the file is not gzip" "${kind}" "${format}")
            bb_check("${format}: one warning (${gz_${format}_ERR})" "${count}" 1)
            bb_matches("${format}: the warning says gzip" "${gz_${format}_ERR}" "gzip")
            bb_split(a "${WORK}/gz_${format}.rib")
            bb_split(b "${WORK}/plain_${format}.rib")
            bb_check("${format}: the bytes are an uncompressed run's" "${a_BODY}" "${b_BODY}")
        endif()
    endforeach()
    # standard output and a pipe are compressed too
    if(LANGUAGE STREQUAL "Python")
        bb_calls("${WORK}/gzstdout.calls" "Begin\tn:" "Format\ti:1\ti:1\tf:1.0" "End")
        bb_run(gzout ${LANGUAGE} "${WORK}/gzstdout.calls" "${WORK}/unused" STDOUT "${WORK}/gzstdout.rib" ENV RICOMPRESSION=gzip RIFORMAT=binary)
        bb_kind(kind "${WORK}/gzstdout.rib")
        bb_check("standard output: gzip (${gzout_ERR})" "${kind}" gzip)
        bb_calls("${WORK}/gzpipe.calls" "Begin\ts:cat" "Format\ti:1\ti:1\tf:1.0" "End")
        bb_run(gzpipe ${LANGUAGE} "${WORK}/gzpipe.calls" "${WORK}/unused" STDOUT "${WORK}/gzpipe.rib" ENV RICOMPRESSION=gzip RIFORMAT=binary)
        bb_kind(kind "${WORK}/gzpipe.rib")
        bb_check("pipe: gzip (${gzpipe_ERR})" "${kind}" gzip)
        execute_process(COMMAND "${TOOL}" nlog "${WORK}/gzpipe.rib" OUTPUT_VARIABLE log RESULT_VARIABLE rc)
        bb_check("pipe: the compressed stream reads back" "${log}" "Format 1 1 1\n")
    endif()
endfunction()

# --- Lua without string.pack
function(case_LuaNoPack)
    if(NOT LANGUAGE STREQUAL "Lua")
        message(FATAL_ERROR "LuaNoPack is a Lua case")
    endif()
    ctl_calls("${WORK}/pack.calls" "" ${BODY})
    ctl_calls("${WORK}/pack_option.calls" "format=binary" ${BODY})
    bb_run(normal Lua "${WORK}/pack.calls" "${WORK}/normal.rib")
    bb_nlog(normal_log "${WORK}/normal.rib")
    foreach(route env option)
        if(route STREQUAL "env")
            bb_run(r Lua "${WORK}/pack.calls" "${WORK}/${route}.rib" ENV RIFORMAT=binary DRIVE_NO_PACK=1)
        else()
            bb_run(r Lua "${WORK}/pack_option.calls" "${WORK}/${route}.rib" ENV DRIVE_NO_PACK=1)
        endif()
        bb_check("${route}: exit status (${r_ERR})" "${r_RC}" 0)
        bb_warnings(count "${r_ERR}")
        bb_check("${route}: one warning (${r_ERR})" "${count}" 1)
        bb_matches("${route}: the warning names string.pack" "${r_ERR}" "string.pack")
        bb_kind(kind "${WORK}/${route}.rib")
        bb_check("${route}: the file is text" "${kind}" text)
        bb_nlog(log "${WORK}/${route}.rib")
        bb_check("${route}: the calls are the ones of the text run" "${log}" "${normal_log}")
    endforeach()
    # with string.pack the same request is binary and silent
    bb_run(with Lua "${WORK}/pack.calls" "${WORK}/with.rib" ENV RIFORMAT=binary)
    bb_warnings(count "${with_ERR}")
    bb_check("with string.pack: no warning" "${count}" 0)
    bb_kind(kind "${WORK}/with.rib")
    bb_check("with string.pack: binary" "${kind}" binary)
endfunction()

# --- the meaning of the style
function(case_Style)
    bb_calls("${WORK}/style.calls"
             "Begin\ts:@OUT@"
             "FrameBegin\ti:1"
             "WorldBegin"
             "AttributeBegin"
             "IfBegin\ts:level"
             "Format\ti:1\ti:1\tf:1.0"
             "ElseIf\ts:other"
             "Format\ti:2\ti:2\tf:1.0"
             "Else"
             "Format\ti:3\ti:3\tf:1.0"
             "IfEnd"
             "AttributeEnd"
             "WorldEnd"
             "FrameEnd"
             "End")
    # the depth of each line: the block a statement is in, with Else and ElseIf one level out
    set(depths 0 1 2 3 4 3 4 3 4 3 2 1 0)
    foreach(style none indented wide)
        set(env)
        if(NOT style STREQUAL "none")
            set(env ENV RIASCIISTYLE=${style})
        endif()
        bb_run(s ${LANGUAGE} "${WORK}/style.calls" "${WORK}/${style}.rib" ${env})
        bb_check("${style}: exit status (${s_ERR})" "${s_RC}" 0)
        file(STRINGS "${WORK}/${style}.rib" lines)
        list(FILTER lines EXCLUDE REGEX "^##")
        list(LENGTH lines n)
        bb_check("${style}: number of statements" "${n}" 13)
        set(index 0)
        foreach(line IN LISTS lines)
            list(GET depths ${index} depth)
            if(style STREQUAL "indented")
                set(unit "\t")
            elseif(style STREQUAL "wide")
                set(unit "")
            else()
                set(unit "  ")
            endif()
            set(want "")
            foreach(i RANGE 1 ${depth})
                string(APPEND want "${unit}")
            endforeach()
            if(depth EQUAL 0)
                set(want "")
            endif()
            string(REGEX MATCH "^[ \t]*" lead "${line}")
            string(REPLACE "\t" "<tab>" lead_shown "${lead}")
            string(REPLACE "\t" "<tab>" want_shown "${want}")
            bb_check("${style}: indent of statement ${index} [${line}]" "${lead_shown}" "${want_shown}")
            math(EXPR index "${index}+1")
        endforeach()
    endforeach()
    # a binary file has no indent and ignores the style: the same bytes with and without it
    bb_run(b1 ${LANGUAGE} "${WORK}/style.calls" "${WORK}/b1.rib" ENV RIFORMAT=binary)
    bb_run(b2 ${LANGUAGE} "${WORK}/style.calls" "${WORK}/b2.rib" ENV RIFORMAT=binary RIASCIISTYLE=indented)
    bb_split(x "${WORK}/b1.rib")
    bb_split(y "${WORK}/b2.rib")
    bb_check("binary ignores the style" "${y_BODY}" "${x_BODY}")
endfunction()

# --- a value nothing accepts
function(case_Unknown)
    ctl_row(format_option "format=xml" "" text:spaces 1)
    ctl_row(format_env "" "RIFORMAT=xml" text:spaces 1)
    ctl_row(compression_option "compression=zip" "" text:spaces 1)
    ctl_row(compression_env "" "RICOMPRESSION=zip" text:spaces 1)
    ctl_row(style_option "asciistyle=weird" "" text:spaces 1)
    ctl_row(style_env "" "RIASCIISTYLE=weird" text:spaces 1)
    # the option is taken, so the variable is not read and is not complained about
    ctl_row(option_wins "format=binary" "RIFORMAT=xml" binary 0)
    # a bad option does not undo an earlier good one
    ctl_row(bad_after_good "format=binary+format=xml" "" binary 1)
endfunction()

cmake_language(CALL case_${CASE})
bb_finish()
