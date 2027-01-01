/**
 * Project: openRender
 *
 * File: rendererHost.h
 *
 * Description:
 *   The renderer core's side of the hider host (spec 064, hiders/hiderHost.h): the host the core implements and installs for the length of a
 *   frame. Called only by CRenderer: beginHiderHost() directly after beginHiderFrame() and before the first hider is built, endHiderHost()
 *   directly after endHiderFrame(), on every path of a frame (a refused and an aborted frame too).
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#ifndef RENDERERHOST_H
#define RENDERERHOST_H

// Builds the frame's film description (rendererFilm.h) and installs it with the core's host. Main thread, before any hider exists
void beginHiderHost();

// Clears them: the hiders have been destroyed. Main thread
void endHiderHost();

#endif
