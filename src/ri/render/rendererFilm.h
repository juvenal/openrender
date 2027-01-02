/**
 * Project: openRender
 *
 * File: rendererFilm.h
 *
 * Description:
 *   The frame's film description (spec 064, research R8): the one place that reads the display set-up's layout statics to describe the film. The
 *   hiders read the description through hiderFilm() (hiders/hiderHost.h) and the integrators' frame view is filled from it, so the two cannot drift.
 *
 *   CFrameFilm owns the descriptions and the OrTransportFilm the hiders' film slot points at; its layout holds views of the statics' arrays (no
 *   copies), so it is valid from the end of beginDisplays() until the frame ends. Built once per frame by beginHiderHost() (rendererHost.cpp), on the
 *   main thread before any hider exists; read-only while the frame renders.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#ifndef RENDERERFILM_H
#define RENDERERFILM_H

#include "transport/film.h"

///////////////////////////////////////////////////////////////////////
// Class				:	CFrameFilm
// Description			:	The descriptions of one frame's film and the film that holds them
// Comments				:	film.layout, film.filter and film.deepOutput point at the three members below; film.deepOutput is NULL when the frame has no deep
//							shadow file (spec 064, Phase 5). The storage is this object's: nothing is allocated per call.
struct CFrameFilm {
        OrFilmLayout layout;
        OrFilmFilter filter;
        OrFilmDeepOutput deep;
        OrTransportFilm film;
};

// The frame's film: the one object of the process, rebuilt by buildFrameFilm() at each frame's begin
CFrameFilm &frameFilm();

// Describes the frame just set up by beginDisplays(): the layout, the filter and the deep shadow output from the CRenderer statics
void buildFrameFilm();

#endif
