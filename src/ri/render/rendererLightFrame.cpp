/**
 * Project: openRender
 *
 * File: rendererLightFrame.cpp
 *
 * Description:
 *   See rendererLightFrame.h.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#include "rendererLightFrame.h"

#include <algorithm>
#include <cstring>
#include <memory>

#include "attributes.h"
#include "hider.h"
#include "libshader/lights/lightFrame.h"
#include "libshader/lights/lightSeam.h"
#include "renderer.h"
#include "shaderRefs.h"

namespace {

    // What the LightFrame points into, alive from the build to endFrame()
    struct SBuiltFrame {
            openrender::shading::LightFrame frame;
            std::vector<const CShaderInstance *> lights;
            std::vector<openrender::shading::SeamLight> seams;
    };

    SBuiltFrame *g_built = nullptr;

    void releaseWorldAttributes() {
        if (CRenderer::frameWorldAttributes != nullptr) {
            CRenderer::frameWorldAttributes->detach();
            CRenderer::frameWorldAttributes = nullptr;
        }
    }

} // namespace

void lightFrameBeginRenderer() {
    CRenderer::frameLightsMark = 0;
    CRenderer::frameActiveLights.clear();
    CRenderer::frameWorldAttributes = nullptr;
}

void lightFrameBegin(CAttributes *worldAttributes) {
    CRenderer::frameActiveLights.clear();
    for (const CActiveLight *l = worldAttributes->lightSources; l != nullptr; l = l->next)
        if (CShaderInstance *inst = lightInstanceOf(*l))
            CRenderer::frameActiveLights.push_back(inst);
    releaseWorldAttributes(); // never two at once
    CRenderer::frameWorldAttributes = worldAttributes;
    worldAttributes->attach();
}

void lightFrameBuild(openrender::shading::ISeamLightProvider *provider) {
    if (CRenderer::contexts == nullptr || CRenderer::contexts[0] == nullptr)
        return;
    lightFrameClearContexts();
    delete g_built;
    g_built = new SBuiltFrame;
    openrender::shading::LightFrame &f = g_built->frame;

    // the lights bound since the previous frame ended and the ones active at WorldBegin, each once, in binding order
    const int numAll = CRenderer::allLights->numItems;
    for (int i = 0; i < numAll; ++i) {
        CShaderInstance *light = CRenderer::allLights->array[i];
        const bool bound = i >= CRenderer::frameLightsMark;
        const bool active = std::find(CRenderer::frameActiveLights.begin(), CRenderer::frameActiveLights.end(), light) != CRenderer::frameActiveLights.end();
        if (bound || active)
            g_built->lights.push_back(light);
    }
    f.lights = g_built->lights.data();
    f.numLights = (int)g_built->lights.size();
    f.worldAttributes = CRenderer::frameWorldAttributes;
    for (int k = 0; k < 3; ++k) {
        f.worldMin[k] = CRenderer::worldBmin[k];
        f.worldMax[k] = CRenderer::worldBmax[k];
    }
    const openrender::sampling::CSamplingConfig &cfg = CRenderer::contexts[0]->shadingContext().samplingConfig();
    f.frame = cfg.frame;
    f.seed = cfg.seed;

    // the seam: the provider's lights (empty in production), each prepared here once, on this thread, before any render thread exists
    if (provider != nullptr) {
        const openrender::shading::SeamLight *lights = nullptr;
        const int n = provider->seamLights(&lights);
        for (int i = 0; i < n; ++i)
            g_built->seams.push_back(lights[i]);
        OrLightFrameView view;
        std::memset(&view, 0, sizeof(view));
        for (int k = 0; k < 3; ++k) {
            view.worldMin[k] = f.worldMin[k];
            view.worldMax[k] = f.worldMax[k];
        }
        view.frame = f.frame;
        view.seed = f.seed;
        view.numChannels = 3;
        for (const openrender::shading::SeamLight &s : g_built->seams)
            if (s.kind != nullptr && s.instance != nullptr)
                s.kind->prepare(s.instance, nullptr, &view);
    }
    f.seamLights = g_built->seams.data();
    f.numSeamLights = (int)g_built->seams.size();

    for (int c = 0; c < CRenderer::numThreads; ++c)
        if (CRenderer::contexts[c] != nullptr)
            CRenderer::contexts[c]->shadingContext().setLightFrame(&f);
}

void lightFrameClearContexts() {
    if (CRenderer::contexts == nullptr)
        return;
    for (int c = 0; c < CRenderer::numThreads; ++c)
        if (CRenderer::contexts[c] != nullptr)
            CRenderer::contexts[c]->shadingContext().setLightFrame(nullptr);
}

void lightFrameEnd() {
    lightFrameClearContexts(); // before anything the frame points to is released
    delete g_built;
    g_built = nullptr;
    releaseWorldAttributes();
    CRenderer::frameLightsMark = CRenderer::allLights != nullptr ? CRenderer::allLights->numItems : 0;
    CRenderer::frameActiveLights.clear();
}

void lightFrameShutdown() {
    delete g_built;
    g_built = nullptr;
    releaseWorldAttributes();
    CRenderer::frameActiveLights.clear();
}
