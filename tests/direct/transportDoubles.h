/*
 * Spec 042, Phase 2 (T039): the doubles of the transport tables, header only, used by the integrator tests that run no hider.
 *
 *   FilmDouble        an OrTransportFilm that records every writeSamples and asserts what the contract says: first + n <= work->n, every sample written
 *                     exactly once (written() counts the writes of each sample), finite radiance and opacity (a NaN or an infinity that reaches it is a
 *                     failure of the integrator, counted in nonFinite())
 *   ServicesDouble    an OrTransportServices bound to itself (call = this): scripted lights whose samples and evaluations are functions given by the test,
 *                     a scripted visibility, the real OrBsdfTable and the real tree accessors, real draws from spec 039's sub-streams (recorded by site and
 *                     key), and the notices recorded by key. It is the batched, once-per-call-context contract of contracts/integrator-abi-2.1.md: an answer
 *                     lives until the next sampleLight/evalLight call
 *   WorkBuilder       an OrRenderWork over one point (or n points) with a tree, as a hider hands it
 */
#ifndef TESTS_DIRECT_TRANSPORT_DOUBLES_H
#define TESTS_DIRECT_TRANSPORT_DOUBLES_H

#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "closureTree.h"
#include "common/sampling.h"
#include "directHarness.h"
#include "transport/film.h"
#include "transport/integratorAbi.h"
#include "transport/transportServices.h"

namespace directtest {

    namespace sampling = openrender::sampling;

    // ---- the film --------------------------------------------------------------------------------------------------------------------

    class FilmDouble {
        public:
            explicit FilmDouble(int n = 0) { reset(n); }
            void reset(int n) {
                n_ = n;
                radiance_.assign((size_t)n * 3, 0.0f);
                opacity_.assign((size_t)n * 3, 0.0f);
                writes_.assign((size_t)n, 0);
                outOfRange_ = nonFinite_ = calls_ = 0;
            }
            OrTransportFilm table() {
                OrTransportFilm f;
                std::memset(&f, 0, sizeof(f));
                f.structSize = sizeof(OrTransportFilm);
                f.context = this;
                f.writeSamples = &FilmDouble::write;
                return f;
            }
            int n() const { return n_; }
            const float *radiance(int i) const { return &radiance_[(size_t)i * 3]; }
            const float *opacity(int i) const { return &opacity_[(size_t)i * 3]; }
            int written(int i) const { return writes_[(size_t)i]; }
            int outOfRange() const { return outOfRange_; }
            int nonFinite() const { return nonFinite_; }
            int calls() const { return calls_; }
            bool everySampleOnce() const {
                for (int w : writes_)
                    if (w != 1)
                        return false;
                return outOfRange_ == 0;
            }

        private:
            static void write(void *context, int first, int n, const float *radiance, const float *opacity) {
                FilmDouble *self = static_cast<FilmDouble *>(context);
                ++self->calls_;
                if (first < 0 || n < 0 || first + n > self->n_) {
                    ++self->outOfRange_;
                    return;
                }
                for (int i = 0; i < n; ++i) {
                    for (int k = 0; k < 3; ++k) {
                        const float r = radiance[3 * i + k], o = opacity[3 * i + k];
                        if (!std::isfinite(r) || !std::isfinite(o))
                            ++self->nonFinite_;
                        self->radiance_[(size_t)(first + i) * 3 + k] = r;
                        self->opacity_[(size_t)(first + i) * 3 + k] = o;
                    }
                    ++self->writes_[(size_t)(first + i)];
                }
            }
            int n_ = 0, outOfRange_ = 0, nonFinite_ = 0, calls_ = 0;
            std::vector<float> radiance_, opacity_;
            std::vector<int> writes_;
    };

    // ---- the services ----------------------------------------------------------------------------------------------------------------

    // One entry of an answer (a light sample or an evaluation)
    struct DoubleEntry {
            uint8_t status = OR_LIGHT_STATUS_OK;
            uint8_t measure = OR_LIGHT_MEASURE_SOLID_ANGLE;
            uint32_t flags = 0;
            float wi[3] = {0, 0, -1};
            float contribution[3] = {1, 1, 1};
            float opacity[3] = {1, 1, 1};
            float distance = 1.0f;
            float pdf = 1.0f;
            float pdfSelect = 1.0f;
            float nonDiffuse = 0.0f, nonSpecular = 0.0f;
            OrLightPoint point = {};
    };

