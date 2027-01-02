/**
 * Project: openRender
 *
 * File: rib.h
 *
 * Description:
 *   This file defines the interface for rib.
 *
 * Authors:
 *   Okan Arikan <okan@cs.utexas.edu>
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 1999 - 2003, Okan Arikan <okan@cs.utexas.edu>
 *               2022 - 2025, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */

///////////////////////////////////////////////////////////////////////
//
//  File				:	rib.h
//  Classes				:	-
//  Description			:	RIB Parser headers
//
////////////////////////////////////////////////////////////////////////
#ifndef RIB_H
#define RIB_H

#include <cstddef>

void ribParse(const char *, void (*callback)(const char *, ...));

// Spec 073 (FR-011): read the RIB Entity File of the `Geometry "geometryName"` statement (RISpec 3.2 Appendix D.2) whole, in any RIB form, and execute it
// as written: its one top-level AttributeBegin/AttributeEnd block, its `Attribute "identifier" "name"` and its `Bound` included. The identifier is
// compared with geometryName (a mismatch warns and still loads). The deprecated wrapper `ObjectBegin "name"` ... `ObjectEnd` around the block loads for
// one release with a warning and is not forwarded. Everything it reports goes through the Scene Interface, so every back-end prints the same text
// (contracts/entity-file.md). The caller has checked that the file opens and keeps the circular-include stack.
void ribParseEntity(const char *fileName, const char *geometryName);
void parserCleanup();

// The ColorSamples count in force (3 by default): the number of floats a RIB Color or Opacity statement takes.
int ribColorSamples();

// Spec 067: calls the matching Ri...End for each block the scene left open (a frame, a world block, an attribute, a transform, a motion,
// a solid, an object, a resource, an archive), innermost first, until the block is RiBegin's. Does nothing when none is open. Called by
// orender after a parse that a cancel request cut short, before RiEnd, so that every display the frame started is finished.
void riEndOpenBlocks();

// Test seams of the binary reader (spec 073, FR-009, FR-014): never set in production.
// ribSetInputChunkLimit: the filter reads its input, and hands the scanner its text, at most this many bytes at a time (0: no limit).
// ribSetLimitsForTest: the limits on a binary string (bytes) and a binary array (elements); 0 restores the defaults of 2^26.
void ribSetInputChunkLimit(size_t limit);
void ribSetLimitsForTest(size_t maxString, size_t maxArray);

class CRiInterface;

// Begin a session with the back-end registered under key (riHooks.h), without RiBegin's full start (no
// .orenderrc, no network, no frame range): a CRiStandardSession, RiInit, the factory's context, riInstallContext.
// Returns the context, or nullptr after an error report when no back-end is registered under key or a context
// is already active ("Already started"). One light session at a time.
CRiInterface *RiBeginBackEnd(const char *key, void *argument);

// End it: delete the context (which uninstalls it) and end the standard session. Like RiBegin's light
// predecessor it does not run RiTini.
void RiEndBackEnd(CRiInterface *context);

// The world blocks the frame range of RiBegin's net string ("frames:", orender's -f) left out since RiBegin (spec 067): they never reach the
// renderer, which counts them in its frame index so a block keeps its index whatever the range is
long long RiSkippedWorldBlocks();

#endif
