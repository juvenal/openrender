/**
 * Project: openRender
 *
 * File: lightService.h
 *
 * Description:
 *   The light service (spec 041, contracts/light-service.md): one CLightService per hider thread, owned by CHider and installed on its context. Phase 5 is the core: the
 *   reference batch, eligibility, selection, direct sampling and its density, and frame-wide emission, over the registered kinds and the frame's seam lights. The classic
 *   and bound area kinds are Phases 8 and 10 (their entry points still answer UNSUPPORTED). The service draws, writes and allocates nothing until a consumer calls it,
 *   keeps no counter and no global.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#ifndef LIGHTSERVICE_H
#define LIGHTSERVICE_H

#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <vector>

#include "lightFrame.h"

class CShadingContext;
class CShaderInstance;

class CShaderGroupRefTarget;

namespace openrender::shading {

    // An index into the per-call eligible list (a direct query) or into the frame's emission list (LightFrame::lights, then its seam lights); kind null is no light
    struct OrLightHandle {
            int index = -1;
            const OrLightKindTable *kind = nullptr;
    };

    struct ClassicRun; // classicLight.h: what one run of a classic light left (internal)

    struct EligibleLight {
            OrLightHandle handle;
            uint64_t key;
            uint8_t lightClass; // OrLightClass at the batch's first point
            bool seam;
            OrLightInstance *instance = nullptr; // the kind's instance: a seam light's own, the service's classic wrapper for an attributes light, null for the rsl2 slot
            // an attributes light's one run over the reference batch the list was made for (classic-adapter.md: the light runs ONCE per eligibleLights call, so a light that draws
            // from the sample stream draws the same numbers as illuminance's run); null for every other light
            std::shared_ptr<const ClassicRun> run;
    };

    // The eligible lights of a batch in order: the current attributes' light sources, then the frame's seam lights; the ones that are not sampleable are listed too
    struct EligibleLights {
            std::vector<EligibleLight> lights;
            // A list that holds a stored run is valid only for the batch it was made for (light-service.md): the fingerprint of that batch's inputs to a classic run (n and the values of
            // P, Ns, cosAngle and time, a NULL Ns, cosAngle or time hashed as the zeros the run treats it as). sampleLight and sampleDirect answer UNAVAILABLE for a batch with another.
            bool fingerprinted = false;
            uint64_t fingerprint = 0;
    };

    // The answer of a direct query: per point numPoints, first[p] and count[p] into the entry arrays (one entry per point in this phase)
    struct OrDirectAnswer {
            int numPoints = 0;
            std::vector<int> first, count;
            std::vector<uint8_t> status, lightClass, measure;
            std::vector<uint32_t> flags;
            std::vector<OrLightHandle> light;
            std::vector<float> wi, contribution, opacity, distance, pdf, pdfSelect;
            std::vector<OrLightPoint> point;
            std::vector<int> ordinal, category;
            std::vector<float> nonDiffuse, nonSpecular;
            // Per entry, filled by sampleLight and sampleDirect for visibility() (empty in an answer built by hand: no light excluded, key 0): the identity the entry's probe must not be
            // blocked by (the bound light's emitters for `boundarea`, the `emitters` of a `mesh`, null otherwise) and the light's key
            std::vector<const CShaderGroupRefTarget *> excludeLight;
            std::vector<uint64_t> lightKey;
    };

    struct OrEmissionAnswer {
            int n = 0;
            std::vector<uint8_t> status, positionMeasure, directionMeasure;
            std::vector<uint32_t> flags;
            std::vector<OrLightHandle> light;
            std::vector<float> origin, direction, Le, pdfPosition, pdfDirection, pdfSelect;
            std::vector<OrLightPoint> point;
    };

    // The caller's arrays, one entry per sample
    struct OrEmissionPdfs {
            float *pdfPosition, *pdfDirection;
            uint8_t *positionMeasure, *directionMeasure, *status;
    };

    // One light of the emission set (light-service.md "Emission set"): the handle sampleEmission returns, the kind and the kind's instance
    struct EmissionLight {
            OrLightHandle handle;
            const OrLightKindTable *kind;
            OrLightInstance *instance;
    };

    class CLightService {
        public:
            explicit CLightService(CShadingContext &owner) : owner_(owner) {}
            ~CLightService();
            CLightService(const CLightService &) = delete;
            CLightService &operator=(const CLightService &) = delete;

            // A reference batch from the current state: P and Ns are the state's P and N (VARIABLE_P and VARIABLE_N, set before any light runs), time is its shutter
            // fractions (0..1; 0 for a state that has none) and cosAngle is cos(angle) for every point. nullopt when the context has no shading state (or none that holds
            // attributes). P, Ns and time are the state's own arrays and stay valid until the shading call ends; cosAngle lives in the service and is overwritten by the
            // next referenceFromState().
            std::optional<OrLightRefBatch> referenceFromState(float angle);

            // `category` is illuminance's saveCat (0: every light, a positive value: the lights in that category, a negative one: those outside it); the one rule iterateLights
            // applies (libshader::lightMatchesCategory) filters the attributes' lights. It is an argument, not a property of the batch: the batch is the C struct of the ABI.
            EligibleLights eligibleLights(const OrLightRefBatch &ref, int category = 0);

            // One light per point: u one number per point; weights one per eligible light (or null: uniform over the sampleable lights); light and pdfSelect one per point
            void selectLight(const OrLightRefBatch &ref, const EligibleLights &, const float *u, const float *weights, OrLightHandle *light, float *pdfSelect);

            // One light at every point: u two numbers per point
            OrDirectAnswer sampleLight(const OrLightRefBatch &ref, const EligibleLights &, OrLightHandle light, const float *u);

            // Spec 042 (light ABI 1.1.0): one light at every point, along the directions the caller gives (wi, 3 floats per point): the kind's evalDirect, with the fields and the density
            // measure sampleLight gives. A kind with no evalDirect (a delta kind, a classic light) answers UNSUPPORTED, a bound light outside a shading call or scope UNAVAILABLE, a direction
            // that does not meet the light NO_SAMPLE. The answer has the per-entry annotations visibility() needs.
            OrDirectAnswer evalLight(const OrLightRefBatch &ref, const EligibleLights &, OrLightHandle light, const float *wi);

            // selectLight(u[3p + 2]) then sampleLight(u[3p], u[3p + 1]) per point
            OrDirectAnswer sampleDirect(const OrLightRefBatch &ref, const EligibleLights &, const float *u, const float *weights = nullptr);

            // The density sampleDirect would have drawn a given (light, point on it, wi) with; light, points and wi one per point. pdfSelect is the UNIFORM selection's
            // (1 / the number of sampleable lights, 0 for a light that is not one): a consumer that passed weights to sampleDirect computes its own from them.
            void pdfDirect(const OrLightRefBatch &ref, const EligibleLights &, const OrLightHandle *light, const OrLightPoint *points, const float *wi, float *pdf, uint8_t *measure,
                           float *pdfSelect);

            // Emission over the frame's lights (UNAVAILABLE with no LightFrame): u four numbers per sample, one time and one key per sample (the subpath roots)
            OrEmissionAnswer sampleEmission(int n, const float *u, const float *time, const uint64_t *keys);
            void pdfEmission(int n, const OrLightHandle *light, const OrLightPoint *points, const float *dir, OrEmissionPdfs *out);
            void evalEmission(int n, const OrLightHandle *light, const OrLightPoint *points, const float *dir, const float *time, const uint64_t *keys, float *Le, uint8_t *status);

            // Visibility (visibility.md): one result per ENTRY of `answer` (out has answer.status.size() elements), the entry's probe running from the reference point of the point it belongs to
            // (first[p], count[p]) to the entry's light point, or the world bound's exit along wi. `requested` says what the caller needs: `valid` is whether the result meets it. Phase 11 stub:
            // every result is approximate (transmittance 1, valid only against APPROXIMATE) until the probe is written
            void visibility(const OrLightRefBatch &ref, const OrDirectAnswer &answer, OrVisibilityQuality requested, OrVisibilityResult *out);

        private:
            OrDirectAnswer sampleLightImpl(const OrLightRefBatch &ref, const EligibleLights &, OrLightHandle light, const float *u);
            OrDirectAnswer sampleDirectImpl(const OrLightRefBatch &ref, const EligibleLights &, const float *u, const float *weights);
            // "No state" (light-service.md): no shading state, or one whose attributes are null (shade() restores that on every exit)
            bool noState() const;
            CShadingContext &owner_;
            std::vector<float> refCos_;  // the cone cosines of the last referenceFromState()
            std::vector<float> refTime_; // the shutter-open fractions it hands out for a state that has none
            // the classic kind's instance of each attributes light this service has listed (made on first use, destroyed with the service)
            std::map<const CShaderInstance *, OrLightInstance *> classicWrappers_, boundWrappers_;
            OrLightInstance *classicWrapper(CShaderInstance *light);
            OrLightInstance *boundWrapper(CShaderInstance *light);
            std::vector<EmissionLight> emissionLights(const LightFrame *frame);
            bool emissionOf(const LightFrame *frame, const OrLightHandle &h, const OrLightKindTable **kind, OrLightInstance **instance);
            OrLightHost *hostOf(); // the calling thread's shading context, as the host the built-in kinds cast back (lightAbi.h)
            OrDirectAnswer classicAnswer(const OrLightRefBatch &ref, const EligibleLight &light);
    };

} // namespace openrender::shading

#endif
