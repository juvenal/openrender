# GitHub #368: orender renders a gzipped RIB, from a file and from stdin, to the image the plain RIB gives.
# Inputs: ORENDER, COMPRESS (test_gzip_rib), DISPLAYS, SHADERS, ORENDERHOME, WORK (a scratch directory)
file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}")

function(write_scene name)
    file(WRITE "${WORK}/${name}.rib"
"version 3.03
Display \"${name}.tif\" \"file\" \"rgba\"
Projection \"perspective\" \"fov\" 45
Format 64 48 1
Clipping 0.1 1000
Translate 0 0 5
Rotate -110 1 0 0
WorldBegin
    Cone 1.5 0.75 360
WorldEnd
")
endfunction()

set(ENV{SHADERS} "${SHADERS}")
set(ENV{ORENDERHOME} "${ORENDERHOME}")
set(ENV{DISPLAYS} "${DISPLAYS}")

function(render name)
    execute_process(COMMAND "${ORENDER}" ${ARGN}
        WORKING_DIRECTORY "${WORK}" RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err)
    if(NOT rc EQUAL 0)
        message(FATAL_ERROR "orender ${ARGN} exited ${rc}: ${err}")
    endif()
    if(NOT EXISTS "${WORK}/${name}.tif")
        message(FATAL_ERROR "orender ${ARGN} exited 0 and wrote no ${name}.tif")
    endif()
endfunction()

# -t:1: release/1.0 predates spec 039's sampler, so a multithreaded render differs from run to run in a few
# pixels, and the images are compared byte for byte (as scripts/ci/smoke-test.sh does on this line).
write_scene(plain)
render(plain -t:1 plain.rib)

write_scene(gzfile)
execute_process(COMMAND "${COMPRESS}" compress "${WORK}/gzfile.rib" "${WORK}/gzfile.rib.gz" RESULT_VARIABLE rc)
if(NOT rc EQUAL 0)
    message(FATAL_ERROR "could not compress the scene")
endif()
render(gzfile -t:1 gzfile.rib.gz)

write_scene(gzstdin)
execute_process(COMMAND "${COMPRESS}" compress "${WORK}/gzstdin.rib" "${WORK}/gzstdin.rib.gz" RESULT_VARIABLE rc)
execute_process(COMMAND "${ORENDER}" -t:1 -
    INPUT_FILE "${WORK}/gzstdin.rib.gz" WORKING_DIRECTORY "${WORK}"
    RESULT_VARIABLE rc ERROR_VARIABLE err OUTPUT_VARIABLE out)
if(NOT rc EQUAL 0 OR NOT EXISTS "${WORK}/gzstdin.tif")
    message(FATAL_ERROR "orender - (gzip on stdin) exited ${rc} and wrote no gzstdin.tif: ${err}")
endif()

foreach(name gzfile gzstdin)
    execute_process(COMMAND "${CMAKE_COMMAND}" -E compare_files "${WORK}/plain.tif" "${WORK}/${name}.tif" RESULT_VARIABLE same)
    if(NOT same EQUAL 0)
        message(FATAL_ERROR "${name}.tif differs from the image of the plain RIB")
    endif()
endforeach()
