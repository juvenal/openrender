/**
 * Project: openRender
 *
 * File: closureFrame.h
 *
 * Description:
 *   The per-frame closure object (spec 035, contracts/consumer-and-backend.md "ClosureFrame"): the scene mode of the frame, the set of keys
 *   the once-per-frame diagnostics (IR-017, IR-018) dedup on, and the frame's closure-tree diagnostics (each kind reported once per frame).
 *   The renderer core creates it in beginFrame() before the hider-creation loop, sets it on every context and deletes it in endFrame(); a
 *   context with none answers scene mode Unset and dedups through a process-wide fallback frame.
 *
 *   Thread safe: every render thread of the frame shares it.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#ifndef CLOSUREFRAME_H
#define CLOSUREFRAME_H

#include <mutex>
#include <set>
#include <string>

#include "closureMode.h"
#include "closureTree.h"
#include "ri/state/stateVocabulary.h"

class CShaderInstance;

namespace openrender::shading {

    class ClosureFrame {
        public:
            explicit ClosureFrame(ClosureMode sceneMode);

            ClosureMode sceneMode() const { return sceneMode_; }

            // Spec 042 (FR-020): whether the frame's integrator is the classic one (035's rows, every image unchanged) or the direct one, which has its own rows for a Surface and a Bxdf.
            // Written by the core before the render threads start, read by planSurfaceStep. The default is Classic, which is every frame of a program with no direct integrator.
            enum class Transport { Classic, Direct };
            void setTransport(Transport t) { transport_ = t; }
            Transport transport() const { return transport_; }

            // The `surfacefallback` of the frame (Option; the attribute wins at each object), read only under Direct, and the world's defaultsurface a refused Surface is replaced by
            // (nullptr: the built-in no-shader path, as IR-026's substitute)
            void setSurfaceFallback(SurfaceFallback fallback) { surfaceFallback_ = fallback; }
            SurfaceFallback surfaceFallback() const { return surfaceFallback_; }
            void setDefaultSurface(CShaderInstance *surface) { defaultSurface_ = surface; }
            CShaderInstance *defaultSurface() const { return defaultSurface_; }

            // true the first time `key` is seen in this frame (thread safe); the caller then reports
            bool firstInFrame(const std::string &key) const;

            // The closure-tree diagnostics of the frame: each kind is reported once (the builders of every thread share it)
            IClosureDiagnostics &diagnostics() { return diagnostics_; }

            // The frame a context with none falls back on: scene mode Unset, one per process
            static ClosureFrame &fallback();

        private:
            ClosureMode sceneMode_;
            Transport transport_ = Transport::Classic;
            SurfaceFallback surfaceFallback_ = SurfaceFallback::Emission;
            CShaderInstance *defaultSurface_ = nullptr;
            mutable std::mutex mutex_;
            mutable std::set<std::string> seen_;
            ClosureFrameDiagnostics diagnostics_;
    };

} // namespace openrender::shading

#endif
