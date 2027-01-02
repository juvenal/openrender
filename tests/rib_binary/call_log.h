/**
 * Project: openRender
 *
 * File: call_log.h
 *
 * Description:
 *   Spec 073 (binary RIB), the test double of the Scene Interface: a CRiInterface that records every call it
 *   receives as one text line, so that two parses are equal when their logs are equal (data-model.md section 8).
 *   A line is the call's name, then each argument: an integer in decimal, a float as its 32-bit pattern (`#` and
 *   eight hex digits, so a comparison is bit for bit and never goes through decimal text), a string between
 *   double quotes with `\\`, `\"`, `\n` and `\xHH` for every byte outside 0x20 to 0x7e, an array between
 *   brackets, and a parameter list as ` "token"=[values]`. A message the parser reports goes in the same log, as
 *   a line that starts with `!diag`, in the order it was reported.
 *
 *   The size of every array and parameter value is computed here, from the declarations (the variable table the
 *   parser itself uses) and from the arguments of the call, as CRibOut::writePL does it; nothing is read from
 *   the product's writer, so the double stays the same when the writer learns the binary form.
 *
 *   The same header holds the three helpers the baseline program (baseline_capture.cpp) and the tests of the
 *   phases after it use: callLogOf() (a file parsed into the double), ribOutBytesOf() (a file parsed into
 *   CRibOut, the two header lines that change from run to run masked) and sha256Hex().
 *
 *   The overrides of the 120 interface calls are generated from riInterface.h by a script that is not kept in
 *   the tree; a call added to the interface later is not logged until its override is added here.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#ifndef RIB_BINARY_CALL_LOG_H
#define RIB_BINARY_CALL_LOG_H

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

#include "common/memory.h"
#include "common/variable.h"
#include "delayedData.h"
#include "renderer.h"
#include "ri.h"
#include "riHooks.h"
#include "riInterface.h"
#include "riServices.h"
#include "rib.h"
#include "state/declarations.h"

namespace ribbinary {

    // The number of values each container of a primitive's parameter list holds: vertex, varying, facevarying, uniform
    struct PLCounts {
            int vertex, varying, faceVarying, uniform;
    };

    class CCallLog : public CRiInterface {
        public:
            std::string text; // the log

            // The log that the error handler (diagnosticHandler) appends to; null: messages are dropped
            static CCallLog *&active() {
                static CCallLog *current = nullptr;
                return current;
            }

            // Install with RiErrorHandler(CCallLog::diagnosticHandler) after active() is set
            static void diagnosticHandler(int code, int severity, const char *message) {
                CCallLog *log = active();
                if (log == nullptr)
                    return;
                log->text += "!diag " + std::to_string(code) + " " + std::to_string(severity) + " " + quoted(message) + "\n";
            }

            // The basis steps the grammar validates PatchMesh and Curves against (AttributeBegin and AttributeEnd scope them)
            void getBasisSteps(int &u, int &v) override {
                u = uStep;
                v = vStep;
            }

            // A string as it is written in the log
            static std::string quoted(const char *s) {
                if (s == nullptr)
                    return "<null>";
                std::string r = "\"";
                for (const unsigned char *p = reinterpret_cast<const unsigned char *>(s); *p != 0; ++p) {
                    if (*p == '\\')
                        r += "\\\\";
                    else if (*p == '"')
                        r += "\\\"";
                    else if (*p == '\n')
                        r += "\\n";
                    else if (*p >= 0x20 && *p <= 0x7e)
                        r += static_cast<char>(*p);
                    else {
                        static const char digits[] = "0123456789abcdef";
                        r += "\\x";
                        r += digits[*p >> 4];
                        r += digits[*p & 15];
                    }
                }
                return r + "\"";
            }

        private:
            int uStep = 3, vStep = 3;
            std::vector<std::pair<int, int>> stack;
            long handles = 0;

            void begin(const char *name) { text += name; }
            void end() { text += '\n'; }

            static void hex8(std::string &to, float v) {
                std::uint32_t bits;
                std::memcpy(&bits, &v, sizeof(bits));
                static const char digits[] = "0123456789abcdef";
                to += '#';
                for (int shift = 28; shift >= 0; shift -= 4)
                    to += digits[(bits >> shift) & 15];
            }

            void S(const char *s) {
                text += ' ';
                text += quoted(s);
            }
            void I(long long v) { text += ' ' + std::to_string(v); }
            void F(float v) {
                text += ' ';
                hex8(text, v);
            }
            void H(const void *p) { text += ' ' + std::to_string(static_cast<long long>(reinterpret_cast<std::uintptr_t>(p))); }
            void Fv(const float *p, size_t n) {
                if (p == nullptr && n > 0) {
                    text += " [<null>]";
                    return;
                }
                text += " [";
                for (size_t i = 0; i < n; ++i) {
                    if (i != 0)
                        text += ' ';
                    hex8(text, p[i]);
                }
                text += ']';
            }
            void Iv(const int *p, size_t n) {
                if (p == nullptr && n > 0) {
                    text += " [<null>]";
                    return;
                }
                text += " [";
                for (size_t i = 0; i < n; ++i) {
                    if (i != 0)
                        text += ' ';
                    text += std::to_string(p[i]);
                }
                text += ']';
            }
            void Sv(const char *const *p, size_t n) {
                if (p == nullptr && n > 0) {
                    text += " [<null>]";
                    return;
                }
                text += " [";
                for (size_t i = 0; i < n; ++i) {
                    if (i != 0)
                        text += ' ';
                    text += quoted(p[i]);
                }
                text += ']';
            }

            // A filter function is logged by its values: the four standard filters differ at these points
            void FILT(float (*f)(float, float, float, float)) {
                if (f == nullptr) {
                    text += " <null>";
                    return;
                }
                static const float points[][4] = {{0.0f, 0.0f, 2.0f, 2.0f}, {0.25f, 0.5f, 2.0f, 2.0f}, {0.75f, -0.5f, 4.0f, 3.0f}, {1.5f, 1.0f, 2.0f, 2.0f}};
                text += " filter(";
                for (const auto &q : points)
                    hex8(text, f(q[0], q[1], q[2], q[3])), text += ' ';
                text += ')';
            }

            void declare(const char *name, const char *declaration) { CDeclarations::declare(name, declaration); }

            void archiveRecord(const char *format, va_list args) {
                char buffer[4096];
                va_list copy;
                va_copy(copy, args);
                std::vsnprintf(buffer, sizeof(buffer), format, copy);
                va_end(copy);
                S(buffer);
            }

            void procedural(void *data, float *bound, void (*subdivfunc)(void *, float), void (*freefunc)(void *)) {
                using Fn = void (*)();
                const Fn sub = reinterpret_cast<Fn>(subdivfunc);
                const char *kind = sub == reinterpret_cast<Fn>(::RiProcDelayedReadArchive) ? "DelayedReadArchive"
                                   : sub == reinterpret_cast<Fn>(::RiProcRunProgram)       ? "RunProgram"
                                   : sub == reinterpret_cast<Fn>(::RiProcDynamicLoad)      ? "DynamicLoad"
                                                                                           : "unknown";
                const CDelayedData *d = static_cast<const CDelayedData *>(data);
                S(kind);
                S(d != nullptr ? d->generator : nullptr);
                S(d != nullptr ? d->helper : nullptr);
                Fv(bound, 6);
                if (freefunc != nullptr)
                    freefunc(data);
            }

            // A parameter list, each value sized as CRibOut::writePL sizes it (the declaration, then the container's count of the primitive)
            void PL(int n, const char *tokens[], const void *params[], PLCounts c = PLCounts{1, 1, 1, 1}) {
                for (int i = 0; i < n; ++i) {
                    CVariable tmp;
                    text += ' ' + quoted(tokens[i]) + "=";
                    // The two values the parser adds after a light's own parameters (rib.y): the handle, a number or a string
                    if (std::strcmp(tokens[i], "__handleid") == 0 && params[i] != nullptr) {
                        Fv(static_cast<const float *>(params[i]), 1);
                        continue;
                    }
                    if (std::strcmp(tokens[i], "__handlename") == 0 && params[i] != nullptr) {
                        Sv(static_cast<const char *const *>(params[i]), 1);
                        continue;
                    }
                    CVariable *var = riRetrieveVariable(tokens[i]);
                    if (var == nullptr && parseVariable(&tmp, nullptr, tokens[i]))
                        var = &tmp;
                    // A shader's own parameter is not declared to the parser; the writer sizes the standard ones of RISpec 3.2 by their declaration, and so does
                    // this table (the same names and types as CRibOut::declareDefaultVariables)
                    if (var == nullptr) {
                        static const char *const standard[][2] = {{"fov", "float"}, {"Ka", "float"}, {"Kd", "float"}, {"Kr", "float"}, {"Ks", "float"}, {"amplitude", "float"}, {"background", "color"}, {"beamdistribution", "float"}, {"coneangle", "float"}, {"conedeltangle", "float"}, {"distance", "float"}, {"from", "point"}, {"intensity", "float"}, {"lightcolor", "color"}, {"maxdistance", "float"}, {"mindistance", "float"}, {"roughness", "float"}, {"specularcolor", "color"}, {"texturename", "string"}, {"to", "point"}};
                        for (const auto &entry : standard)
                            if (std::strcmp(entry[0], tokens[i]) == 0 && parseVariable(&tmp, entry[0], entry[1])) {
                                var = &tmp;
                                break;
                            }
                    }
                    if (var == nullptr) {
                        if (parseReference(&tmp, tokens[i]) && params[i] != nullptr) {
                            Sv(static_cast<const char *const *>(params[i]), 1);
                            continue;
                        }
                        text += "<undeclared>";
                        continue;
                    }
                    if (params[i] == nullptr) {
                        text += "<null>";
                        continue;
                    }
                    int items = var->numItems;
                    switch (var->container) {
                        case CONTAINER_UNIFORM:
                            items = var->numItems * c.uniform;
                            break;
                        case CONTAINER_VERTEX:
                            items = var->numItems * c.vertex;
                            break;
                        case CONTAINER_VARYING:
                            items = var->numItems * c.varying;
                            break;
                        case CONTAINER_FACEVARYING:
                            items = var->numItems * c.faceVarying;
                            break;
                        default:
                            break;
                    }
                    size_t perItem = 1;
                    switch (var->type) {
                        case TYPE_COLOR:
                        case TYPE_VECTOR:
                        case TYPE_NORMAL:
                        case TYPE_POINT:
                            perItem = 3;
                            break;
                        case TYPE_MATRIX:
                        case TYPE_MPOINT:
                            perItem = 16;
                            break;
                        case TYPE_QUAD:
                            perItem = 4;
                            break;
                        case TYPE_DOUBLE:
                            perItem = 2;
                            break;
                        default:
                            break;
                    }
                    const size_t count = items > 0 ? static_cast<size_t>(items) * perItem : 0;
                    if (var->type == TYPE_STRING)
                        Sv(static_cast<const char *const *>(params[i]), count);
                    else if (var->type == TYPE_INTEGER)
                        Iv(static_cast<const int *>(params[i]), count);
                    else
                        Fv(static_cast<const float *>(params[i]), count);
                }
            }

        public:
            void RiDeclare([[maybe_unused]] const char *a0, [[maybe_unused]] const char *a1) override {
                begin("Declare");
                S(a0);
                S(a1);
                declare(a0, a1);
                end();
            }

            void RiFrameBegin([[maybe_unused]] int a0) override {
                begin("FrameBegin");
                I(a0);
                end();
            }

            void RiFrameEnd() override {
                begin("FrameEnd");

                end();
            }

            void RiWorldBegin() override {
                begin("WorldBegin");

                end();
            }

            void RiWorldEnd() override {
                begin("WorldEnd");

                end();
            }

            void RiFormat([[maybe_unused]] int xres, [[maybe_unused]] int yres, [[maybe_unused]] float aspect) override {
                begin("Format");
                I(xres);
                I(yres);
                F(aspect);
                end();
            }

            void RiFrameAspectRatio([[maybe_unused]] float aspect) override {
                begin("FrameAspectRatio");
                F(aspect);
                end();
            }

            void RiScreenWindow([[maybe_unused]] float left, [[maybe_unused]] float right, [[maybe_unused]] float bot, [[maybe_unused]] float top) override {
                begin("ScreenWindow");
                F(left);
                F(right);
                F(bot);
                F(top);
                end();
            }

            void RiCropWindow([[maybe_unused]] float xmin, [[maybe_unused]] float xmax, [[maybe_unused]] float ymin, [[maybe_unused]] float ymax) override {
                begin("CropWindow");
                F(xmin);
                F(xmax);
                F(ymin);
                F(ymax);
                end();
            }

            void RiProjectionV([[maybe_unused]] const char *name, [[maybe_unused]] int n, [[maybe_unused]] const char *tokens[], [[maybe_unused]] const void *params[]) override {
                begin("ProjectionV");
                S(name);
                PL(n, tokens, params);
                end();
            }

            void RiClipping([[maybe_unused]] float hither, [[maybe_unused]] float yon) override {
                begin("Clipping");
                F(hither);
                F(yon);
                end();
            }

            void RiClippingPlane([[maybe_unused]] float x, [[maybe_unused]] float y, [[maybe_unused]] float z, [[maybe_unused]] float nx, [[maybe_unused]] float ny, [[maybe_unused]] float nz) override {
                begin("ClippingPlane");
                F(x);
                F(y);
                F(z);
                F(nx);
                F(ny);
                F(nz);
                end();
            }

            void RiDepthOfField([[maybe_unused]] float fstop, [[maybe_unused]] float focallength, [[maybe_unused]] float focaldistance) override {
                begin("DepthOfField");
                F(fstop);
                F(focallength);
                F(focaldistance);
                end();
            }

            void RiShutter([[maybe_unused]] float smin, [[maybe_unused]] float smax) override {
                begin("Shutter");
                F(smin);
                F(smax);
                end();
            }

            void RiPixelVariance([[maybe_unused]] float variation) override {
                begin("PixelVariance");
                F(variation);
                end();
            }

            void RiPixelSamples([[maybe_unused]] float xsamples, [[maybe_unused]] float ysamples) override {
                begin("PixelSamples");
                F(xsamples);
                F(ysamples);
                end();
            }

            void RiPixelFilter([[maybe_unused]] float (*function)(float, float, float, float), [[maybe_unused]] float xwidth, [[maybe_unused]] float ywidth) override {
                begin("PixelFilter");
                FILT(function);
                F(xwidth);
                F(ywidth);
                end();
            }

            void RiExposure([[maybe_unused]] float gain, [[maybe_unused]] float gamma) override {
                begin("Exposure");
                F(gain);
                F(gamma);
                end();
            }

            void RiImagerV([[maybe_unused]] const char *name, [[maybe_unused]] int n, [[maybe_unused]] const char *tokens[], [[maybe_unused]] const void *params[]) override {
                begin("ImagerV");
                S(name);
                PL(n, tokens, params);
                end();
            }

            void RiQuantize([[maybe_unused]] const char *type, [[maybe_unused]] int one, [[maybe_unused]] int qmin, [[maybe_unused]] int qmax, [[maybe_unused]] float ampl) override {
                begin("Quantize");
                S(type);
                I(one);
                I(qmin);
                I(qmax);
                F(ampl);
                end();
            }

            void RiDisplayV([[maybe_unused]] const char *name, [[maybe_unused]] const char *type, [[maybe_unused]] const char *mode, [[maybe_unused]] int n, [[maybe_unused]] const char *tokens[], [[maybe_unused]] const void *params[]) override {
                begin("DisplayV");
                S(name);
                S(type);
                S(mode);
                PL(n, tokens, params);
                end();
            }

            void RiCustomDisplayV([[maybe_unused]] const char *name, [[maybe_unused]] RtToken mode, [[maybe_unused]] RtDisplayStartFunction a2, [[maybe_unused]] RtDisplayDataFunction a3, [[maybe_unused]] RtDisplayFinishFunction a4, [[maybe_unused]] RtInt n, [[maybe_unused]] RtToken tokens[], [[maybe_unused]] RtPointer params[]) override {
                begin("CustomDisplayV");
                S(name);
                S(mode);
                PL(n, tokens, params);
                end();
            }

            void RiDisplayChannelV([[maybe_unused]] const char *channel, [[maybe_unused]] int n, [[maybe_unused]] const char *tokens[], [[maybe_unused]] const void *params[]) override {
                begin("DisplayChannelV");
                S(channel);
                PL(n, tokens, params);
                end();
            }

            void RiHiderV([[maybe_unused]] const char *type, [[maybe_unused]] int n, [[maybe_unused]] const char *tokens[], [[maybe_unused]] const void *params[]) override {
                begin("HiderV");
                S(type);
                PL(n, tokens, params);
                end();
            }

            void RiIntegratorV([[maybe_unused]] const char *name, [[maybe_unused]] int n, [[maybe_unused]] const char *tokens[], [[maybe_unused]] const void *params[]) override {
                begin("IntegratorV");
                S(name);
                PL(n, tokens, params);
                end();
            }

            void RiColorSamples([[maybe_unused]] int N, [[maybe_unused]] float *nRGB, [[maybe_unused]] float *RGBn) override {
                begin("ColorSamples");
                I(N);
                Fv(nRGB, (size_t)N * 3);
                Fv(RGBn, (size_t)N * 3);
                end();
            }

            void RiRelativeDetail([[maybe_unused]] float relativedetail) override {
                begin("RelativeDetail");
                F(relativedetail);
                end();
            }

            void RiOptionV([[maybe_unused]] const char *name, [[maybe_unused]] int n, [[maybe_unused]] const char *tokens[], [[maybe_unused]] const void *params[]) override {
                begin("OptionV");
                S(name);
                PL(n, tokens, params);
                end();
            }

            void RiAttributeBegin() override {
                begin("AttributeBegin");
                stack.push_back({uStep, vStep});
                end();
            }

            void RiAttributeEnd() override {
                begin("AttributeEnd");
                if (!stack.empty()) {
                    uStep = stack.back().first;
                    vStep = stack.back().second;
                    stack.pop_back();
                }
                end();
            }

            void RiColor([[maybe_unused]] float *Cs) override {
                begin("Color");
                Fv(Cs, (size_t)ribColorSamples());
                end();
            }

            void RiOpacity([[maybe_unused]] float *Cs) override {
                begin("Opacity");
                Fv(Cs, (size_t)ribColorSamples());
                end();
            }

            void RiTextureCoordinates([[maybe_unused]] float s1, [[maybe_unused]] float t1, [[maybe_unused]] float s2, [[maybe_unused]] float t2, [[maybe_unused]] float s3, [[maybe_unused]] float t3, [[maybe_unused]] float s4, [[maybe_unused]] float t4) override {
                begin("TextureCoordinates");
                F(s1);
                F(t1);
                F(s2);
                F(t2);
                F(s3);
                F(t3);
                F(s4);
                F(t4);
                end();
            }

            void *RiLightSourceV([[maybe_unused]] const char *name, [[maybe_unused]] int n, [[maybe_unused]] const char *tokens[], [[maybe_unused]] const void *params[]) override {
                begin("LightSourceV");
                S(name);
                PL(n, tokens, params);
                void *result = (void *)(uintptr_t)++handles;
                H(result);
                end();
                return result;
            }

            void *RiAreaLightSourceV([[maybe_unused]] const char *name, [[maybe_unused]] int n, [[maybe_unused]] const char *tokens[], [[maybe_unused]] const void *params[]) override {
                begin("AreaLightSourceV");
                S(name);
                PL(n, tokens, params);
                void *result = (void *)(uintptr_t)++handles;
                H(result);
                end();
                return result;
            }

            void RiIlluminate([[maybe_unused]] const void *light, [[maybe_unused]] int onoff) override {
                begin("Illuminate");
                H(light);
                I(onoff);
                end();
            }

            void RiSurfaceV([[maybe_unused]] const char *name, [[maybe_unused]] int n, [[maybe_unused]] const char *tokens[], [[maybe_unused]] const void *params[]) override {
                begin("SurfaceV");
                S(name);
                PL(n, tokens, params);
                end();
            }

            void RiBxdfV([[maybe_unused]] const char *name, [[maybe_unused]] const char *handle, [[maybe_unused]] int n, [[maybe_unused]] const char *tokens[], [[maybe_unused]] const void *params[]) override {
                begin("BxdfV");
                S(name);
                S(handle);
                PL(n, tokens, params);
                end();
            }

            void RiPatternV([[maybe_unused]] const char *name, [[maybe_unused]] const char *handle, [[maybe_unused]] int n, [[maybe_unused]] const char *tokens[], [[maybe_unused]] const void *params[]) override {
                begin("PatternV");
                S(name);
                S(handle);
                PL(n, tokens, params);
                end();
            }

            void RiAtmosphereV([[maybe_unused]] const char *name, [[maybe_unused]] int n, [[maybe_unused]] const char *tokens[], [[maybe_unused]] const void *params[]) override {
                begin("AtmosphereV");
                S(name);
                PL(n, tokens, params);
                end();
            }

            void RiInteriorV([[maybe_unused]] const char *name, [[maybe_unused]] int n, [[maybe_unused]] const char *tokens[], [[maybe_unused]] const void *params[]) override {
                begin("InteriorV");
                S(name);
                PL(n, tokens, params);
                end();
            }

            void RiExteriorV([[maybe_unused]] const char *name, [[maybe_unused]] int n, [[maybe_unused]] const char *tokens[], [[maybe_unused]] const void *params[]) override {
                begin("ExteriorV");
                S(name);
                PL(n, tokens, params);
                end();
            }

            void RiShadingRate([[maybe_unused]] float size) override {
                begin("ShadingRate");
                F(size);
                end();
            }

            void RiShadingInterpolation([[maybe_unused]] const char *type) override {
                begin("ShadingInterpolation");
                S(type);
                end();
            }

            void RiMatte([[maybe_unused]] int onoff) override {
                begin("Matte");
                I(onoff);
                end();
            }

            void RiBound([[maybe_unused]] float *bound) override {
                begin("Bound");
                Fv(bound, 6);
                end();
            }

            void RiDetail([[maybe_unused]] float *bound) override {
                begin("Detail");
                Fv(bound, 6);
                end();
            }

            void RiDetailRange([[maybe_unused]] float minvis, [[maybe_unused]] float lowtran, [[maybe_unused]] float uptran, [[maybe_unused]] float maxvis) override {
                begin("DetailRange");
                F(minvis);
                F(lowtran);
                F(uptran);
                F(maxvis);
                end();
            }

            void RiGeometricApproximation([[maybe_unused]] const char *type, [[maybe_unused]] float value) override {
                begin("GeometricApproximation");
                S(type);
                F(value);
                end();
            }

            void RiGeometricRepresentation([[maybe_unused]] const char *type) override {
                begin("GeometricRepresentation");
                S(type);
                end();
            }

            void RiOrientation([[maybe_unused]] const char *orientation) override {
                begin("Orientation");
                S(orientation);
                end();
            }

            void RiReverseOrientation() override {
                begin("ReverseOrientation");

                end();
            }

            void RiSides([[maybe_unused]] int nsides) override {
                begin("Sides");
                I(nsides);
                end();
            }

            void RiIdentity() override {
                begin("Identity");

                end();
            }

            void RiTransform([[maybe_unused]] float transform[][4]) override {
                begin("Transform");
                Fv(&transform[0][0], 16);
                end();
            }

            void RiConcatTransform([[maybe_unused]] float transform[][4]) override {
                begin("ConcatTransform");
                Fv(&transform[0][0], 16);
                end();
            }

            void RiPerspective([[maybe_unused]] float fov) override {
                begin("Perspective");
                F(fov);
                end();
            }

            void RiTranslate([[maybe_unused]] float dx, [[maybe_unused]] float dy, [[maybe_unused]] float dz) override {
                begin("Translate");
                F(dx);
                F(dy);
                F(dz);
                end();
            }

            void RiRotate([[maybe_unused]] float angle, [[maybe_unused]] float dx, [[maybe_unused]] float dy, [[maybe_unused]] float dz) override {
                begin("Rotate");
                F(angle);
                F(dx);
                F(dy);
                F(dz);
                end();
            }

            void RiScale([[maybe_unused]] float dx, [[maybe_unused]] float dy, [[maybe_unused]] float dz) override {
                begin("Scale");
                F(dx);
                F(dy);
                F(dz);
                end();
            }

            void RiSkew([[maybe_unused]] float angle, [[maybe_unused]] float dx1, [[maybe_unused]] float dy1, [[maybe_unused]] float dz1, [[maybe_unused]] float dx2, [[maybe_unused]] float dy2, [[maybe_unused]] float dz2) override {
                begin("Skew");
                F(angle);
                F(dx1);
                F(dy1);
                F(dz1);
                F(dx2);
                F(dy2);
                F(dz2);
                end();
            }

            void RiDeformationV([[maybe_unused]] const char *name, [[maybe_unused]] int n, [[maybe_unused]] const char *tokens[], [[maybe_unused]] const void *params[]) override {
                begin("DeformationV");
                S(name);
                PL(n, tokens, params);
                end();
            }

            void RiDisplacementV([[maybe_unused]] const char *name, [[maybe_unused]] int n, [[maybe_unused]] const char *tokens[], [[maybe_unused]] const void *params[]) override {
                begin("DisplacementV");
                S(name);
                PL(n, tokens, params);
                end();
            }

            void RiCoordinateSystem([[maybe_unused]] const char *space) override {
                begin("CoordinateSystem");
                S(space);
                end();
            }

            void RiCoordSysTransform([[maybe_unused]] const char *space) override {
                begin("CoordSysTransform");
                S(space);
                end();
            }

            RtPoint *RiTransformPoints([[maybe_unused]] const char *fromspace, [[maybe_unused]] const char *tospace, [[maybe_unused]] int npoints, [[maybe_unused]] RtPoint *points) override {
                begin("TransformPoints");
                S(fromspace);
                S(tospace);
                I(npoints);
                end();
                return points;
            }

            void RiTransformBegin() override {
                begin("TransformBegin");

                end();
            }

            void RiTransformEnd() override {
                begin("TransformEnd");

                end();
            }

            void RiAttributeV([[maybe_unused]] const char *name, [[maybe_unused]] int n, [[maybe_unused]] const char *tokens[], [[maybe_unused]] const void *params[]) override {
                begin("AttributeV");
                S(name);
                PL(n, tokens, params);
                end();
            }

            void RiPolygonV([[maybe_unused]] int nvertices, [[maybe_unused]] int n, [[maybe_unused]] const char *tokens[], [[maybe_unused]] const void *params[]) override {
                begin("PolygonV");
                I(nvertices);
                PL(n, tokens, params, PLCounts{nvertices, nvertices, nvertices, 1});
                end();
            }

            void RiGeneralPolygonV([[maybe_unused]] int nloops, [[maybe_unused]] int *nverts, [[maybe_unused]] int n, [[maybe_unused]] const char *tokens[], [[maybe_unused]] const void *params[]) override {
                begin("GeneralPolygonV");
                I(nloops);
                Iv(nverts, (size_t)nloops);
                int total = 0;
                for (int i = 0; i < nloops; i++)
                    total += nverts[i];
                PL(n, tokens, params, PLCounts{total, total, total, 1});
                end();
            }

            void RiPointsPolygonsV([[maybe_unused]] int npolys, [[maybe_unused]] int *nverts, [[maybe_unused]] int *verts, [[maybe_unused]] int n, [[maybe_unused]] const char *tokens[], [[maybe_unused]] const void *params[]) override {
                begin("PointsPolygonsV");
                I(npolys);
                int total = 0;
                for (int i = 0; i < npolys; i++)
                    total += nverts[i];
                Iv(nverts, (size_t)npolys);
                Iv(verts, (size_t)total);
                int mvertex = 0;
                for (int i = 0; i < total; i++)
                    if (verts[i] > mvertex)
                        mvertex = verts[i];
                mvertex++;
                PL(n, tokens, params, PLCounts{mvertex, mvertex, total, npolys});
                end();
            }

            void RiPointsGeneralPolygonsV([[maybe_unused]] int npolys, [[maybe_unused]] int *nloops, [[maybe_unused]] int *nverts, [[maybe_unused]] int *verts, [[maybe_unused]] int n, [[maybe_unused]] const char *tokens[], [[maybe_unused]] const void *params[]) override {
                begin("PointsGeneralPolygonsV");
                I(npolys);
                int nl = 0;
                for (int i = 0; i < npolys; i++)
                    nl += nloops[i];
                int total = 0;
                for (int k = 0; k < nl; k++)
                    total += nverts[k];
                Iv(nloops, (size_t)npolys);
                Iv(nverts, (size_t)nl);
                Iv(verts, (size_t)total);
                int nvtx = 0;
                for (int i = 0; i < total; i++)
                    if (verts[i] + 1 > nvtx)
                        nvtx = verts[i] + 1;
                PL(n, tokens, params, PLCounts{nvtx, nvtx, total, npolys});
                end();
            }

            void RiBasis([[maybe_unused]] float ubasis[][4], [[maybe_unused]] int ustep, [[maybe_unused]] float vbasis[][4], [[maybe_unused]] int vstep) override {
                begin("Basis");
                Fv(&ubasis[0][0], 16);
                I(ustep);
                Fv(&vbasis[0][0], 16);
                I(vstep);
                uStep = ustep;
                vStep = vstep;
                end();
            }

            void RiPatchV([[maybe_unused]] const char *type, [[maybe_unused]] int n, [[maybe_unused]] const char *tokens[], [[maybe_unused]] const void *params[]) override {
                begin("PatchV");
                S(type);
                int nv = 16;
                if (std::strcmp(type, "bilinear") == 0)
                    nv = 4;
                PL(n, tokens, params, PLCounts{nv, 4, 4, 1});
                end();
            }

            void RiPatchMeshV([[maybe_unused]] const char *type, [[maybe_unused]] int nu, [[maybe_unused]] const char *uwrap, [[maybe_unused]] int nv, [[maybe_unused]] const char *vwrap, [[maybe_unused]] int n, [[maybe_unused]] const char *tokens[], [[maybe_unused]] const void *params[]) override {
                begin("PatchMeshV");
                S(type);
                I(nu);
                S(uwrap);
                I(nv);
                S(vwrap);
                int uw = (std::strcmp(uwrap, "periodic") == 0), vw = (std::strcmp(vwrap, "periodic") == 0);
                int upatches, vpatches;
                if (std::strcmp(type, "bicubic") == 0) {
                    upatches = uw ? nu / (uStep ? uStep : 1) : (nu - 4) / (uStep ? uStep : 1) + 1;
                    vpatches = vw ? nv / (vStep ? vStep : 1) : (nv - 4) / (vStep ? vStep : 1) + 1;
                }
                else {
                    upatches = uw ? nu : nu - 1;
                    vpatches = vw ? nv : nv - 1;
                }
                PL(n, tokens, params, PLCounts{nu * nv, nu * nv, nu * nv, upatches * vpatches});
                end();
            }

            void RiNuPatchV([[maybe_unused]] int nu, [[maybe_unused]] int uorder, [[maybe_unused]] float *uknot, [[maybe_unused]] float umin, [[maybe_unused]] float umax, [[maybe_unused]] int nv, [[maybe_unused]] int vorder, [[maybe_unused]] float *vknot, [[maybe_unused]] float vmin, [[maybe_unused]] float vmax, [[maybe_unused]] int n, [[maybe_unused]] const char *tokens[], [[maybe_unused]] const void *params[]) override {
                begin("NuPatchV");
                I(nu);
                I(uorder);
                Fv(uknot, (size_t)(nu + uorder));
                F(umin);
                F(umax);
                I(nv);
                I(vorder);
                Fv(vknot, (size_t)(nv + vorder));
                F(vmin);
                F(vmax);
                int upatches = nu - uorder + 1, vpatches = nv - vorder + 1;
                PL(n, tokens, params, PLCounts{nu * nv, (nu - uorder + 2) * (nv - vorder + 2), (nu - uorder + 2) * (nv - vorder + 2), upatches * vpatches});
                end();
            }

            void RiTrimCurve([[maybe_unused]] int nloops, [[maybe_unused]] int *ncurves, [[maybe_unused]] int *order, [[maybe_unused]] float *knot, [[maybe_unused]] float *amin, [[maybe_unused]] float *amax, [[maybe_unused]] int *n, [[maybe_unused]] float *u, [[maybe_unused]] float *v, [[maybe_unused]] float *w) override {
                begin("TrimCurve");
                I(nloops);
                Iv(ncurves, (size_t)nloops);
                int numCurves = 0;
                for (int i = 0; i < nloops; i++)
                    numCurves += ncurves[i];
                Iv(order, (size_t)numCurves);
                size_t nk = 0, nu = 0;
                for (int i = 0; i < numCurves; i++) {
                    nk += (size_t)(n[i] + order[i]);
                    nu += (size_t)n[i];
                }
                Fv(knot, nk);
                Fv(amin, (size_t)numCurves);
                Fv(amax, (size_t)numCurves);
                Iv(n, (size_t)numCurves);
                Fv(u, nu);
                Fv(v, nu);
                Fv(w, nu);
                end();
            }

            void RiSphereV([[maybe_unused]] float radius, [[maybe_unused]] float zmin, [[maybe_unused]] float zmax, [[maybe_unused]] float thetamax, [[maybe_unused]] int n, [[maybe_unused]] const char *tokens[], [[maybe_unused]] const void *params[]) override {
                begin("SphereV");
                F(radius);
                F(zmin);
                F(zmax);
                F(thetamax);
                PL(n, tokens, params, PLCounts{4, 4, 4, 1});
                end();
            }

            void RiConeV([[maybe_unused]] float height, [[maybe_unused]] float radius, [[maybe_unused]] float thetamax, [[maybe_unused]] int n, [[maybe_unused]] const char *tokens[], [[maybe_unused]] const void *params[]) override {
                begin("ConeV");
                F(height);
                F(radius);
                F(thetamax);
                PL(n, tokens, params, PLCounts{4, 4, 4, 1});
                end();
            }

            void RiCylinderV([[maybe_unused]] float radius, [[maybe_unused]] float zmin, [[maybe_unused]] float zmax, [[maybe_unused]] float thetamax, [[maybe_unused]] int n, [[maybe_unused]] const char *tokens[], [[maybe_unused]] const void *params[]) override {
                begin("CylinderV");
                F(radius);
                F(zmin);
                F(zmax);
                F(thetamax);
                PL(n, tokens, params, PLCounts{4, 4, 4, 1});
                end();
            }

            void RiHyperboloidV([[maybe_unused]] float *point1, [[maybe_unused]] float *point2, [[maybe_unused]] float thetamax, [[maybe_unused]] int n, [[maybe_unused]] const char *tokens[], [[maybe_unused]] const void *params[]) override {
                begin("HyperboloidV");
                Fv(point1, 3);
                Fv(point2, 3);
                F(thetamax);
                PL(n, tokens, params, PLCounts{4, 4, 4, 1});
                end();
            }

            void RiParaboloidV([[maybe_unused]] float rmax, [[maybe_unused]] float zmin, [[maybe_unused]] float zmax, [[maybe_unused]] float thetamax, [[maybe_unused]] int n, [[maybe_unused]] const char *tokens[], [[maybe_unused]] const void *params[]) override {
                begin("ParaboloidV");
                F(rmax);
                F(zmin);
                F(zmax);
                F(thetamax);
                PL(n, tokens, params, PLCounts{4, 4, 4, 1});
                end();
            }

            void RiDiskV([[maybe_unused]] float height, [[maybe_unused]] float radius, [[maybe_unused]] float thetamax, [[maybe_unused]] int n, [[maybe_unused]] const char *tokens[], [[maybe_unused]] const void *params[]) override {
                begin("DiskV");
                F(height);
                F(radius);
                F(thetamax);
                PL(n, tokens, params, PLCounts{4, 4, 4, 1});
                end();
            }

            void RiTorusV([[maybe_unused]] float majorrad, [[maybe_unused]] float minorrad, [[maybe_unused]] float phimin, [[maybe_unused]] float phimax, [[maybe_unused]] float thetamax, [[maybe_unused]] int n, [[maybe_unused]] const char *tokens[], [[maybe_unused]] const void *params[]) override {
                begin("TorusV");
                F(majorrad);
                F(minorrad);
                F(phimin);
                F(phimax);
                F(thetamax);
                PL(n, tokens, params, PLCounts{4, 4, 4, 1});
                end();
            }

            void RiProcedural([[maybe_unused]] void *data, [[maybe_unused]] float *bound, [[maybe_unused]] void (*subdivfunc)(void *, float), [[maybe_unused]] void (*freefunc)(void *)) override {
                begin("Procedural");
                procedural(data, bound, subdivfunc, freefunc);
                end();
            }

            void RiGeometryV([[maybe_unused]] const char *type, [[maybe_unused]] int n, [[maybe_unused]] const char *tokens[], [[maybe_unused]] const void *params[]) override {
                begin("GeometryV");
                S(type);
                PL(n, tokens, params);
                end();
            }

            void RiCurvesV([[maybe_unused]] const char *degree, [[maybe_unused]] int ncurves, [[maybe_unused]] int nverts[], [[maybe_unused]] const char *wrap, [[maybe_unused]] int n, [[maybe_unused]] const char *tokens[], [[maybe_unused]] const void *params[]) override {
                begin("CurvesV");
                S(degree);
                I(ncurves);
                Iv(nverts, (size_t)ncurves);
                S(wrap);
                int nvx = 0, nvy = 0;
                int wrapadd = (std::strcmp(wrap, "periodic") == 0) ? 0 : 1;
                if (std::strcmp(degree, "linear") == 0) {
                    for (int i = 0; i < ncurves; i++)
                        nvx += nverts[i];
                    nvy = nvx;
                }
                else if (std::strcmp(degree, "cubic") == 0) {
                    for (int i = 0; i < ncurves; i++) {
                        nvx += nverts[i];
                        nvy += (nverts[i] - 4) / (vStep ? vStep : 1) + 1 + wrapadd;
                    }
                }
                PL(n, tokens, params, PLCounts{nvx, nvy, nvy, ncurves});
                end();
            }

            void RiPointsV([[maybe_unused]] int npts, [[maybe_unused]] int n, [[maybe_unused]] const char *tokens[], [[maybe_unused]] const void *params[]) override {
                begin("PointsV");
                I(npts);
                PL(n, tokens, params, PLCounts{npts, npts, npts, 1});
                end();
            }

            void RiSubdivisionMeshV([[maybe_unused]] const char *scheme, [[maybe_unused]] int nfaces, [[maybe_unused]] int nvertices[], [[maybe_unused]] int vertices[], [[maybe_unused]] int ntags, [[maybe_unused]] const char *tags[], [[maybe_unused]] int nargs[], [[maybe_unused]] int intargs[], [[maybe_unused]] float floatargs[], [[maybe_unused]] int n, [[maybe_unused]] const char *tokens[], [[maybe_unused]] const void *params[]) override {
                begin("SubdivisionMeshV");
                S(scheme);
                I(nfaces);
                Iv(nvertices, (size_t)nfaces);
                int j = 0;
                for (int i = 0; i < nfaces; i++)
                    j += nvertices[i];
                Iv(vertices, (size_t)j);
                int numVertices = -1;
                for (int i = 0; i < j; i++)
                    if (vertices[i] > numVertices)
                        numVertices = vertices[i];
                numVertices++;
                I(ntags);
                Sv(tags, (size_t)ntags);
                Iv(nargs, (size_t)ntags * 2);
                int numInt = 0, numFloat = 0;
                for (int i = 0; i < ntags; i++) {
                    numInt += nargs[2 * i];
                    numFloat += nargs[2 * i + 1];
                }
                Iv(intargs, (size_t)numInt);
                Fv(floatargs, (size_t)numFloat);
                PL(n, tokens, params, PLCounts{numVertices, numVertices, j, nfaces});
                end();
            }

            void RiHierarchicalSubdivisionMeshV([[maybe_unused]] const char *scheme, [[maybe_unused]] int nfaces, [[maybe_unused]] int nvertices[], [[maybe_unused]] int vertices[], [[maybe_unused]] int ntags, [[maybe_unused]] const char *tags[], [[maybe_unused]] int nargs[], [[maybe_unused]] int intargs[], [[maybe_unused]] float floatargs[], [[maybe_unused]] int noverrides, [[maybe_unused]] int overrideFaceIndex[], [[maybe_unused]] int overrideLevel[], [[maybe_unused]] const char *overrideTags[], [[maybe_unused]] float overrideValues[], [[maybe_unused]] int n, [[maybe_unused]] const char *tokens[], [[maybe_unused]] const void *params[]) override {
                begin("HierarchicalSubdivisionMeshV");
                S(scheme);
                I(nfaces);
                Iv(nvertices, (size_t)nfaces);
                int j = 0;
                for (int i = 0; i < nfaces; i++)
                    j += nvertices[i];
                Iv(vertices, (size_t)j);
                int numVertices = -1;
                for (int i = 0; i < j; i++)
                    if (vertices[i] > numVertices)
                        numVertices = vertices[i];
                numVertices++;
                I(ntags);
                Sv(tags, (size_t)ntags);
                Iv(nargs, (size_t)ntags * 2);
                int numInt = 0, numFloat = 0;
                for (int i = 0; i < ntags; i++) {
                    numInt += nargs[2 * i];
                    numFloat += nargs[2 * i + 1];
                }
                Iv(intargs, (size_t)numInt);
                Fv(floatargs, (size_t)numFloat);
                I(noverrides);
                Iv(overrideFaceIndex, (size_t)noverrides);
                Iv(overrideLevel, (size_t)noverrides);
                Sv(overrideTags, (size_t)noverrides);
                Fv(overrideValues, (size_t)noverrides);
                PL(n, tokens, params, PLCounts{numVertices, numVertices, j, nfaces});
                end();
            }

            void RiBlobbyV([[maybe_unused]] int nleaf, [[maybe_unused]] int ncode, [[maybe_unused]] int code[], [[maybe_unused]] int nflt, [[maybe_unused]] float flt[], [[maybe_unused]] int nstr, [[maybe_unused]] const char *str[], [[maybe_unused]] int n, [[maybe_unused]] const char *tokens[], [[maybe_unused]] const void *params[]) override {
                begin("BlobbyV");
                I(nleaf);
                I(ncode);
                Iv(code, (size_t)ncode);
                I(nflt);
                Fv(flt, (size_t)nflt);
                I(nstr);
                Sv(str, (size_t)nstr);
                PL(n, tokens, params, PLCounts{nleaf, nleaf, nleaf, 1});
                end();
            }

            void RiProcDelayedReadArchive([[maybe_unused]] const char *data, [[maybe_unused]] float detail) override {
                begin("ProcDelayedReadArchive");
                S(data);
                F(detail);
                end();
            }

            void RiProcRunProgram([[maybe_unused]] const char *data, [[maybe_unused]] float detail) override {
                begin("ProcRunProgram");
                S(data);
                F(detail);
                end();
            }

            void RiProcDynamicLoad([[maybe_unused]] const char *data, [[maybe_unused]] float detail) override {
                begin("ProcDynamicLoad");
                S(data);
                F(detail);
                end();
            }

            void RiProcFree([[maybe_unused]] const char *a0) override {
                begin("ProcFree");

                end();
            }

            void RiSolidBegin([[maybe_unused]] const char *type) override {
                begin("SolidBegin");
                S(type);
                end();
            }

            void RiSolidEnd() override {
                begin("SolidEnd");

                end();
            }

            void *RiObjectBegin() override {
                begin("ObjectBegin");

                void *result = (void *)(uintptr_t)++handles;
                I((long long)(uintptr_t)result);
                end();
                return result;
            }

            void RiObjectEnd() override {
                begin("ObjectEnd");

                end();
            }

            void RiObjectInstance([[maybe_unused]] const void *handle) override {
                begin("ObjectInstance");
                H(handle);
                end();
            }

            void RiMotionBeginV([[maybe_unused]] int N, [[maybe_unused]] float times[]) override {
                begin("MotionBeginV");
                I(N);
                Fv(times, (size_t)N);
                end();
            }

            void RiMotionEnd() override {
                begin("MotionEnd");

                end();
            }

            void RiMakeTextureV([[maybe_unused]] const char *pic, [[maybe_unused]] const char *tex, [[maybe_unused]] const char *swrap, [[maybe_unused]] const char *twrap, [[maybe_unused]] float (*filterfunc)(float, float, float, float), [[maybe_unused]] float swidth, [[maybe_unused]] float twidth, [[maybe_unused]] int n, [[maybe_unused]] const char *tokens[], [[maybe_unused]] const void *params[]) override {
                begin("MakeTextureV");
                S(pic);
                S(tex);
                S(swrap);
                S(twrap);
                FILT(filterfunc);
                F(swidth);
                F(twidth);
                PL(n, tokens, params);
                end();
            }

            void RiMakeBumpV([[maybe_unused]] const char *pic, [[maybe_unused]] const char *tex, [[maybe_unused]] const char *swrap, [[maybe_unused]] const char *twrap, [[maybe_unused]] float (*filterfunc)(float, float, float, float), [[maybe_unused]] float swidth, [[maybe_unused]] float twidth, [[maybe_unused]] int n, [[maybe_unused]] const char *tokens[], [[maybe_unused]] const void *params[]) override {
                begin("MakeBumpV");
                S(pic);
                S(tex);
                S(swrap);
                S(twrap);
                FILT(filterfunc);
                F(swidth);
                F(twidth);
                PL(n, tokens, params);
                end();
            }

            void RiMakeLatLongEnvironmentV([[maybe_unused]] const char *pic, [[maybe_unused]] const char *tex, [[maybe_unused]] float (*filterfunc)(float, float, float, float), [[maybe_unused]] float swidth, [[maybe_unused]] float twidth, [[maybe_unused]] int n, [[maybe_unused]] const char *tokens[], [[maybe_unused]] const void *params[]) override {
                begin("MakeLatLongEnvironmentV");
                S(pic);
                S(tex);
                FILT(filterfunc);
                F(swidth);
                F(twidth);
                PL(n, tokens, params);
                end();
            }

            void RiMakeCubeFaceEnvironmentV([[maybe_unused]] const char *px, [[maybe_unused]] const char *nx, [[maybe_unused]] const char *py, [[maybe_unused]] const char *ny, [[maybe_unused]] const char *pz, [[maybe_unused]] const char *nz, [[maybe_unused]] const char *tex, [[maybe_unused]] float fov, [[maybe_unused]] float (*filterfunc)(float, float, float, float), [[maybe_unused]] float swidth, [[maybe_unused]] float twidth, [[maybe_unused]] int n, [[maybe_unused]] const char *tokens[], [[maybe_unused]] const void *params[]) override {
                begin("MakeCubeFaceEnvironmentV");
                S(px);
                S(nx);
                S(py);
                S(ny);
                S(pz);
                S(nz);
                S(tex);
                F(fov);
                FILT(filterfunc);
                F(swidth);
                F(twidth);
                PL(n, tokens, params);
                end();
            }

            void RiMakeShadowV([[maybe_unused]] const char *pic, [[maybe_unused]] const char *tex, [[maybe_unused]] int n, [[maybe_unused]] const char *tokens[], [[maybe_unused]] const void *params[]) override {
                begin("MakeShadowV");
                S(pic);
                S(tex);
                PL(n, tokens, params);
                end();
            }

            void RiMakeBrickMapV([[maybe_unused]] int n, [[maybe_unused]] const char **src, [[maybe_unused]] const char *dest, [[maybe_unused]] int numTokens, [[maybe_unused]] const char *tokens[], [[maybe_unused]] const void *params[]) override {
                begin("MakeBrickMapV");
                I(n);
                Sv(src, (size_t)n);
                S(dest);
                I(numTokens);
                PL(numTokens, tokens, params);
                end();
            }

            void RiArchiveRecord([[maybe_unused]] const char *type, [[maybe_unused]] const char *format, [[maybe_unused]] va_list args) override {
                begin("ArchiveRecord");
                S(type);
                S(format);
                archiveRecord(format, args);
                end();
            }

            void RiReadArchiveV([[maybe_unused]] const char *filename, [[maybe_unused]] void (*callback)(const char *, ...), [[maybe_unused]] int n, [[maybe_unused]] const char *tokens[], [[maybe_unused]] const void *params[]) override {
                begin("ReadArchiveV");
                S(filename);
                PL(n, tokens, params);
                end();
            }

            void *RiArchiveBeginV([[maybe_unused]] const char *name, [[maybe_unused]] int n, [[maybe_unused]] const char *tokens[], [[maybe_unused]] const void *parms[]) override {
                begin("ArchiveBeginV");
                S(name);
                PL(n, tokens, parms);
                end();
                return nullptr;
            }

            void RiArchiveEnd() override {
                begin("ArchiveEnd");

                end();
            }

            void RiResourceV([[maybe_unused]] const char *handle, [[maybe_unused]] const char *type, [[maybe_unused]] int n, [[maybe_unused]] const char *tokens[], [[maybe_unused]] const void *parms[]) override {
                begin("ResourceV");
                S(handle);
                S(type);
                PL(n, tokens, parms);
                end();
            }

            void RiResourceBegin() override {
                begin("ResourceBegin");

                end();
            }

            void RiResourceEnd() override {
                begin("ResourceEnd");

                end();
            }

            void RiIfBeginV([[maybe_unused]] const char *expr, [[maybe_unused]] int n, [[maybe_unused]] const char *tokens[], [[maybe_unused]] const void *parms[]) override {
                begin("IfBeginV");
                S(expr);
                PL(n, tokens, parms);
                end();
            }

            void RiElseIfV([[maybe_unused]] const char *expr, [[maybe_unused]] int n, [[maybe_unused]] const char *tokens[], [[maybe_unused]] const void *parms[]) override {
                begin("ElseIfV");
                S(expr);
                PL(n, tokens, parms);
                end();
            }

            void RiElse() override {
                begin("Else");

                end();
            }

            void RiIfEnd() override {
                begin("IfEnd");

                end();
            }
    };

    // ---- the three helpers of the baseline and of the tests that compare with it ----------------------------------------

    namespace detail {
        inline CRiInterface *makeCallLog(void *) { return new CCallLog(); }
    } // namespace detail

    // The file parsed into the double: its log. The caller sets the working directory (a ReadArchive name resolves against it)
    // and passes the file as it wants the parser to name it in a message.
    inline std::string callLogOf(const char *path) {
        RiRegisterBackEnd("ribbinary-calllog", &detail::makeCallLog);
        globalArena.init();
        CRiInterface *context = RiBeginBackEnd("ribbinary-calllog", nullptr);
        if (context == nullptr) {
            globalArena.tini();
            return "!no-context\n";
        }
        CCallLog *log = static_cast<CCallLog *>(context);
        CCallLog::active() = log;
        RiErrorHandler(CCallLog::diagnosticHandler);
        ribParse(path, nullptr);
        std::string text = log->text;
        CCallLog::active() = nullptr;
        RiEndBackEnd(context);
        globalArena.tini();
        return text;
    }

    // The two header lines CRibOut writes that change from run to run: the version marker and the date
    inline std::string maskRibHeader(const std::string &written) {
        std::string out;
        size_t at = 0;
        while (at < written.size()) {
            size_t eol = written.find('\n', at);
            const size_t stop = eol == std::string::npos ? written.size() : eol + 1;
            const std::string line = written.substr(at, stop - at);
            if (line.rfind("##CreationDate", 0) == 0)
                out += "##CreationDate <date>\n";
            else if (line.rfind("##Creator", 0) == 0)
                out += "##Creator openRender <version>\n";
            else
                out += line;
            at = stop;
        }
        return out;
    }

    // The file parsed into CRibOut through RiBegin (the way the C API reaches the writer, as test_writer_text.cpp does): the bytes written to
    // outFile (an absolute path), the header masked
    inline std::string ribOutBytesOf(const char *path, const char *outFile) {
        RiBegin(const_cast<RtToken>(outFile));
        CRenderer::initDeclarations();
        globalArena.init();
        ribParse(path, nullptr);
        globalArena.tini();
        CRenderer::shutdownDeclarations();
        RiEnd();
        std::string bytes;
        if (FILE *f = std::fopen(outFile, "rb")) {
            char buffer[65536];
            size_t got;
            while ((got = std::fread(buffer, 1, sizeof(buffer), f)) > 0)
                bytes.append(buffer, got);
            std::fclose(f);
        }
        return maskRibHeader(bytes);
    }

    // SHA-256 of a byte string, 64 lower-case hex digits
    inline std::string sha256Hex(const std::string &data) {
        static const std::uint32_t k[64] = {
            0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01, 0x243185be,
            0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174, 0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa,
            0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967, 0x27b70a85,
            0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, 0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3,
            0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070, 0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f,
            0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};
        std::uint32_t h[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
        std::string msg = data;
        const std::uint64_t bitLength = static_cast<std::uint64_t>(data.size()) * 8;
        msg += static_cast<char>(0x80);
        while (msg.size() % 64 != 56)
            msg += '\0';
        for (int shift = 56; shift >= 0; shift -= 8)
            msg += static_cast<char>((bitLength >> shift) & 0xff);
        auto rotr = [](std::uint32_t x, int n) { return (x >> n) | (x << (32 - n)); };
        for (size_t block = 0; block < msg.size(); block += 64) {
            std::uint32_t w[64];
            for (int i = 0; i < 16; ++i) {
                const unsigned char *q = reinterpret_cast<const unsigned char *>(msg.data()) + block + 4 * i;
                w[i] = (std::uint32_t(q[0]) << 24) | (std::uint32_t(q[1]) << 16) | (std::uint32_t(q[2]) << 8) | std::uint32_t(q[3]);
            }
            for (int i = 16; i < 64; ++i) {
                const std::uint32_t s0 = rotr(w[i - 15], 7) ^ rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
                const std::uint32_t s1 = rotr(w[i - 2], 17) ^ rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
                w[i] = w[i - 16] + s0 + w[i - 7] + s1;
            }
            std::uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4], f = h[5], g = h[6], hh = h[7];
            for (int i = 0; i < 64; ++i) {
                const std::uint32_t t1 = hh + (rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25)) + ((e & f) ^ (~e & g)) + k[i] + w[i];
                const std::uint32_t t2 = (rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22)) + ((a & b) ^ (a & c) ^ (b & c));
                hh = g;
                g = f;
                f = e;
                e = d + t1;
                d = c;
                c = b;
                b = a;
                a = t1 + t2;
            }
            h[0] += a;
            h[1] += b;
            h[2] += c;
            h[3] += d;
            h[4] += e;
            h[5] += f;
            h[6] += g;
            h[7] += hh;
        }
        static const char digits[] = "0123456789abcdef";
        std::string hex;
        for (int i = 0; i < 8; ++i)
            for (int shift = 28; shift >= 0; shift -= 4)
                hex += digits[(h[i] >> shift) & 15];
        return hex;
    }

} // namespace ribbinary

#endif
