/**
 * Project: openRender
 *
 * File: geometry_session.h
 *
 * Description:
 *   Spec 073: a renderer session whose graphics-state and primitive calls are recorded, with a recording diagnostic sink, for the tests of the
 *   `Geometry` statement (test_geometry_entity.cpp, test_geometry_files.cpp). The state-bearing calls still reach CRendererContext, so the blocks
 *   balance as in a render; the primitives are recorded and not built, and the display refuses to open, so no frame renders.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#ifndef RIB_BINARY_GEOMETRY_SESSION_H
#define RIB_BINARY_GEOMETRY_SESSION_H

#include <cstdio>
#include <cstring>
#include <functional>
#include <string>

#include "common/diagnostics.h"
#include "rb_harness.h"
#include "renderer.h"
#include "rendererContext.h"
#include "ri.h"
#include "riHooks.h"

namespace gsession {

    // ---- the recording context and sink -------------------------------------------------------------------------------------

    inline std::string *&logSlot() {
        static std::string *slot = nullptr;
        return slot;
    }

    inline void note(const std::string &line) {
        if (logSlot() != nullptr)
            *logSlot() += line + "\n";
    }

    // A `Bound 7 7 7 7 7 7` reads this archive through the API (an ordinary nested ribParse, with the entity file's parse in progress); empty: it does not
    inline std::string &archiveForBound7() {
        static std::string path;
        return path;
    }

    inline std::string number(float v) {
        char buffer[32];
        std::snprintf(buffer, sizeof(buffer), "%.9g", static_cast<double>(v));
        return buffer;
    }

    // The calls of a geometry file are recorded; those that carry graphics state still reach the base class, so the blocks balance as in a render
    class CEntityRecorder : public CRendererContext {
        public:
            void RiAttributeBegin(void) override {
                note("AttributeBegin");
                CRendererContext::RiAttributeBegin();
            }
            void RiAttributeEnd(void) override {
                note("AttributeEnd");
                CRendererContext::RiAttributeEnd();
            }
            void RiTransformBegin(void) override {
                note("TransformBegin");
                CRendererContext::RiTransformBegin();
            }
            void RiTransformEnd(void) override {
                note("TransformEnd");
                CRendererContext::RiTransformEnd();
            }
            void *RiObjectBegin(void) override {
                note("ObjectBegin");
                return CRendererContext::RiObjectBegin();
            }
            void RiObjectEnd(void) override {
                note("ObjectEnd");
                CRendererContext::RiObjectEnd();
            }
            void RiAttributeV(const char *name, int n, const char *tokens[], const void *params[]) override {
                std::string line = std::string("Attribute ") + name;
                for (int i = 0; i < n; i++) {
                    line += std::string(" ") + tokens[i];
                    if (strcmp(name, "identifier") == 0)
                        line += std::string("=") + ((const char **)params[i])[0];
                }
                note(line);
                CRendererContext::RiAttributeV(name, n, tokens, params);
            }
            void RiBound(float *b) override {
                note("Bound " + number(b[0]) + " " + number(b[1]) + " " + number(b[2]) + " " + number(b[3]) + " " + number(b[4]) + " " + number(b[5]));
                CRendererContext::RiBound(b);
                if (b[0] == 7.0f && !archiveForBound7().empty())
                    RiReadArchive(const_cast<RtToken>(archiveForBound7().c_str()), nullptr, RI_NULL);
            }
            void RiTranslate(float x, float y, float z) override {
                note("Translate " + number(x) + " " + number(y) + " " + number(z));
                CRendererContext::RiTranslate(x, y, z);
            }
            void RiPolygonV(int nvertices, int, const char *[], const void *[]) override { note("Polygon " + std::to_string(nvertices)); }
            void RiSphereV(float radius, float, float, float, int, const char *[], const void *[]) override { note("Sphere " + number(radius)); }
    };

    inline CRiInterface *makeRecorder() { return new CEntityRecorder(); }

    // W or E, the code, the text (no trailing newline)
    class CLineSink : public CDiagnosticSink {
        public:
            void report(EErrorCode code, EDiagnosticSeverity severity, const char *message) override {
                if (severity == DIAGNOSTIC_INFO || code == CODE_RESOLUTION)
                    return;
                std::string text = message;
                while (!text.empty() && (text.back() == '\n' || text.back() == '\r'))
                    text.pop_back();
                note(std::string(severity == DIAGNOSTIC_WARNING ? "W" : "E") + std::to_string((int)code) + " " + text);
            }
    };

    inline void *refuseStart(const char *, int, int, int, const char *, RtDisplayParameterFunction) { return nullptr; }
    inline int unusedData(void *, int, int, int, int, float *) { return RI_FALSE; }
    inline void unusedFinish(void *) {}

    // What the scene did: the calls and the messages, in order. `geometryDirectory` is the geometry search path. The caller's own block wraps the scene.
    inline std::string session(const std::string &geometryDirectory, const std::function<void()> &scene) {
        std::string log;
        logSlot() = &log;
        RiSetContextFactory(makeRecorder);
        RiBegin(RI_NULL);
        RiCustomDisplay("entity", RI_RGBA, refuseStart, unusedData, unusedFinish, RI_NULL);
        const char *path = geometryDirectory.c_str();
        RiOption("searchpath", "string geometry", (RtPointer)&path, RI_NULL);
        RiWorldBegin();
        CLineSink sink;
        CDiagnosticSink *attached = installDiagnosticSink(&sink);
        RiAttributeBegin();
        scene();
        RiAttributeEnd();
        installDiagnosticSink(attached);
        logSlot() = nullptr;
        RiWorldEnd();
        RiEnd();
        RiSetContextFactory(nullptr);
        return log;
    }

    inline std::string run(const std::string &dir, const std::function<void()> &scene) {
        const rbh::Child child = rbh::inChild([&] { return session(dir, scene); });
        if (child.status != 0)
            return "!child status " + std::to_string(child.status) + "\n" + child.output;
        return child.output;
    }

    inline void geometry(const char *name) { RiGeometry(const_cast<RtToken>(name), RI_NULL); }

} // namespace gsession

#endif
