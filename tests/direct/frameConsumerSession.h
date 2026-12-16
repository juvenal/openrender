/*
 * Spec 042, Phase 2: a session with a FRAME closure consumer installed (CShadingContext::setFrameClosureConsumer, contracts/consumer-and-scope.md section 3).
 *
 * 041's runSession installs a consumer as the process default only; the frame slot is the core's (beginFrame / endFrame) for a `direct` frame, and a `direct` frame
 * cannot run before Phase 3, so the tests that need the frame slot set it themselves around the archive the session reads. Header only, included by the guarded tests
 * (it names a function that exists from T049), never by directHarness.cpp.
 */
#ifndef TESTS_DIRECT_FRAME_CONSUMER_SESSION_H
#define TESTS_DIRECT_FRAME_CONSUMER_SESSION_H

#include <fstream>
#include <string>

#include "directHarness.h"
#include "libshader/shading/shading.h"
#include "ri.h"

namespace directtest {

    // `options.rib` is read as an archive with `consumer` installed as the frame consumer for the length of the read (WorldEnd renders inside it); the options' own
    // `scene` and `consumer` are unused
    inline SessionResult runSessionWithFrameConsumer(SessionOptions options, openrender::shading::IClosureConsumer *consumer) {
        const std::string rib = options.rib;
        options.rib.clear();
        auto dir = scratchDir("frameconsumer");
        const std::string path = dir->path() + "/scene.rib";
        {
            std::ofstream f(path);
            f << rib;
        }
        options.scene = [path, consumer]() {
            CShadingContext::setFrameClosureConsumer(consumer);
            RiReadArchive(const_cast<RtString>(path.c_str()), nullptr, RI_NULL);
            CShadingContext::setFrameClosureConsumer(nullptr);
        };
        return runSession(options);
    }

} // namespace directtest

#endif
