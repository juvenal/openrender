/*
 * Spec 064, FilmAbi_C17: film.h as strict C17 (compiled with -std=c17 -Wpedantic -Werror by CMake) and the sizes and offsets of what interface 2.2.0 appends.
 *
 * It pins only the new sub-structs (OrFilmLayout, OrFilmFilter, OrFilmDeepOutput) and the three pointers appended to OrTransportFilm after writeSamples. The
 * 2.1.0 offsets and the version text are Direct_AbiLayout's (tests/direct), and the two never assert the same fact. The figures are those of an LP64 build.
 */
#include <stddef.h>
#include <stdint.h>

#include "transport/film.h"

#if defined(__LP64__) || defined(_LP64)

_Static_assert(offsetof(OrTransportFilm, layout) == 24, "layout follows writeSamples (which ends at 24)");
_Static_assert(offsetof(OrTransportFilm, filter) == 32, "filter follows layout");
_Static_assert(offsetof(OrTransportFilm, deepOutput) == 40, "deepOutput follows filter");
_Static_assert(sizeof(OrTransportFilm) == 48, "OrTransportFilm 2.2.0 ends at deepOutput");

_Static_assert(offsetof(OrFilmLayout, structSize) == 0, "OrFilmLayout: structSize first");
_Static_assert(offsetof(OrFilmLayout, numExtraChannels) == 4, "OrFilmLayout.numExtraChannels");
_Static_assert(offsetof(OrFilmLayout, numExtraCompChannels) == 8, "OrFilmLayout.numExtraCompChannels");
_Static_assert(offsetof(OrFilmLayout, numExtraNonCompChannels) == 12, "OrFilmLayout.numExtraNonCompChannels");
_Static_assert(offsetof(OrFilmLayout, sampleOrder) == 16, "OrFilmLayout.sampleOrder");
_Static_assert(offsetof(OrFilmLayout, compChannelOrder) == 24, "OrFilmLayout.compChannelOrder");
_Static_assert(offsetof(OrFilmLayout, nonCompChannelOrder) == 32, "OrFilmLayout.nonCompChannelOrder");
_Static_assert(offsetof(OrFilmLayout, sampleDefaults) == 40, "OrFilmLayout.sampleDefaults");
_Static_assert(sizeof(OrFilmLayout) == 48, "OrFilmLayout ends at sampleDefaults");

_Static_assert(offsetof(OrFilmFilter, structSize) == 0, "OrFilmFilter: structSize first");
_Static_assert(offsetof(OrFilmFilter, width) == 4, "OrFilmFilter.width");
_Static_assert(offsetof(OrFilmFilter, height) == 8, "OrFilmFilter.height");
_Static_assert(offsetof(OrFilmFilter, mode) == 12, "OrFilmFilter.mode");
_Static_assert(offsetof(OrFilmFilter, kernel) == 16, "OrFilmFilter.kernel");
_Static_assert(offsetof(OrFilmFilter, function) == 24, "OrFilmFilter.function");
_Static_assert(sizeof(OrFilmFilter) == 32, "OrFilmFilter ends at function");

_Static_assert(offsetof(OrFilmDeepOutput, structSize) == 0, "OrFilmDeepOutput: structSize first");
_Static_assert(offsetof(OrFilmDeepOutput, context) == 8, "OrFilmDeepOutput.context");
_Static_assert(offsetof(OrFilmDeepOutput, threshold) == 16, "OrFilmDeepOutput.threshold");
_Static_assert(offsetof(OrFilmDeepOutput, beginTile) == 24, "OrFilmDeepOutput.beginTile");
_Static_assert(offsetof(OrFilmDeepOutput, endTile) == 32, "OrFilmDeepOutput.endTile");
_Static_assert(sizeof(OrFilmDeepOutput) == 40, "OrFilmDeepOutput ends at endTile");

#endif

/* a function of the filter's type has the documented shape */
static float box(float x, float y, float xwidth, float ywidth) {
    return (x * x <= xwidth * xwidth && y * y <= ywidth * ywidth) ? 1.0f : 0.0f;
}

int main(void) {
    OrFilmLayout layout = {0};
    OrFilmFilter filter = {0};
    OrFilmDeepOutput deep = {0};
    OrTransportFilm film = {0};
    layout.structSize = (uint32_t)sizeof(layout);
    filter.structSize = (uint32_t)sizeof(filter);
    filter.function = box;
    deep.structSize = (uint32_t)sizeof(deep);
    film.structSize = (uint32_t)sizeof(film);
    film.layout = &layout;
    film.filter = &filter;
    film.deepOutput = &deep;
    return (film.layout->structSize == sizeof(layout) && film.filter->function(0.0f, 0.0f, 1.0f, 1.0f) == 1.0f && film.deepOutput->structSize == sizeof(deep)) ? 0 : 1;
}
