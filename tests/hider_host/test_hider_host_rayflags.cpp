/**
 * Project: openRender
 *
 * File: test_hider_host_rayflags.cpp
 *
 * Description:
 *   Spec 064 (hider host interface), baseline B-7: HiderHost_RayFlags. Four frames in a row on reyes, raytrace, photon and reyes, with the
 *   real hiders wrapped by hostDouble.cpp (a recording host forwards to the core's): the raytracingFlags that Geometry's frame value
 *   (CGeometryFrame) copies for each frame equal the starting tree's (fixtures/rayflags.txt), so the bit does not leak from a frame into the
 *   next (the fourth frame is the first one's value again); the bit is absent before a hider's constructor and present after it for
 *   raytrace and photon, absent after it for reyes (the request comes from the constructor, as before); the host heard exactly two requests.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "attributes.h"
#include "emitterRegistry.h"
#include "geometryFrame.h"
#include "hostDouble.h"
#include "registry_testing.h"
#include "renderer.h"
#include "rendererTransport.h"

using namespace regtest;

namespace {

    std::vector<std::string> &seen() {
        static std::vector<std::string> v;
        return v;
    }

    // From endFrame(), before the geometry frame is released: what Geometry's value holds, and which hider the frame had
    void frameEnd(const CEmitterRegistry &) {
        const OrHiderTable *hider = frameTransport().hider;
        std::string name = hider != nullptr ? hider->name : "?";
        if (name.rfind("hhtest-", 0) == 0)
            name = name.substr(7);
        char buf[128];
        std::snprintf(buf, sizeof(buf), "raytracingFlags=%u hider=%s", geometryFrame().raytracingFlags, name.c_str());
        seen().push_back(buf);
    }

} // namespace

int main() {
    const EmitterRegistryObserver previous = emitterRegistryObserver();
    setEmitterRegistryObserver(frameEnd);

    hhtest::resetSetup();
    hhtest::setup().mode = hhtest::SWrapSetup::Record;
    std::string rib = hhtest::readText(std::string(HH_SCENES) + "/rayflags-sequence.rib");
    for (int h = 0; h < hhtest::kNumReal; h++)
        rib = hhtest::wrapScene(rib, static_cast<hhtest::EReal>(h));
    const SSession s = renderRib(rib, "hh_rayflags.rib");
    setEmitterRegistryObserver(previous);

    REG_CHECK_MSG(s.frames.errors() == 0, "errors:\n%s", s.frames.text().c_str());
    const std::vector<std::string> want = hhtest::readLines(std::string(HH_FIXTURES) + "/rayflags.txt");
    REG_CHECK_MSG(want.size() == 4, "the fixture has %zu lines", want.size());
    REG_CHECK_MSG(seen().size() == want.size(), "%zu frames seen, the fixture has %zu", seen().size(), want.size());
    for (size_t i = 0; i < seen().size() && i < want.size(); i++)
        REG_CHECK_MSG(seen()[i] == want[i], "frame %zu: got \"%s\", the starting tree gave \"%s\"", i + 1, seen()[i].c_str(), want[i].c_str());

    // The bit comes from the constructor: absent before it, present after it for the hiders that ask, never for reyes
    const hhtest::SWrapSetup &w = hhtest::setup();
    REG_CHECK_MSG(w.flagsBeforeCreate.size() == 4 && w.flagsAfterCreate.size() == 4, "%zu creates seen", w.flagsBeforeCreate.size());
    if (w.flagsBeforeCreate.size() == 4 && w.flagsAfterCreate.size() == 4) {
        const bool asks[4] = {false, true, true, false}; // reyes, raytrace, photon, reyes
        for (int i = 0; i < 4; i++) {
            REG_CHECK_MSG((w.flagsBeforeCreate[i] & ATTRIBUTES_FLAGS_PRIMARY_VISIBLE) == 0, "frame %d: the bit is set before the constructor", i + 1);
            REG_CHECK_MSG(((w.flagsAfterCreate[i] & ATTRIBUTES_FLAGS_PRIMARY_VISIBLE) != 0) == asks[i], "frame %d: the bit after the constructor is %d, expected %d", i + 1,
                          (w.flagsAfterCreate[i] & ATTRIBUTES_FLAGS_PRIMARY_VISIBLE) != 0, (int)asks[i]);
        }
    }
    REG_CHECK_MSG(w.recorder != nullptr && w.recorder->flagRequests == 2, "the host heard %d requests, expected 2", w.recorder != nullptr ? w.recorder->flagRequests : -1);

    hhtest::resetSetup();
    return finish("HiderHost_RayFlags");
}
