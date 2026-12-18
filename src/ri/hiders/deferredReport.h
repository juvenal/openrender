/**
 * Project: openRender
 *
 * File: deferredReport.h
 *
 * Description:
 *   Spec 042 (D20): the bucket report of the deferred lighting, a test seam (null in production). With an observer installed, every bucket a CReyes hider renders hands it
 *   one SDeferredReport after the bucket's resolve and the release of its pinned grids; with none installed nothing is counted beyond what the hider keeps anyway and
 *   nothing is called.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#ifndef DEFERREDREPORT_H
#define DEFERREDREPORT_H

struct SDeferredReport {
        bool directBucket = false; // the bucket wrote material references
        int fragments = 0;         // fragments (samples of the bucket's pixels) seen by the resolve
        int deferred = 0;          // fragments with a material reference, lit by the resolve
        int nullRefs = 0;          // fragments of a direct bucket with no reference (a Surface's grid)
        int stale = 0;             // references to a grid the bucket did not pin
        int layerFragments = 0;    // deferred fragments behind the first deferred one of their sample
        int duplicateKeys = 0;     // sample keys given to two deferred fragments of the bucket (a layer without its own key)
        int pinsTaken = 0;         // grids pinned by the bucket
        int pinsReleased = 0;      // grids released after the resolve
        int pinsLastRef = 0;       // of those, the releases that were the last reference (the grid was freed by the release)
        int poolBlocks = 0;        // blocks of the reference pool the hider holds
        int keyEntries = 0;        // entries of the bucket's sample-key array
        int liveTreeFields = 0;    // tree fields alive when the report is made
};

typedef void (*DeferredObserver)(const SDeferredReport &);

// Install (or, with null, remove) the process-wide observer; called from the thread that renders the bucket
void setDeferredObserver(DeferredObserver observer);
DeferredObserver deferredObserver();

#endif
