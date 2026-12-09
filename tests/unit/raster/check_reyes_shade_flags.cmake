# Hiders_ReyesShadedFlagsAtomic (GitHub #112). Run as
#   cmake -DREYES_CPP=<src/ri/hiders/reyes.cpp> -P this
#
# A REYES grid is shaded lazily by the first thread that needs its colour, under the grid's mutex, while the
# other threads read grid->flags without a lock and switch on it to pick a draw function
# (stochasticPrimitives.h). Every combination of RASTER_UNSHADED with RASTER_TRANSPARENT, RASTER_MATTE or
# RASTER_LOD is a `break;` in that switch (cases 10, 11, 14, 15, ...), so a reader that loads the flags
# after the shading wrote one of those bits and before it cleared RASTER_UNSHADED draws nothing: the grid
# is missing from that thread's bucket. The shading therefore must not write the result bits into
# grid->flags one by one; it collects them and publishes them with the RASTER_UNSHADED clear in a single
# store.
#
# The window is the length of a shader run on whichever thread shades, so no render can force it; this is a
# source check over the three functions that write the result bits while shading (shadeGrid and
# shadeStrata). It is red on the tree where they write grid->flags directly, and the mutation to try is to
# put `grid->flags |= RASTER_TRANSPARENT;` back in either.
if(NOT REYES_CPP)
    message(FATAL_ERROR "Hiders_ReyesShadedFlagsAtomic: REYES_CPP is required")
endif()

file(STRINGS "${REYES_CPP}" _lines)
set(_fn "")
set(_seen_shadeGrid FALSE)
set(_seen_strata FALSE)
set(_publishes FALSE)
set(_bad "")
foreach(_line IN LISTS _lines)
    if(_line MATCHES "^(void|int) CReyes::([A-Za-z0-9_]+)\\(")
        set(_fn "${CMAKE_MATCH_2}")
        if(_fn STREQUAL "shadeGrid")
            set(_seen_shadeGrid TRUE)
        elseif(_fn STREQUAL "shadeStrata")
            set(_seen_strata TRUE)
        endif()
    endif()
    if(_fn STREQUAL "shadeGrid" OR _fn STREQUAL "shadeStrata")
        string(REGEX REPLACE "//.*$" "" _code "${_line}")
        if(_fn STREQUAL "shadeGrid" AND _code MATCHES "grid->publishShaded\\(")
            set(_publishes TRUE)
        endif()
        if(_code MATCHES "grid->flags[ ]*\\|=[^;]*RASTER_(TRANSPARENT|MATTE|LOD)")
            string(APPEND _bad "\n  CReyes::${_fn}: ${_code}")
        endif()
    endif()
endforeach()

if(NOT _seen_shadeGrid OR NOT _seen_strata)
    message(FATAL_ERROR "Hiders_ReyesShadedFlagsAtomic: CReyes::shadeGrid or CReyes::shadeStrata not found in ${REYES_CPP}; the check read nothing")
endif()
if(NOT _publishes)
    message(FATAL_ERROR "Hiders_ReyesShadedFlagsAtomic: CReyes::shadeGrid does not publish its result bits through CRasterGrid::publishShaded")
endif()
if(_bad)
    message(FATAL_ERROR "Hiders_ReyesShadedFlagsAtomic: a grid's flags get a shading-result bit while RASTER_UNSHADED is still set (a reader dispatches on UNSHADED|TRANSPARENT/MATTE/LOD and draws nothing):${_bad}")
endif()
message(STATUS "Hiders_ReyesShadedFlagsAtomic: ok")