    struct DoubleLight {
            uint8_t lightClass = OR_LIGHT_AREA;
            uint64_t key = 1;
            bool hasEvalDirect = true;
            const char *kindName = "double";
            std::function<DoubleEntry(float u1, float u2)> sample; // light strategy
            std::function<DoubleEntry(const float *wi)> eval;      // BSDF strategy (evalDirect); an entry with status NO_SAMPLE when wi misses
    };

    class ServicesDouble {
        public:
            struct DrawRecord {
                    uint64_t keyFull;
                    uint16_t site;
                    uint32_t occurrence, index;
            };

            ServicesDouble() {
                std::memset(&table_, 0, sizeof(table_));
                table_.structSize = sizeof(OrTransportServices);
                table_.openSamplePoints = &ServicesDouble::open;
                table_.closeSamplePoints = &ServicesDouble::close;
                table_.eligibleLights = &ServicesDouble::eligible;
                table_.sampleLight = &ServicesDouble::sample;
                table_.evalLight = &ServicesDouble::eval;
                table_.visibility = &ServicesDouble::visible;
                table_.bsdf = orBsdfTable();
                table_.treePresence = &ServicesDouble::presence;
                table_.treeEmission = &ServicesDouble::emission;
                table_.treeHoldout = &ServicesDouble::holdout;
                table_.treeFlatten = nullptr;
                table_.draw = &ServicesDouble::draw;
                table_.notice = &ServicesDouble::notice;
            }
            OrTransportHost host() {
                OrTransportHost h;
                std::memset(&h, 0, sizeof(h));
                h.structSize = sizeof(OrTransportHost);
                h.services = &table_;
                h.call = this;
                return h;
            }

            // the script
            std::vector<DoubleLight> lights;
            std::function<float(const float *wi, const DoubleEntry &entry)> transmittance = [](const float *, const DoubleEntry &) { return 1.0f; };
            sampling::Backend backend = sampling::Backend::Sobol;

            // the record
            int opens = 0, closes = 0, sampleCalls = 0, evalCalls = 0, visibilityCalls = 0;
            int lastQuality = -1;
            std::vector<DrawRecord> draws;
            std::map<std::string, int> notices; // key -> times asked (the real service writes the first of each key per frame)
            std::set<int> evalLights;           // list indices evalLight was asked of
            std::vector<int> sampledPerLight;   // sampleLight calls per list index

        private:
            static ServicesDouble &self(void *call) { return *static_cast<ServicesDouble *>(call); }

