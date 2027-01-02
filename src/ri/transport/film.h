/**
 * Project: openRender
 *
 * File: film.h
 *
 * Description:
 *   The film an integrator writes its result through (spec 042, contracts/integrator-abi-2.1.md, data-model.md section 5). Transport domain;
 *   strict C17 and C++20, includes only orplugin.h (the interface version is integratorAbi.h's: this header has no number of its own).
 *
 *   writeSamples takes `n` samples starting at the batch's sample `first`, three radiance and three opacity floats each, with first + n <= work->n.
 *   It may be called once or more per render and every sample of the work is written exactly once. radiance is premultiplied by the opacity. The
 *   writer is the hider's: a staging buffer (colour and opacity per sample) that the hider composes into its own fragment or hit, or the consumer
 *   path's output arrays.
 *
 *   Interface 2.2.0 (spec 064) appends three pointers after writeSamples: the frame's channel layout (OrFilmLayout), the pixel filter's description
 *   (OrFilmFilter) and the deep-shadow tile writer (OrFilmDeepOutput). A member is read only when structSize covers it, so a film that a 2.1.0 writer
 *   made (its structSize stops after writeSamples) reads as "no layout, no filter and no deep output", and a 2.1.0 writer keeps working. The layout and
 *   the filter are filled in every film of a frame; the deep output only in the film the hiders read (the film passed to an integrator's render has
 *   none). The commit of a bucket is not a member: it is the hiders' host (src/ri/hiders/hiderHost.h).
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#ifndef TRANSPORT_FILM_H
#define TRANSPORT_FILM_H

#include <stdint.h>

#include "orplugin.h"

/* The channels the display set-up adds to every sample beyond the colour, opacity and depth: the frame's arrays, as views (no copies) */
typedef struct OrFilmLayout {
        uint32_t structSize;
        int numExtraChannels;
        int numExtraCompChannels;
        int numExtraNonCompChannels;    /* numExtraCompChannels + numExtraNonCompChannels == numExtraChannels */
        const int *sampleOrder;         /* 2 * numExtraChannels ints: variable entry, number of samples */
        const int *compChannelOrder;    /* 4 * numExtraCompChannels ints: offset, number of samples, matte mode, variable entry */
        const int *nonCompChannelOrder; /* 4 * numExtraNonCompChannels ints, the same four fields */
        const float *sampleDefaults;    /* the per-sample defaults of every extra channel, back to back (numExtraSamples floats) */
} OrFilmLayout;

typedef float (*OrFilmFilterFunction)(float x, float y, float xwidth, float ywidth);

/* The pixel filter of the frame: a precomputed kernel or a continuous function */
typedef struct OrFilmFilter {
        uint32_t structSize;
        float width, height;
        int mode;                      /* 0 precomputed kernel, 1 continuous function: the values of COptions::FILTER_MODE_* */
        const float *kernel;           /* precomputed: (pixelXsamples + 2 xSampleOffset) * (pixelYsamples + 2 ySampleOffset) floats, row by row */
        OrFilmFilterFunction function; /* never NULL */
} OrFilmFilter;

/* The deep-shadow tile writer of a frame that has a deep shadow file: begin a tile (takes the file's lock, answers its position), end it (writes the
   floats and the index entries, releases the lock) */
typedef struct OrFilmDeepOutput {
        uint32_t structSize;
        void *context;
        float threshold;
        int64_t (*beginTile)(void *context);
        int (*endTile)(void *context, int64_t position, int tileIndex, const float *data, int64_t numFloats);
} OrFilmDeepOutput;

typedef struct OrTransportFilm {
        uint32_t structSize; /* sizeof(OrTransportFilm) of the version that made it */
        void *context;       /* the writer's: passed back as the first argument */
        void (*writeSamples)(void *context, int first, int n, const float *radiance /* 3 per sample */, const float *opacity /* 3 per sample */);
        /* 2.2.0: read only when structSize covers them */
        const OrFilmLayout *layout;
        const OrFilmFilter *filter;
        const OrFilmDeepOutput *deepOutput; /* the hiders' film only; NULL in the film passed to an integrator's render */
} OrTransportFilm;

#endif
