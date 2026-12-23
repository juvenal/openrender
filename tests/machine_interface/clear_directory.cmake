# Spec 067: empty a test's work directory and keep the directory itself. ctest starts a test in its work directory, and on some hosts
# a program started from a directory that was removed and made again under the same name fails to start, so a script never removes
# the directory it runs in. Included by capabilities_common.cmake and test_inert_text.cmake.

# mi_clear_directory(<dir>)    makes <dir> when it is missing and removes everything in it
function(mi_clear_directory dir)
    file(MAKE_DIRECTORY "${dir}")
    file(GLOB _entries LIST_DIRECTORIES true "${dir}/*")
    if(_entries)
        file(REMOVE_RECURSE ${_entries})
    endif()
endfunction()
