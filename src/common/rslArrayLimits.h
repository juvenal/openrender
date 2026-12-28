/**
 * Project: openRender
 *
 * File: rslArrayLimits.h
 *
 * Description:
 *   The limits of the RSL 2.0 resizable array (spec 044, contracts/runtime-ops.md section 4). Plain constants: the engine reads them and the
 *   guide quotes them. No include, so any library or test may take it.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */

#ifndef RSLARRAYLIMITS_H
#define RSLARRAYLIMITS_H

// The most elements a resizable array holds (M4). A growth, a resize or a reserve above it leaves the array as it was and reports "Limit".
inline constexpr int kMaxResizableLength = 4096;

// The smallest capacity a first growth takes
inline constexpr int kMinResizableCapacity = 8;

#endif // RSLARRAYLIMITS_H