            static OrStatus open(void *call, const OrRenderWork *) {
                ServicesDouble &s = self(call);
                ++s.opens;
                return OR_STATUS_OK;
            }
            static void close(void *call) { ++self(call).closes; }
            static OrStatus eligible(void *call, const OrLightRefBatch *, int, OrTransportLightList *list) {
                ServicesDouble &s = self(call);
                list->token = ++s.token_;
                list->numLights = (int)s.lights.size();
                const int n = (int)s.lights.size() < list->capacity ? (int)s.lights.size() : list->capacity;
                for (int i = 0; i < n; ++i) {
                    OrTransportLight &out = list->lights[i];
                    std::memset(&out, 0, sizeof(out));
                    out.lightClass = s.lights[(size_t)i].lightClass;
                    out.key = s.lights[(size_t)i].key;
                    out.kindName = s.lights[(size_t)i].kindName;
                    out.hasEvalDirect = s.lights[(size_t)i].hasEvalDirect ? 1 : 0;
                }
                if ((int)s.sampledPerLight.size() < (int)s.lights.size())
                    s.sampledPerLight.assign(s.lights.size(), 0);
                return OR_STATUS_OK;
            }
            // the entries into the caller's arrays
            static void publish(int n, const std::vector<DoubleEntry> &entries, uint8_t cls, OrTransportDirectAnswer *out) {
                out->numPoints = n;
                out->numEntries = n;
                for (int i = 0; i < n; ++i) {
                    const DoubleEntry &e = entries[(size_t)i];
                    out->first[i] = i;
                    out->count[i] = 1;
                    out->status[i] = e.status;
                    out->lightClass[i] = cls;
                    out->measure[i] = e.measure;
                    out->flags[i] = e.flags;
                    for (int k = 0; k < 3; ++k) {
                        out->wi[3 * i + k] = e.wi[k];
                        out->contribution[3 * i + k] = e.contribution[k];
                        out->opacity[3 * i + k] = e.opacity[k];
                    }
                    out->distance[i] = e.distance;
                    out->pdf[i] = e.pdf;
                    out->pdfSelect[i] = e.pdfSelect;
                    out->point[i] = e.point;
                    out->nonDiffuse[i] = e.nonDiffuse;
                    out->nonSpecular[i] = e.nonSpecular;
                    out->ordinal[i] = 0;
                    out->lightKey[i] = 0;
                    out->excludeLight[i] = nullptr;
                }
            }
            static OrStatus sample(void *call, const OrLightRefBatch *ref, const OrTransportLightList *list, int light, const float *u, OrTransportDirectAnswer *out) {
                ServicesDouble &s = self(call);
                ++s.sampleCalls;
                if (list == nullptr || list->token != s.token_ || ref->n > out->capacity)
                    return OR_STATUS_BAD_ARGUMENT;
                if (light < 0 || (size_t)light >= s.lights.size() || !s.lights[(size_t)light].sample)
                    return OR_STATUS_UNSUPPORTED;
                if ((int)s.sampledPerLight.size() <= light)
                    s.sampledPerLight.resize((size_t)light + 1, 0);
                ++s.sampledPerLight[(size_t)light];
                std::vector<DoubleEntry> entries;
                for (int i = 0; i < ref->n; ++i)
                    entries.push_back(s.lights[(size_t)light].sample(u[2 * i], u[2 * i + 1]));
                publish(ref->n, entries, s.lights[(size_t)light].lightClass, out);
                s.lastAnswer_ = entries;
                s.lastWi_.clear();
                return OR_STATUS_OK;
            }
            static OrStatus eval(void *call, const OrLightRefBatch *ref, const OrTransportLightList *list, int light, const float *wi, OrTransportDirectAnswer *out) {
                ServicesDouble &s = self(call);
                ++s.evalCalls;
                if (list == nullptr || list->token != s.token_ || ref->n > out->capacity)
                    return OR_STATUS_BAD_ARGUMENT;
                s.evalLights.insert(light);
                if (light < 0 || (size_t)light >= s.lights.size() || !s.lights[(size_t)light].hasEvalDirect || !s.lights[(size_t)light].eval)
                    return OR_STATUS_UNSUPPORTED;
                std::vector<DoubleEntry> entries;
                for (int i = 0; i < ref->n; ++i)
                    entries.push_back(s.lights[(size_t)light].eval(wi + 3 * i));
                publish(ref->n, entries, s.lights[(size_t)light].lightClass, out);
                s.lastAnswer_ = entries;
                s.lastWi_.assign(wi, wi + 3 * ref->n);
                return OR_STATUS_OK;
            }
            static OrStatus visible(void *call, const OrLightRefBatch *, const OrTransportDirectAnswer *answer, int quality, OrVisibilityResult *out) {
                ServicesDouble &s = self(call);
                ++s.visibilityCalls;
                s.lastQuality = quality;
                // the answer is the caller's: one result per entry of it (the script's transmittance is told the direction the entry was asked along)
                for (size_t i = 0; i < (size_t)answer->numEntries && i < s.lastAnswer_.size(); ++i) {
                    const float t = s.transmittance(s.lastWi_.size() >= 3 * (i + 1) ? &s.lastWi_[3 * i] : s.lastAnswer_[i].wi, s.lastAnswer_[i]);
                    std::memset(&out[i], 0, sizeof(out[i]));
                    for (int k = 0; k < 3; ++k)
                        out[i].transmittance[k] = t;
                    out[i].valid = 1;
                    out[i].quality = OR_VISIBILITY_APPROXIMATE;
                }
                return OR_STATUS_OK;
            }
            static float presence(const OrClosureNode *t) { return openrender::shading::closureTreePresence(t); }
            static void emission(const OrClosureNode *t, float out[3]) { openrender::shading::closureTreeEmission(t).toArray3(out); }
            static float holdout(const OrClosureNode *t) { return openrender::shading::closureTreeHoldout(t); }
            static void draw(void *call, const OrSampleKey *key, uint16_t site, uint32_t occurrence, uint32_t index, int dims, float *out) {
                ServicesDouble &s = self(call);
                s.draws.push_back({key->full, site, occurrence, index});
                sampling::SampleKey k;
                k.full = key->full;
                k.path = key->path;
                k.pixelSampleIndex = key->pixelSampleIndex;
                k.kind = key->kind;
                const sampling::SubstreamKey sub = sampling::substream(k, 0, site, occurrence, 0, 1);
                if (dims == 1)
                    out[0] = sampling::get1D(s.backend, sub, 0, index);
                else if (dims == 2) {
                    const sampling::Sample2D a = sampling::get2D(s.backend, sub, 0, index);
                    out[0] = a.u, out[1] = a.v;
                }
                else if (dims == 3) {
                    const sampling::Sample3D a = sampling::get3D(s.backend, sub, 0, index);
                    out[0] = a.u, out[1] = a.v, out[2] = a.w;
                }
                else {
                    const sampling::Sample4D a = sampling::get4D(s.backend, sub, 0, index);
                    out[0] = a.u, out[1] = a.v, out[2] = a.w, out[3] = a.x;
                }
            }
            static void notice(void *call, const char *key, int, const char *) { ++self(call).notices[key]; }

