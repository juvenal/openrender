/**
 * Project: openRender
 *
 * File: adapter/batchSource.h
 *
 * Description:
 *   The IPointSource over an OrRslsBatch (spec 052, tasks T104; data-model.md "Batch"; the presence protocol of validation.md section 20).
 *   validateBatch() checks the caller's batch before the engine sees any of it (counts, grid shape, every field's data and stride), so that
 *   no later code can read a byte the caller did not promise; CBatchSource then answers shade()'s sample() from the validated view and clears,
 *   from the `parameters` reference, the bits of what the batch supplies, as the engine's own primitives do. Internal.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */

#ifndef RSLSHADE_ADAPTER_BATCHSOURCE_H
#define RSLSHADE_ADAPTER_BATCHSOURCE_H

#include <cstdint>
#include <string>

#include "RSLShade.h"
#include "libshader/shading/pointSource.h"

namespace openrender::rsls::detail {

    // One per-point field of a validated batch: data null = absent; stride 0 = one value for every point, else at least the field's width
    struct SFieldView {
            const float *data = nullptr;
            uint32_t stride = 0;
            bool present() const { return data != nullptr; }
            const float *at(uint32_t point) const { return data + (size_t)point * stride; }
    };

    struct SBatchView {
            bool grid = true;
            uint32_t numPoints = 0, gridU = 0, gridV = 0;
            SFieldView P, N, Ng, I, u, v, du, dv, s, t, dPdu, dPdv, time, dPdtime, Cs, Os;
            const uint64_t *keys = nullptr; // sampleKey; null when the caller gave none
            uint32_t keyStride = 0;
            uint64_t seed = 0, batchId = 0;
    };

    // Checks a batch the caller gave (already copied by readStruct, so its members past the caller's structSize are zero). False with the
    // reason, naming the member, when it cannot be evaluated; nothing of the caller's arrays is read here, only the descriptors. `maxGridSize`
    // is the session's limit: a batch beyond it is refused, never chunked.
    bool validateBatch(const OrRslsBatch &batch, uint32_t maxGridSize, SBatchView &view, std::string &why);

    class CBatchSource final : public openrender::shading::IPointSource {
        public:
            CBatchSource(const CAttributes *attributes, const SBatchView &batch);
            const CAttributes *attributes() const override { return attrs_; }
            uint64_t stableId() const override { return 1; }
            const CSurface *surface() const override { return nullptr; }
            unsigned int requestedParameters() const override;
            unsigned int providedParameters() const override { return provided_; }
            void sample(int start, int count, float **varying, float ***locals, unsigned int &parameters) const override;
            void interpolate(int, float **, float ***) const override {}

            // What the producer writes before shade() (shaderGlobals.h): the parametric coordinates, the time, and the incident vector and the
            // steps when the batch gives them
            float resolvedU(uint32_t point) const;
            float resolvedV(uint32_t point) const;
            const SBatchView &batch() const { return batch_; }

        private:
            const CAttributes *attrs_;
            const SBatchView &batch_;
            unsigned int provided_ = 0;
    };

} // namespace openrender::rsls::detail

#endif
