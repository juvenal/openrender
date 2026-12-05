/*
 * Spec 034, Phase 5 (T075 to T078): what the Bxdf network tests share. A tree consumer that records, for every shading point of every batch, the point's
 * (u, v) and the flattened lobes of its tree; one function that renders a complete frame in-process with that consumer installed as the process default
 * (the Bxdf path of spec 035 builds trees only when a consumer is installed) and the network-run observer counting the nodes.
 *
 * The scenes are a unit `Patch "bilinear"` at z = 2 under an orthographic camera, so a point's s and t are its u and v, and the closed forms of the
 * pattern nodes (nw_s: f = s, nw_color: c = (s, t, 0.25), ...) are functions of the (u, v) the consumer reports.
 */
#ifndef TESTS_NETWORKS_BXDF_NET_SUPPORT_H
#define TESTS_NETWORKS_BXDF_NET_SUPPORT_H

#include <algorithm>
#include <functional>
#include <map>
#include <mutex>
#include <string>
#include <vector>

#include "closureConsumer.h"
#include "closures/bxdf_tree_support.h"
#include "nw_support.h"
#include "shaderGroup.h"
#include "shading.h"

namespace nwb {

    using bxtree::F3;
    using bxtree::Lobe;

    struct SPointTree {
            float u, v;
            std::vector<Lobe> lobes;
            bool empty;
    };

    class CTreeConsumer : public openrender::shading::IClosureConsumer {
        public:
            void consume(CShadingContext &, const openrender::shading::ClosureBatch &batch) override {
                std::lock_guard<std::mutex> lock(mutex_);
                ++batches_;
                events_.push_back("consume");
                for (int i = 0; i < batch.numPoints; ++i) {
                    SPointTree p;
                    p.u = batch.u[i];
                    p.v = batch.v[i];
                    p.empty = batch.trees[i] == nullptr;
                    if (!p.empty)
                        p.lobes = bxtree::lobesOfTree(batch.trees[i], arena_);
                    points_.push_back(std::move(p));
                }
            }
            void note(const std::string &event) {
                std::lock_guard<std::mutex> lock(mutex_);
                events_.push_back(event);
            }
            std::vector<SPointTree> points() const {
                std::lock_guard<std::mutex> lock(mutex_);
                std::vector<SPointTree> p = points_;
                std::sort(p.begin(), p.end(), [](const SPointTree &a, const SPointTree &b) { return a.u != b.u ? a.u < b.u : a.v < b.v; });
                return p;
            }
            long batches() const { return batches_; }
            std::vector<std::string> events() const {
                std::lock_guard<std::mutex> lock(mutex_);
                return events_;
            }

        private:
            mutable std::mutex mutex_;
            bxtree::Arena arena_; // the flattened lobes are copied out; the arena only backs closureFlatten's scratch
            std::vector<SPointTree> points_;
            std::vector<std::string> events_;
            long batches_ = 0;
    };

    inline CTreeConsumer *&activeConsumer() {
        static CTreeConsumer *c = nullptr;
        return c;
    }
    inline std::mutex &nodeLock() {
        static std::mutex m;
        return m;
    }
    inline std::map<std::string, int> &nodeRuns() {
        static std::map<std::string, int> m;
        return m;
    }
    inline void observeNode(const CShaderInstance *layer, int) {
        std::string name = const_cast<CShaderInstance *>(layer)->getName();
        {
            std::lock_guard<std::mutex> lock(nodeLock());
            ++nodeRuns()[name];
        }
        if (activeConsumer() != nullptr)
            activeConsumer()->note("node:" + name);
    }

    struct SResult {
            std::vector<SPointTree> points;
            std::map<std::string, int> runs; // layer shader name -> runs
            std::vector<std::string> events;
            long batches = 0;
            std::vector<nwt::Diag> diag;
            int warningsWith(const std::string &text) const {
                int n = 0;
                for (const nwt::Diag &d : diag)
                    n += (d.severity == RIE_WARNING && d.message.find(text) != std::string::npos) ? 1 : 0;
                return n;
            }
            int errors() const {
                int n = 0;
                for (const nwt::Diag &d : diag)
                    n += d.severity >= RIE_ERROR ? 1 : 0;
                return n;
            }
    };

    // `world` is the statements between WorldBegin and WorldEnd (the colour, the nodes, the Bxdf, the patch); `beforeWorld` follows the camera. With
    // `withConsumer` false no consumer is installed (IR-026) and the observer is still on
    inline SResult render(const std::string &hider, const std::string &format, const std::string &world, int threads = 1, bool withConsumer = true, const std::string &beforeWorld = "") {
        CTreeConsumer consumer;
        activeConsumer() = &consumer;
        {
            std::lock_guard<std::mutex> lock(nodeLock());
            nodeRuns().clear();
        }
        if (withConsumer)
            CShadingContext::setDefaultClosureConsumer(&consumer);
        openrender::shading::setNetworkRunObserver(observeNode);
        nwt::renderFrame(nwt::frameText(hider, "bxdf-net.tif", world, format, beforeWorld), threads);
        openrender::shading::setNetworkRunObserver(nullptr);
        CShadingContext::setDefaultClosureConsumer(nullptr);
        activeConsumer() = nullptr;
        SResult r;
        r.points = consumer.points();
        {
            std::lock_guard<std::mutex> lock(nodeLock());
            r.runs = nodeRuns();
        }
        r.events = consumer.events();
        r.batches = consumer.batches();
        r.diag = nwt::diags();
        return r;
    }

    inline std::string patch() {
        return "  Patch \"bilinear\" \"P\" [0 0 2  1 0 2  0 1 2  1 1 2]\n";
    }
    // The world of a Bxdf test: the colour (Cs = 0.8, 0.2, 0.1), `statements`, then the patch
    inline std::string scene(const std::string &statements) {
        return "  Color 0.8 0.2 0.1\n" + statements + patch();
    }

    // A comparison of one lobe: the id, the weight and the block's floats after the normal (the normal is the faceforwarded shading normal of the point)
    inline bool lobeIs(const Lobe &got, int32_t id, F3 weight, const std::vector<float> &after, float tolerance = 2e-5f) {
        if (got.id != id || got.block.size() != after.size() + 3)
            return false;
        for (int k = 0; k < 3; ++k)
            if (std::fabs(got.weight[(size_t)k] - weight[(size_t)k]) > tolerance)
                return false;
        for (size_t i = 0; i < after.size(); ++i)
            if (std::fabs(got.block[3 + i] - after[i]) > tolerance)
                return false;
        return true;
    }

    // A hash of the (u, v) and the bits of every lobe, in the order of the sorted points: equal hashes mean equal trees bit for bit
    inline uint64_t hashOfPoints(const std::vector<SPointTree> &points) {
        uint64_t h = 1469598103934665603ull;
        auto mix = [&h](const void *p, size_t n) {
            const unsigned char *b = static_cast<const unsigned char *>(p);
            for (size_t i = 0; i < n; ++i) {
                h ^= b[i];
                h *= 1099511628211ull;
            }
        };
        for (const SPointTree &p : points) {
            mix(&p.u, sizeof(p.u));
            mix(&p.v, sizeof(p.v));
            for (const Lobe &l : p.lobes) {
                mix(&l.id, sizeof(l.id));
                mix(l.weight.data(), sizeof(float) * 3);
                if (!l.block.empty())
                    mix(l.block.data(), sizeof(float) * l.block.size());
            }
        }
        return h;
    }

} // namespace nwb

#endif