            OrTransportServices table_;
            uint64_t token_ = 0;
            std::vector<DoubleEntry> lastAnswer_;
            std::vector<float> lastWi_;
    };

    // ---- the work --------------------------------------------------------------------------------------------------------------------

    // One batch of n samples sharing the arrays a test fills; the keys are cameraKey-style values, distinct per sample
    struct WorkBuilder {
            int n = 1;
            std::vector<float> P, Ng, I, time, Os;
            std::vector<OrSampleKey> keys;
            std::vector<const OrClosureNode *> trees;
            OrTransportFilm film = {};
            OrRenderWork work = {};

            explicit WorkBuilder(int count = 1) : n(count) {
                P.assign((size_t)n * 3, 0.0f);
                Ng.assign((size_t)n * 3, 0.0f);
                I.assign((size_t)n * 3, 0.0f);
                time.assign((size_t)n, 0.0f);
                Os.assign((size_t)n * 3, 1.0f);
                keys.resize((size_t)n);
                trees.assign((size_t)n, nullptr);
                for (int i = 0; i < n; ++i) {
                    P[(size_t)i * 3 + 2] = 1.0f;
                    Ng[(size_t)i * 3 + 2] = -1.0f; // faces the eye
                    I[(size_t)i * 3 + 2] = 1.0f;   // the camera ray goes along +z
                    keys[(size_t)i].full = 0x9E3779B97F4A7C15ull * (uint64_t)(i + 1);
                    keys[(size_t)i].path = keys[(size_t)i].full;
                    keys[(size_t)i].pixelSampleIndex = i;
                    keys[(size_t)i].kind = 0;
                }
            }
            const OrRenderWork &build(const OrTransportFilm *filmTable, uint32_t scope = OR_WORK_OPEN_SCOPE) {
                std::memset(&work, 0, sizeof(work));
                work.structSize = sizeof(OrRenderWork);
                work.n = n;
                work.P = P.data();
                work.Ng = Ng.data();
                work.I = I.data();
                work.time = time.data();
                work.keys = keys.data();
                work.trees = trees.data();
                work.Os = Os.data();
                work.scope = scope;
                work.origin = OR_WORK_ORIGIN_CAMERA_VISIBILITY;
                work.pathDepth = 0;
                work.rayType = OR_WORK_RAY_CAMERA;
                work.film = filmTable;
                return work;
            }
    };

} // namespace directtest

#endif
