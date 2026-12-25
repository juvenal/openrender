# Spec 067: the masks of MachineInterface_InertText (contracts/checks-and-tests.md, "Masked fields"). Included by record_baseline.cmake,
# compare_text.cmake and test_inert_text.cmake, so the three apply the same list and nothing else.
#
# What is masked: the times (the elapsed time of "Renderer current" and the end-of-frame time), the memory figures (both numbers of the
# zone memory line, the texture bytes, the zone peak, the peak memory of the textures, of the 3D textures and of the tessellation, the
# tessellation memory and its overhead) and the version string of the banner (the marker moves in phase 9, FR-029). Every other character
# of the text is compared.

# mi_mask_text(<text> <out variable>)
function(mi_mask_text text out)
    # the zone memory line: both numbers
    string(REGEX REPLACE "(Zone memory: )[-0-9]+/[-0-9]+( \\(Current/Peak bytes\\))" "\\1#/#\\2" text "${text}")
    # both time lines
    string(REGEX REPLACE "(Time: +)[0-9.]+( seconds)" "\\1#\\2" text "${text}")
    # texture bytes (the instance count in brackets stays), the zone peak
    string(REGEX REPLACE "(Textures: +)[-0-9]+(\\([-0-9]+\\) \\(bytes\\(instances\\)\\))" "\\1#\\2" text "${text}")
    string(REGEX REPLACE "(Zone Peak: +)[-0-9]+( \\(bytes\\))" "\\1#\\2" text "${text}")
    # the peak memory of the textures, the 3D textures and the tessellation cache; the tessellation cache's memory and its overhead
    string(REGEX REPLACE "(Peak memory: +)[-0-9]+( \\(bytes\\))" "\\1#\\2" text "${text}")
    string(REGEX REPLACE "(\n +memory: +)[-0-9]+( \\(bytes\\))" "\\1#\\2" text "${text}")
    string(REGEX REPLACE "(Tess\\. Overhead: +)[-0-9]+( \\(bytes\\))" "\\1#\\2" text "${text}")
    # the version string of the banner
    string(REGEX REPLACE "(Open Rendering Tools )[^ ]+( \\(Adheres)" "\\1<version>\\2" text "${text}")
    set(${out} "${text}" PARENT_SCOPE)
endfunction()

# mi_run_orender(<out text variable> <status variable> <working directory> <arguments...>)
# Runs orender (ORENDER) in the working directory with the environment of the test (SHADERS, ORENDERHOME, DISPLAYS) and gives
# the text of the run as one string: the standard output, the standard error and the status, each under a marker line, then masked.
function(mi_run_orender out status workdir)
    set(ENV{SHADERS} "${SHADERS}")
    set(ENV{ORENDERHOME} "${ORENDERHOME}")
    set(ENV{DISPLAYS} "${DISPLAYS}")
    execute_process(COMMAND "${ORENDER}" ${ARGN}
        WORKING_DIRECTORY "${workdir}"
        RESULT_VARIABLE rc OUTPUT_VARIABLE so ERROR_VARIABLE se TIMEOUT 600)
    set(text "--- stdout ---\n${so}--- stderr ---\n${se}--- status ---\n${rc}\n")
    mi_mask_text("${text}" masked)
    set(${out} "${masked}" PARENT_SCOPE)
    set(${status} "${rc}" PARENT_SCOPE)
endfunction()
