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
 *   path's output arrays. Spec 064 appends members here (a bucket commit, a channel-layout query, the pixel filter's description, the deep-output
 *   writer); a writer never reads past its structSize, so the 2.1.0 writers keep working.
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

#include "orplugin.h"

typedef struct OrTransportFilm {
        uint32_t structSize; /* sizeof(OrTransportFilm) of the version that made it */
        void *context;       /* the writer's: passed back as the first argument */
        void (*writeSamples)(void *context, int first, int n, const float *radiance /* 3 per sample */, const float *opacity /* 3 per sample */);
} OrTransportFilm;

#endif
