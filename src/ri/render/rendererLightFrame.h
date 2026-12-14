/**
 * Project: openRender
 *
 * File: rendererLightFrame.h
 *
 * Description:
 *   The renderer core's half of the light service (spec 041, contracts/light-service.md "LightFrame"): the frame's lights and world attributes are noted in beginFrame(),
 *   the LightFrame is built once in renderFrame() on the main thread (the seam provider's lights prepared there, once each) and set on every context, cleared from every
 *   context when the render threads are joined, and released in endFrame() on every path (a refused or aborted frame builds none) and, as a backstop, in endRenderer().
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#ifndef RENDERERLIGHTFRAME_H
#define RENDERERLIGHTFRAME_H

class CAttributes;
namespace openrender::shading {
    class ISeamLightProvider;
}

void lightFrameBeginRenderer();                              // beginRenderer(): the mark is 0
void lightFrameBegin(CAttributes *worldAttributes);          // beginFrame(): snapshot the active lights, attach the world's attributes
void lightFrameBuild(openrender::shading::ISeamLightProvider *seams); // renderFrame(): build the LightFrame (seams: the provider's lights, or null), prepare the seam lights, set it on every context
void lightFrameClearContexts();                              // the join of the render threads, and endFrame(): no context points at the frame any more
void lightFrameEnd();                                        // endFrame(): clear, release the frame and the attributes, set the mark, clear the snapshot
void lightFrameShutdown();                                   // endRenderer(): the backstop, before the end-of-session check

#endif
