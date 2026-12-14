/**
 * Project: openRender
 *
 * File: adapter/batchSource.cpp
 *
 * Description:
 *   The batch source (spec 052, tasks T104). See batchSource.h.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */

#include "adapter/batchSource.h"

#include <cstring>

#include "common/rendererc.h"

namespace openrender::rsls::detail {

    namespace {

        // One field of the caller's batch: refused when it names a stride and no data, or a stride shorter than the field's width (the vectors
        // of two points would overlap, and the last one would end before the array the caller promised does)
        bool checkField(const char *name, const OrRslsField &in, uint32_t width, bool required, SFieldView &out, std::string &why) {
            out = SFieldView();
            if (in.data == nullptr) {
                if (required) {
                    why = std::string("OrRslsBatch.") + name + " is required but has no data";
                    return false;
                }
                if (in.stride != 0) {
                    why = std::string("OrRslsBatch.") + name + " has a stride of " + std::to_string(in.stride) + " but no data";
                    return false;
                }
                return true;
            }
            if (in.stride != 0 && in.stride < width) {
                why = std::string("OrRslsBatch.") + name + " has a stride of " + std::to_string(in.stride) + ", shorter than the field's width of " + std::to_string(width);
                return false;
            }
            out.data = static_cast<const float *>(in.data);
            out.stride = in.stride;
            return true;
        }

        void copy3(float *dst, const SFieldView &f, uint32_t point, float fill) {
            if (!f.present()) {
                dst[0] = dst[1] = dst[2] = fill;
                return;
            }
            std::memcpy(dst, f.at(point), 3 * sizeof(float));
        }

    } // namespace

    bool validateBatch(const OrRslsBatch &b, uint32_t maxGridSize, SBatchView &view, std::string &why) {
        view = SBatchView();
        if (b.shape != OR_RSLS_SHAPE_GRID && b.shape != OR_RSLS_SHAPE_POINTS) {
            why = "OrRslsBatch.shape is " + std::to_string((int)b.shape) + ": it must be OR_RSLS_SHAPE_GRID or OR_RSLS_SHAPE_POINTS";
            return false;
        }
        view.grid = b.shape == OR_RSLS_SHAPE_GRID;
        // the size comes first: nothing below is looked at for a batch that cannot be run
        if (b.numPoints == 0) {
            why = "OrRslsBatch.numPoints is 0: a batch has at least one point";
            return false;
        }
        if (b.numPoints > maxGridSize) {
            why = "OrRslsBatch.numPoints " + std::to_string(b.numPoints) + " is more than the session's maxGridSize " + std::to_string(maxGridSize) +
                  ": a batch is never split, run it in pieces";
            return false;
        }
        if (view.grid) {
            if (b.gridU == 0 || b.gridV == 0 || (uint64_t)b.gridU * (uint64_t)b.gridV != (uint64_t)b.numPoints) {
                why = "OrRslsBatch.gridU * gridV (" + std::to_string(b.gridU) + " * " + std::to_string(b.gridV) + ") must equal numPoints " + std::to_string(b.numPoints);
                return false;
            }
            view.gridU = b.gridU;
            view.gridV = b.gridV;
        }
        else {
            view.gridU = b.numPoints;
            view.gridV = 1;
        }
        view.numPoints = b.numPoints;
        if (!checkField("P", b.P, 3, true, view.P, why) || !checkField("N", b.N, 3, false, view.N, why) || !checkField("Ng", b.Ng, 3, false, view.Ng, why) ||
            !checkField("I", b.I, 3, false, view.I, why) || !checkField("u", b.u, 1, false, view.u, why) || !checkField("v", b.v, 1, false, view.v, why) ||
            !checkField("du", b.du, 1, false, view.du, why) || !checkField("dv", b.dv, 1, false, view.dv, why) || !checkField("s", b.s, 1, false, view.s, why) ||
            !checkField("t", b.t, 1, false, view.t, why) || !checkField("dPdu", b.dPdu, 3, false, view.dPdu, why) || !checkField("dPdv", b.dPdv, 3, false, view.dPdv, why) ||
            !checkField("time", b.time, 1, false, view.time, why) || !checkField("dPdtime", b.dPdtime, 3, false, view.dPdtime, why) ||
            !checkField("Cs", b.Cs, 3, false, view.Cs, why) || !checkField("Os", b.Os, 3, false, view.Os, why))
            return false;
        // the sample keys are 64-bit: the same descriptor rules, in uint64_t elements
        if (b.sampleKey.data == nullptr) {
            if (b.sampleKey.stride != 0) {
                why = "OrRslsBatch.sampleKey has a stride of " + std::to_string(b.sampleKey.stride) + " but no data";
                return false;
            }
        }
        else {
            view.keys = static_cast<const uint64_t *>(b.sampleKey.data);
            view.keyStride = b.sampleKey.stride; // 0: one key for every point; any other value is at least the width, 1
        }
        view.seed = b.seed;
        view.batchId = b.batchId;
        return true;
    }

