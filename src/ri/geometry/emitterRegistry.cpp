/**
 * Project: openRender
 *
 * File: emitterRegistry.cpp
 *
 * Description:
 *   Spec 057 (area-light geometry): the recording half of the emitter registry (emitterRegistry.h). The sets, the
 *   registry that owns them, the installed registry and the test observer.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#include "emitterRegistry.h"

#include <algorithm>
#include <atomic>
#include <cassert>
#include <cmath>
#include <array>
#include <cstring>
#include <limits>
#include <unordered_map>
#include <utility>

#include "common/diagnostics.h"

namespace {

    std::atomic<const CEmitterRegistry *> installedRegistry{nullptr};
    std::atomic<EmitterRegistryObserver> installedObserver{nullptr};

    // What emitterRegistry() answers with none installed: no lights, the documented scene defaults
    const CEmitterRegistry &emptyRegistry() {
        static const CEmitterRegistry empty(16, EAreaLightMode::Full);
        return empty;
    }

} // namespace

CEmitterRegistry::CEmitterRegistry(int sceneSamples, EAreaLightMode sceneMode) : sceneSamples_(sceneSamples), sceneMode_(sceneMode) {}

CEmitterRegistry::~CEmitterRegistry() {
    // The registry attached every root it recorded (gotcha 17: REYES consumes objects by refcount, the raytracer frees the
    // hierarchy regardless): let them go here, before the core destroys the hierarchy
    for (const std::unique_ptr<CEmitterSet> &set : lights_)
        for (CObject *root : set->roots_)
            root->detach();
}

void CEmitterRegistry::declareLight(const CShaderGroupRefTarget *light, int samples, EAreaLightMode mode, const char *name) {
    assert(light != nullptr);
    if (light == nullptr || index_.find(light) != index_.end())
        return;
    index_[light] = static_cast<int>(lights_.size());
    lights_.push_back(std::make_unique<CEmitterSet>(light, samples, mode, name));
}

void CEmitterRegistry::record(CObject *root) {
    assert(root != nullptr && root->attributes != nullptr);
    const CShaderGroupRefTarget *light = root->attributes->areaLight;
    if (light == nullptr)
        return;
    auto it = index_.find(light);
    if (it == index_.end())
        return; // a light this frame's registry did not declare
    root->attach();
    lights_[it->second]->roots_.push_back(root);
}

namespace {

    // What the set's resolution collects
    class SetCollector : public CEmitterCollector {
        public:
            explicit SetCollector(const CEmitterSet &set) : set(set) {}

            void addLeaf(CSurface *surface, CAreaTable &&table, double area) override {
                surface->attach(); // until the frame ends: Reyes consumes a mesh's pieces by reference count
                leaves.push_back(CEmitterLeaf{surface, area, std::move(table), {}, surface->moving() != 0});
            }
            void unsupported(const CObject *) override { ++set.numUnsupported; }
            void csgLeaf() override { ++set.numCsgLeaves; }
            void trimmedAway(const CObject *) override { ++set.numFullyTrimmed; }

            const CEmitterSet &set;
            std::vector<CEmitterLeaf> leaves;
    };

} // namespace

CEmitterSet::~CEmitterSet() {
    for (CEmitterLeaf &leaf : leaves_)
        leaf.surface->detach();
}

void CEmitterSet::resolve(IRayContext &context) const {
    std::call_once(resolved_, [&] {
        SetCollector collector(*this);
        for (CObject *root : roots_)
            root->collectEmitters(context, collector);
        leaves_ = std::move(collector.leaves);

        double total = 0.0;
        for (const CEmitterLeaf &leaf : leaves_)
            total += leaf.area;
        totalArea_ = total;
        cdf_.clear();
        if (total > 0.0) {
            double sum = 0.0;
            cdf_.reserve(leaves_.size());
            for (const CEmitterLeaf &leaf : leaves_) {
                sum += leaf.area;
                cdf_.push_back(sum / total);
            }
            cdf_.back() = 1.0;
        }

        buildHitHierarchy();

        const char *name = name_.empty() ? "(unnamed)" : name_.c_str();
        if (numUnsupported > 0)
            warning(CODE_BADTOKEN, "area light \"%s\": %d primitive(s) cannot emit (points, curves, implicit surfaces and shader operands stay ordinary geometry)\n", name, numUnsupported);
        if (numCsgLeaves > 0)
            warning(CODE_BADTOKEN, "area light \"%s\": %d CSG leaf(ves) emit from the whole leaf, without their solid's region\n", name, numCsgLeaves);
        if (numFullyTrimmed > 0)
            warning(CODE_BADTOKEN, "area light \"%s\": %d trimmed surface(s) have nothing left after the trim and emit nothing\n", name, numFullyTrimmed);
        if (!(totalArea_ > 0.0))
            warning(CODE_BADTOKEN, "area light \"%s\" has no emitting geometry\n", name);
    });
}

namespace {

    // Cells per side of the tessellation an analytic quadric's faces come from (the true surface is found from it by refinement)
    constexpr int kHitTessellationK = 24;

    inline const std::vector<CAreaFace> &facesOf(const CEmitterLeaf &leaf) {
        return leaf.table.map >= EAreaMap::Sphere ? leaf.hitFaces : leaf.table.faces;
    }

    // Moller-Trumbore in double against one face; no culling. Writes t and the barycentric weights (w0, w1, w2) of the corners.
    bool rayFace(const double o[3], const double d[3], const CAreaFace &f, double &t, double &w0, double &w1, double &w2) {
        double e1[3], e2[3], p[3], s[3], q[3];
        for (int k = 0; k < 3; ++k) {
            e1[k] = f.P[1][k] - f.P[0][k];
            e2[k] = f.P[2][k] - f.P[0][k];
        }
        p[0] = d[1] * e2[2] - d[2] * e2[1];
        p[1] = d[2] * e2[0] - d[0] * e2[2];
        p[2] = d[0] * e2[1] - d[1] * e2[0];
        const double det = e1[0] * p[0] + e1[1] * p[1] + e1[2] * p[2];
        if (!(std::fabs(det) > 1e-30))
            return false;
        const double inv = 1.0 / det;
        for (int k = 0; k < 3; ++k)
            s[k] = o[k] - f.P[0][k];
        const double b1 = (s[0] * p[0] + s[1] * p[1] + s[2] * p[2]) * inv;
        if (b1 < -1e-9 || b1 > 1.0 + 1e-9)
            return false;
        q[0] = s[1] * e1[2] - s[2] * e1[1];
        q[1] = s[2] * e1[0] - s[0] * e1[2];
        q[2] = s[0] * e1[1] - s[1] * e1[0];
        const double b2 = (d[0] * q[0] + d[1] * q[1] + d[2] * q[2]) * inv;
        if (b2 < -1e-9 || b1 + b2 > 1.0 + 1e-9)
            return false;
        t = (e2[0] * q[0] + e2[1] * q[1] + e2[2] * q[2]) * inv;
        w0 = 1.0 - b1 - b2;
        w1 = b1;
        w2 = b2;
        return true;
    }

    // Solves S(u, v) = o + t d for (u, v, t) by Newton's method from the facet's hit, S the true surface of `surface` (finite differences of samplePoint)
    bool refineOnSurface(const CSurface &surface, const double o[3], const double d[3], double &u, double &v, double &t, float time = 0.0f) {
        auto S = [&](double uu, double vv, double P[3]) {
            float Pf[3], Nf[3];
            surface.samplePoint((float)uu, (float)vv, Pf, Nf, time);
            for (int k = 0; k < 3; ++k)
                P[k] = Pf[k];
        };
        double x[3] = {u, v, t};
        const double h = 1e-3;
        for (int it = 0; it < 12; ++it) {
            double P[3], Pu0[3], Pu1[3], Pv0[3], Pv1[3];
            S(x[0], x[1], P);
            const double ua = std::max(0.0, x[0] - h), ub = std::min(1.0, x[0] + h), va = std::max(0.0, x[1] - h), vb = std::min(1.0, x[1] + h);
            S(ua, x[1], Pu0);
            S(ub, x[1], Pu1);
            S(x[0], va, Pv0);
            S(x[0], vb, Pv1);
            double F[3], J[3][3];
            for (int k = 0; k < 3; ++k) {
                F[k] = P[k] - (o[k] + x[2] * d[k]);
                J[k][0] = (Pu1[k] - Pu0[k]) / (ub - ua);
                J[k][1] = (Pv1[k] - Pv0[k]) / (vb - va);
                J[k][2] = -d[k];
            }
            const double det = J[0][0] * (J[1][1] * J[2][2] - J[1][2] * J[2][1]) - J[0][1] * (J[1][0] * J[2][2] - J[1][2] * J[2][0]) + J[0][2] * (J[1][0] * J[2][1] - J[1][1] * J[2][0]);
            if (!(std::fabs(det) > 1e-18))
                return false;
            double dx[3];
            for (int c = 0; c < 3; ++c) {
                double M[3][3];
                for (int r = 0; r < 3; ++r)
                    for (int k = 0; k < 3; ++k)
                        M[r][k] = (k == c) ? -F[r] : J[r][k];
                dx[c] = (M[0][0] * (M[1][1] * M[2][2] - M[1][2] * M[2][1]) - M[0][1] * (M[1][0] * M[2][2] - M[1][2] * M[2][0]) + M[0][2] * (M[1][0] * M[2][1] - M[1][1] * M[2][0])) / det;
            }
            for (int k = 0; k < 3; ++k)
                x[k] += dx[k];
            if (!(std::fabs(dx[0]) < 1e5 && std::isfinite(x[0]) && std::isfinite(x[1]) && std::isfinite(x[2])))
                return false;
            if (std::fabs(dx[0]) < 1e-9 && std::fabs(dx[1]) < 1e-9 && std::fabs(dx[2]) < 1e-7 * (1.0 + std::fabs(x[2])))
                break;
        }
        if (x[0] < -1e-3 || x[0] > 1.0 + 1e-3 || x[1] < -1e-3 || x[1] > 1.0 + 1e-3)
            return false;
        u = std::min(1.0, std::max(0.0, x[0]));
        v = std::min(1.0, std::max(0.0, x[1]));
        t = x[2];
        return true;
    }

} // namespace

void CEmitterSet::buildHitHierarchy() const {
    hitFaces_.clear();
    hitNodes_.clear();
    movingLeaves_.clear();
    for (int i = 0; i < (int)leaves_.size(); ++i) {
        CEmitterLeaf &leaf = leaves_[(size_t)i];
        if (leaf.table.map >= EAreaMap::Sphere && leaf.surface != nullptr && leaf.table.area > 0.0)
            leaf.hitFaces = makeTessellatedTable(leaf.surface, kHitTessellationK).faces;
        if (leaf.moving) {
            movingLeaves_.push_back(i); // its faces are the shutter-open ones: intersect() moves their corners to the ray's time
            continue;
        }
        const std::vector<CAreaFace> &faces = facesOf(leaf);
        for (int j = 0; j < (int)faces.size(); ++j)
            if (faces[(size_t)j].area > 0.0)
                hitFaces_.push_back({i, j});
    }
    if (!hitFaces_.empty())
        buildHitNode(0, (int)hitFaces_.size());
}

int CEmitterSet::buildHitNode(int first, int count) const {
    const int index = (int)hitNodes_.size();
    hitNodes_.push_back(HitNode());
    HitNode node;
    for (int k = 0; k < 3; ++k) {
        node.lo[k] = std::numeric_limits<double>::max();
        node.hi[k] = -std::numeric_limits<double>::max();
    }
    double clo[3] = {node.lo[0], node.lo[1], node.lo[2]}, chi[3] = {node.hi[0], node.hi[1], node.hi[2]};
    for (int i = first; i < first + count; ++i) {
        const CAreaFace &f = facesOf(leaves_[(size_t)hitFaces_[(size_t)i].leaf])[(size_t)hitFaces_[(size_t)i].face];
        for (int c = 0; c < 3; ++c) {
            for (int k = 0; k < 3; ++k) {
                node.lo[k] = std::min(node.lo[k], f.P[c][k]);
                node.hi[k] = std::max(node.hi[k], f.P[c][k]);
            }
        }
        for (int k = 0; k < 3; ++k) {
            const double cen = (f.P[0][k] + f.P[1][k] + f.P[2][k]) / 3.0;
            clo[k] = std::min(clo[k], cen);
            chi[k] = std::max(chi[k], cen);
        }
    }
    node.left = node.right = -1;
    node.first = first;
    node.count = count;
    if (count > 4) {
        int axis = 0;
        for (int k = 1; k < 3; ++k)
            if (chi[k] - clo[k] > chi[axis] - clo[axis])
                axis = k;
        auto centroid = [&](const HitFace &hf) {
            const CAreaFace &f = facesOf(leaves_[(size_t)hf.leaf])[(size_t)hf.face];
            return f.P[0][axis] + f.P[1][axis] + f.P[2][axis];
        };
        const int mid = count / 2;
        std::nth_element(hitFaces_.begin() + first, hitFaces_.begin() + first + mid, hitFaces_.begin() + first + count,
                         [&](const HitFace &a, const HitFace &b) { return centroid(a) < centroid(b); });
        const int left = buildHitNode(first, mid);
        const int right = buildHitNode(first + mid, count - mid);
        node.left = left;
        node.right = right;
        node.count = 0;
    }
    hitNodes_[(size_t)index] = node;
    return index;
}

namespace {

    // The nearest hit of the ray with one leaf that moves, at shutter fraction `time`: the leaf's faces (the table's own, or the tessellation of an analytic quadric) with their
    // corners moved to `time` by the leaf's own sample(), the same function sample() places its point with. A corner is evaluated once per call, however many faces share it.
    // Where the static path refines a hit on the true surface, so does this, with the surface evaluated at `time`.
    bool intersectMovingLeaf(const CEmitterLeaf &leaf, const double o[3], const double d[3], float time, double &bestT, CAreaHit &best) {
        const std::vector<CAreaFace> &faces = facesOf(leaf);
        if (leaf.surface == nullptr || faces.empty())
            return false;
        std::unordered_map<uint64_t, std::array<double, 3>> corners; // keyed by the corner's (u, v) float bits
        auto cornerAt = [&](double u, double v, double P[3]) {
            const float uf = (float)u, vf = (float)v;
            uint32_t ub, vb;
            std::memcpy(&ub, &uf, 4);
            std::memcpy(&vb, &vf, 4);
            const uint64_t key = ((uint64_t)ub << 32) | vb;
            auto it = corners.find(key);
            if (it == corners.end()) {
                float Pf[3], Nf[3];
                leaf.surface->samplePoint(uf, vf, Pf, Nf, time);
                it = corners.emplace(key, std::array<double, 3>{Pf[0], Pf[1], Pf[2]}).first;
            }
            for (int k = 0; k < 3; ++k)
                P[k] = it->second[(size_t)k];
        };
        bool found = false;
        for (const CAreaFace &f : faces) {
            if (!(f.area > 0.0))
                continue;
            CAreaFace ft = f;
            const double wc[3][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
            for (int c = 0; c < 3; ++c) {
                double cu, cv;
                leaf.table.faceUV(f, wc[c][0], wc[c][1], wc[c][2], cu, cv);
                cornerAt(cu, cv, ft.P[c]);
            }
            double e1[3], e2[3], nrm[3];
            for (int k = 0; k < 3; ++k) {
                e1[k] = ft.P[1][k] - ft.P[0][k];
                e2[k] = ft.P[2][k] - ft.P[0][k];
            }
            nrm[0] = e1[1] * e2[2] - e1[2] * e2[1];
            nrm[1] = e1[2] * e2[0] - e1[0] * e2[2];
            nrm[2] = e1[0] * e2[1] - e1[1] * e2[0];
            const double len = std::sqrt(nrm[0] * nrm[0] + nrm[1] * nrm[1] + nrm[2] * nrm[2]);
            if (!(len > 0.0))
                continue;
            const double sign = (nrm[0] * f.normal[0] + nrm[1] * f.normal[1] + nrm[2] * f.normal[2]) < 0.0 ? -1.0 : 1.0;
            for (int k = 0; k < 3; ++k)
                ft.normal[k] = sign * nrm[k] / len;
            double t, w0, w1, w2;
            if (!rayFace(o, d, ft, t, w0, w1, w2) || !(t > 0.0))
                continue;
            double u, v;
            leaf.table.faceUV(f, w0, w1, w2, u, v);
            double P[3], Ng[3] = {ft.normal[0], ft.normal[1], ft.normal[2]};
            for (int k = 0; k < 3; ++k)
                P[k] = w0 * ft.P[0][k] + w1 * ft.P[1][k] + w2 * ft.P[2][k];
            if (leaf.table.surface != nullptr) {
                double ru = u, rv = v, rt = t;
                if (refineOnSurface(*leaf.table.surface, o, d, ru, rv, rt, time) && rt > 0.0) {
                    float Pf[3], Nf[3];
                    leaf.table.surface->samplePoint((float)ru, (float)rv, Pf, Nf, time);
                    const double nl = std::sqrt((double)Nf[0] * Nf[0] + (double)Nf[1] * Nf[1] + (double)Nf[2] * Nf[2]);
                    if (nl > 0.0) {
                        for (int k = 0; k < 3; ++k) {
                            P[k] = Pf[k];
                            Ng[k] = Nf[k] / nl;
                        }
                        u = ru;
                        v = rv;
                        t = rt;
                    }
                }
                if (leaf.table.surface->hasTrim() && !leaf.table.surface->trimAccepts((float)u, (float)v))
                    continue;
            }
            if (!(t < bestT))
                continue;
            bestT = t;
            found = true;
            best.leaf = leaf.surface;
            best.u = (float)u;
            best.v = (float)v;
            best.t = (float)t;
            for (int k = 0; k < 3; ++k) {
                best.P[k] = (float)P[k];
                best.Ng[k] = (float)Ng[k];
            }
        }
        return found;
    }

} // namespace

bool CEmitterSet::intersect(const float origin[3], const float dir[3], float time, CAreaHit &out) const {
    if ((hitNodes_.empty() && movingLeaves_.empty()) || !std::isfinite(origin[0]) || !std::isfinite(origin[1]) || !std::isfinite(origin[2]) || !std::isfinite(dir[0]) || !std::isfinite(dir[1]) || !std::isfinite(dir[2]))
        return false;
    const double o[3] = {origin[0], origin[1], origin[2]}, d[3] = {dir[0], dir[1], dir[2]};
    double invd[3];
    for (int k = 0; k < 3; ++k)
        invd[k] = d[k] != 0.0 ? 1.0 / d[k] : std::numeric_limits<double>::infinity();
    double bestT = std::numeric_limits<double>::max();
    CAreaHit best;
    bool found = false;
    int stack[64], top = 0;
    if (!hitNodes_.empty())
        stack[top++] = 0;
    while (top > 0) {
        const HitNode &n = hitNodes_[(size_t)stack[--top]];
        // the slab test against the nearest hit so far
        double t0 = 0.0, t1 = bestT;
        bool inside = true;
        for (int k = 0; k < 3 && inside; ++k) {
            if (d[k] == 0.0) {
                inside = o[k] >= n.lo[k] - 1e-9 && o[k] <= n.hi[k] + 1e-9;
                continue;
            }
            double a = (n.lo[k] - 1e-9 - o[k]) * invd[k], b = (n.hi[k] + 1e-9 - o[k]) * invd[k];
            if (a > b)
                std::swap(a, b);
            t0 = std::max(t0, a);
            t1 = std::min(t1, b);
            inside = t0 <= t1;
        }
        if (!inside)
            continue;
        if (n.left >= 0) {
            if (top + 2 <= 64) {
                stack[top++] = n.right;
                stack[top++] = n.left;
            }
            continue;
        }
        for (int i = n.first; i < n.first + n.count; ++i) {
            const HitFace &hf = hitFaces_[(size_t)i];
            const CEmitterLeaf &leaf = leaves_[(size_t)hf.leaf];
            const CAreaFace &f = facesOf(leaf)[(size_t)hf.face];
            double t, w0, w1, w2;
            if (!rayFace(o, d, f, t, w0, w1, w2) || !(t > 0.0))
                continue;
            double u, v;
            leaf.table.faceUV(f, w0, w1, w2, u, v);
            double P[3], Ng[3] = {f.normal[0], f.normal[1], f.normal[2]};
            for (int k = 0; k < 3; ++k)
                P[k] = w0 * f.P[0][k] + w1 * f.P[1][k] + w2 * f.P[2][k];
            // the table's point is the true surface's where sample() takes it from there: so is the hit's
            if (leaf.table.surface != nullptr) {
                double ru = u, rv = v, rt = t;
                if (refineOnSurface(*leaf.table.surface, o, d, ru, rv, rt) && rt > 0.0) {
                    float Pf[3], Nf[3];
                    leaf.table.surface->samplePoint((float)ru, (float)rv, Pf, Nf);
                    const double len = std::sqrt((double)Nf[0] * Nf[0] + (double)Nf[1] * Nf[1] + (double)Nf[2] * Nf[2]);
                    if (len > 0.0) {
                        for (int k = 0; k < 3; ++k) {
                            P[k] = Pf[k];
                            Ng[k] = Nf[k] / len;
                        }
                        u = ru;
                        v = rv;
                        t = rt;
                    }
                }
                if (leaf.table.surface->hasTrim() && !leaf.table.surface->trimAccepts((float)u, (float)v))
                    continue;
            }
            if (!(t < bestT))
                continue;
            bestT = t;
            found = true;
            best.leaf = leaf.surface;
            best.u = (float)u;
            best.v = (float)v;
            best.t = (float)t;
            for (int k = 0; k < 3; ++k) {
                best.P[k] = (float)P[k];
                best.Ng[k] = (float)Ng[k];
            }
        }
    }
    for (int index : movingLeaves_)
        if (intersectMovingLeaf(leaves_[(size_t)index], o, d, time, bestT, best))
            found = true;
    if (found)
        out = best;
    return found;
}

void CEmitterSet::sample(double u1, double u2, CAreaSample &out) const {
    out = CAreaSample();
    if (!(totalArea_ > 0.0) || cdf_.empty())
        return;
    double r;
    const CEmitterLeaf &leaf = leaves_[areaPickBin(cdf_, u1, r)];
    if (!leaf.table.draw(r, u2, out)) {
        out = CAreaSample();
        return;
    }
    out.leaf = leaf.surface;
    out.pdfA = static_cast<float>(1.0 / totalArea_);
}

const CEmitterSet *CEmitterRegistry::find(const CShaderGroupRefTarget *light) const {
    auto it = index_.find(light);
    return it == index_.end() ? nullptr : lights_[it->second].get();
}

const CEmitterSet *CEmitterRegistry::lightAt(int index) const {
    if (index < 0 || index >= static_cast<int>(lights_.size()))
        return nullptr;
    return lights_[index].get();
}

int CEmitterRegistry::numLights() const {
    return static_cast<int>(lights_.size());
}

void installEmitterRegistry(const CEmitterRegistry *registry) {
    installedRegistry.store(registry, std::memory_order_release);
}

const CEmitterRegistry &emitterRegistry() {
    const CEmitterRegistry *registry = installedRegistry.load(std::memory_order_acquire);
    return registry != nullptr ? *registry : emptyRegistry();
}

void setEmitterRegistryObserver(EmitterRegistryObserver observer) {
    installedObserver.store(observer, std::memory_order_release);
}

EmitterRegistryObserver emitterRegistryObserver() {
    return installedObserver.load(std::memory_order_acquire);
}