    CBatchSource::CBatchSource(const CAttributes *attributes, const SBatchView &batch) : attrs_(attributes), batch_(batch) {
        if (batch.I.present())
            provided_ |= PARAMETER_I;
        if (batch.du.present())
            provided_ |= PARAMETER_DU;
        if (batch.dv.present())
            provided_ |= PARAMETER_DV;
    }

    unsigned int CBatchSource::requestedParameters() const {
        return PARAMETER_P | PARAMETER_N | PARAMETER_NG | PARAMETER_DPDU | PARAMETER_DPDV;
    }

    float CBatchSource::resolvedU(uint32_t i) const {
        if (batch_.u.present())
            return *batch_.u.at(i);
        return batch_.grid && batch_.gridU > 1 ? (float)(i % batch_.gridU) / (float)(batch_.gridU - 1) : 0.0f;
    }

    float CBatchSource::resolvedV(uint32_t i) const {
        if (batch_.v.present())
            return *batch_.v.at(i);
        return batch_.grid && batch_.gridV > 1 ? (float)(i / batch_.gridU) / (float)(batch_.gridV - 1) : 0.0f;
    }

    // The engine's presence protocol (shading.cpp's complete(), patches.cpp's sample()): what this source supplies is written and its bit is
    // cleared from `parameters`; what it does not is left for the engine to fill.
    void CBatchSource::sample(int start, int count, float **varying, float ***, unsigned int &parameters) const {
        const SBatchView &b = batch_;
        for (int k = start; k < start + count; ++k) {
            const uint32_t i = (uint32_t)k;
            float p[3];
            std::memcpy(p, b.P.at(i), sizeof(p));
            std::memcpy(varying[VARIABLE_P] + 3 * k, p, sizeof(p));
            std::memcpy(varying[VARIABLE_PS] + 3 * k, p, sizeof(p));
            float ng[3] = {0, 0, 0}, n[3] = {0, 0, 0};
            if (b.Ng.present())
                std::memcpy(ng, b.Ng.at(i), sizeof(ng));
            if (b.N.present()) {
                std::memcpy(n, b.N.at(i), sizeof(n));
                if (!b.Ng.present())
                    std::memcpy(ng, n, sizeof(ng)); // only N: Ng = N
            }
            else
                std::memcpy(n, ng, sizeof(n));
            std::memcpy(varying[VARIABLE_NG] + 3 * k, ng, sizeof(ng));
            std::memcpy(varying[VARIABLE_N] + 3 * k, n, sizeof(n));
            copy3(varying[VARIABLE_DPDU] + 3 * k, b.dPdu, i, 0.0f);
            copy3(varying[VARIABLE_DPDV] + 3 * k, b.dPdv, i, 0.0f);
            copy3(varying[VARIABLE_DPDTIME] + 3 * k, b.dPdtime, i, 0.0f);
            if (b.s.present())
                varying[VARIABLE_S][k] = *b.s.at(i);
            if (b.t.present())
                varying[VARIABLE_T][k] = *b.t.at(i);
            if (b.Cs.present())
                std::memcpy(varying[VARIABLE_CS] + 3 * k, b.Cs.at(i), 3 * sizeof(float));
            if (b.Os.present())
                std::memcpy(varying[VARIABLE_OS] + 3 * k, b.Os.at(i), 3 * sizeof(float));
        }
        parameters &= ~(PARAMETER_P | PARAMETER_DPDU | PARAMETER_DPDV | PARAMETER_DPDTIME);
        if (b.N.present())
            parameters &= ~PARAMETER_N; // N and Ng, both bits
        else if (b.Ng.present())
            parameters &= ~PARAMETER_NG; // N stays set: the engine derives it from Ng
        if (b.s.present())
            parameters &= ~PARAMETER_S;
        if (b.t.present())
            parameters &= ~PARAMETER_T;
        if (b.Cs.present())
            parameters &= ~PARAMETER_CS;
        if (b.Os.present())
            parameters &= ~PARAMETER_OS;
    }

} // namespace openrender::rsls::detail
