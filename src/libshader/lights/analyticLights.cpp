/**
 * Project: openRender
 *
 * File: analyticLights.cpp
 *
 * Description:
 *   The six analytic light kinds (spec 041, contracts/light-abi.md and light-service.md): point, spot, distant, rect, sphere and environment, each one table defined
 *   here and registered by registerBuiltinLights(). Direct queries (a sample seen from a reference point, and the density it was drawn with) and emission queries (a
 *   light-subpath start, and the emission and its densities at a point and direction the caller names). Nothing is traced and nothing draws: every entry point is a pure
 *   function of its arguments and of the instance's parameters, so the host is never read and the answers are bit-identical on any thread (light-abi.md rule 1).
 *
 *   The conventions (RISpec 3.2 Appendix A for the three delta kinds; radiance for the area kinds; every angle in radians):
 *     - point   Li = I c / r^2;  spot  Li = I c cos^beta smoothstep(cos(cone), cos(cone - delta), cos) / r^2 inside the cone, none outside;  distant  Li = I c along
 *       -(to - from), distance +infinity. Measure DELTA, pdf exactly 0, flag DELTA.
 *     - rect    Le = I c, one-sided along normalize(edge1 x edge2) unless twosided; a rectangle is sampled over its solid angle (Urena et al. 2013), any other
 *       parallelogram uniformly by area with the density r^2 / (A |cos thetaL|); from behind a one-sided rect, or in its plane, or with no area: NO_SAMPLE.
 *     - sphere  Le = I c, outward only: cone sampling of the visible cap from outside; from inside or on the sphere uniform by area with the same area-to-solid-angle
 *       density, finite, and a zero contribution (status OK); radius 0: NO_SAMPLE.
 *     - environment  constant Le = I c, a uniform direction (pdf 1/(4 pi)), distance +infinity.
 *   Emission: point and spot emit from `from` (position DELTA, direction uniform on the sphere; a spot's Le is I c falloff(direction)); distant has a delta direction and a
 *   position uniform on the disk of radius R_w perpendicular to it, centred R_w behind the centre of the world bound; rect and sphere start uniformly by area and leave by a
 *   cosine density about the normal (a two-sided rect picks a side with probability 1/2); environment draws a uniform direction and starts on the same kind of disk.
 *   R_w is half the diagonal of the bound given to prepare(); an empty, non-finite or absent bound gives R_w = 0.5 (a diagonal of 1, solarWorld's rule) centred at the origin.
 *
 *   Every output is computed from the floats the sample returns (the direction, the light point), so pdfDirect, pdfEmission and evalEmission, which see only those floats,
 *   reproduce a sample's fields bit for bit (light-abi.md rule 2). The density of a sample on an area (the parallelogram's, the sphere's from inside) is evaluated from the
 *   reference point and the returned light point alone, in double: the direction argument of pdfDirect is not needed to know it.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstring>
#include <limits>
#include <type_traits>
#include <utility>

#include "lightKindSupport.h"
#include "lightRegistry.h"
#include "lightSampling.h"

namespace openrender::shading {

    namespace {

        using namespace lightkind;
        namespace lm = lightmath;

        constexpr double kPi = lm::kPi;
        constexpr double kSideEpsilon = 1e-6;  // the float rounding of a direction near the horizon of a one-sided emitter
        constexpr double kMinArea = 1e-12;     // an emitter below this area has none
        constexpr double kMinCosine = 1e-9;    // a direction this close to the surface of an area emitter has no usable density
        constexpr double kInsideRatio = 1e-6;  // a point within this relative distance of a sphere's surface is "on" it
        constexpr double kRectAngleTol = 1e-6; // edges of a rectangle: |cos| of the angle between them at most this

        double dot3(const double *a, const double *b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
        double len3(const double *a) { return std::sqrt(dot3(a, a)); }
        void sub3(const double *a, const double *b, double *r) {
            for (int i = 0; i < 3; ++i)
                r[i] = a[i] - b[i];
        }
        void cross3(const double *a, const double *b, double *r) {
            r[0] = a[1] * b[2] - a[2] * b[1];
            r[1] = a[2] * b[0] - a[0] * b[2];
            r[2] = a[0] * b[1] - a[1] * b[0];
        }
        void unit3(const double *a, double *r, const double *fallback) {
            const double l = len3(a);
            for (int i = 0; i < 3; ++i)
                r[i] = l > 0 ? a[i] / l : fallback[i];
        }
        void toDouble(const float *f, double *d) {
            for (int i = 0; i < 3; ++i)
                d[i] = (double)f[i];
        }
        void toFloat(const double *d, float *f) {
            for (int i = 0; i < 3; ++i)
                f[i] = (float)d[i];
        }
        double smoothstep(double a, double b, double x) {
            const double t = std::min(1.0, std::max(0.0, (x - a) / (b - a)));
            return t * t * (3.0 - 2.0 * t);
        }

        // ---- a direct sample and an emission sample, before they are written ----------------------------------------------------

        struct SDirect {
                uint8_t status = OR_LIGHT_STATUS_NO_SAMPLE, lightClass = 0, measure = OR_LIGHT_MEASURE_NONE;
                uint32_t flags = 0;
                float wi[3] = {0, 0, 0}, contribution[3] = {0, 0, 0}, opacity[3] = {1, 1, 1};
                float distance = 0, pdf = 0;
                OrLightPoint point;
                SDirect() { std::memset(&point, 0, sizeof(point)); }
        };

        SDirect noSample(int lightClass) {
            SDirect d;
            d.lightClass = (uint8_t)lightClass;
            return d;
        }

        void writeDirect(OrDirectSamples *out, int i, const SDirect &d) {
            out->first[i] = i;
            out->count[i] = 1;
            out->status[i] = d.status;
            out->lightClass[i] = d.lightClass;
            out->measure[i] = d.measure;
            out->flags[i] = d.flags;
            for (int k = 0; k < 3; ++k) {
                out->wi[3 * i + k] = d.wi[k];
                out->contribution[3 * i + k] = d.contribution[k];
                out->opacity[3 * i + k] = d.opacity[k];
            }
            out->distance[i] = d.distance;
            out->pdf[i] = d.pdf;
            out->point[i] = d.point;
            out->ordinal[i] = 0;
            out->category[i] = 0;
            out->nonDiffuse[i] = 0.0f;
            out->nonSpecular[i] = 0.0f;
        }

        struct SEmission {
                uint8_t status = OR_LIGHT_STATUS_OK, positionMeasure = OR_LIGHT_MEASURE_AREA, directionMeasure = OR_LIGHT_MEASURE_SOLID_ANGLE;
                uint32_t flags = 0;
                float origin[3] = {0, 0, 0}, direction[3] = {0, 0, 1}, Le[3] = {0, 0, 0}, pdfPosition = 0, pdfDirection = 0;
                OrLightPoint point;
                SEmission() { std::memset(&point, 0, sizeof(point)); }
        };

        void writeEmission(OrEmissionSamples *out, int i, const SEmission &e) {
            out->status[i] = e.status;
            out->positionMeasure[i] = e.positionMeasure;
            out->directionMeasure[i] = e.directionMeasure;
            out->flags[i] = e.flags;
            for (int k = 0; k < 3; ++k) {
                out->origin[3 * i + k] = e.origin[k];
                out->direction[3 * i + k] = e.direction[k];
                out->Le[3 * i + k] = e.Le[k];
            }
            out->pdfPosition[i] = e.pdfPosition;
            out->pdfDirection[i] = e.pdfDirection;
            out->point[i] = e.point;
        }

        // ---- the instances ----------------------------------------------------------------------------------------------------

        // intensity x lightcolor, in float as the contribution of the light
        struct SAnalytic : OrLightInstance {
                explicit SAnalytic(const char *k) : OrLightInstance(k) {}
                float le[3] = {1.0f, 1.0f, 1.0f};
                void readColour(int n, const OrLightParam *p) {
                    const float *i = paramValues(n, p, "intensity"), *c = paramValues(n, p, "lightcolor");
                    const float intensity = i != nullptr ? i[0] : 1.0f;
                    for (int k = 0; k < 3; ++k)
                        le[k] = intensity * (c != nullptr ? c[k] : 1.0f);
                }
        };

        // the world bound as an emission start needs it: the centre and R_w, half the diagonal; an empty, non-finite or absent bound has R_w = 0.5 at the origin
        struct SBound {
                double centre[3] = {0, 0, 0};
                double radius = 0.5;
                void set(const OrLightFrameView *v) {
                    centre[0] = centre[1] = centre[2] = 0.0;
                    radius = 0.5;
                    if (v == nullptr)
                        return;
                    double diag2 = 0;
                    for (int k = 0; k < 3; ++k) {
                        if (!std::isfinite(v->worldMin[k]) || !std::isfinite(v->worldMax[k]) || v->worldMax[k] < v->worldMin[k])
                            return;
                        const double d = (double)v->worldMax[k] - (double)v->worldMin[k];
                        diag2 += d * d;
                    }
                    if (!(diag2 > 0) || !std::isfinite(diag2))
                        return;
                    radius = 0.5 * std::sqrt(diag2);
                    for (int k = 0; k < 3; ++k)
                        centre[k] = 0.5 * ((double)v->worldMin[k] + (double)v->worldMax[k]);
                }
                double pdfPosition() const { return 1.0 / (kPi * radius * radius); }
        };

        // ---- point ----------------------------------------------------------------------------------------------------------------

        struct SPoint : SAnalytic {
                SPoint() : SAnalytic("point") {}
                float from[3] = {0, 0, 0};
        };

        struct PointKind {
                using Inst = SPoint;
                static constexpr int kClass = OR_LIGHT_DELTA_POSITION;
                static void direct(const Inst &L, const double *o, double, double, SDirect &d) {
                    double f[3], v[3];
                    toDouble(L.from, f);
                    sub3(f, o, v);
                    const double r2 = dot3(v, v);
                    d = noSample(kClass);
                    if (!(r2 > 0))
                        return;
                    const double r = std::sqrt(r2);
                    d.status = OR_LIGHT_STATUS_OK;
                    d.measure = OR_LIGHT_MEASURE_DELTA;
                    d.flags = OR_LIGHT_FLAG_DELTA;
                    for (int k = 0; k < 3; ++k) {
                        d.wi[k] = (float)(v[k] / r);
                        d.contribution[k] = (float)((double)L.le[k] / r2);
                    }
                    d.distance = (float)r;
                    std::memcpy(d.point.P, L.from, sizeof(d.point.P));
                }
                static void density(const Inst &, const double *, const OrLightPoint &, float &pdf, uint8_t &measure) {
                    pdf = 0.0f;
                    measure = OR_LIGHT_MEASURE_DELTA;
                }
                // a delta position: uniform sphere directions
                static void emit(const Inst &L, const SBound &, const float *u, SEmission &e) {
                    double d[3];
                    lm::uniformSphere((double)u[0], (double)u[1], d);
                    toFloat(d, e.direction);
                    std::memcpy(e.origin, L.from, sizeof(e.origin));
                    std::memcpy(e.point.P, L.from, sizeof(e.point.P));
                    std::memcpy(e.point.N, e.direction, sizeof(e.point.N));
                    emitFields(L, e);
                }
                static void emitFields(const Inst &L, SEmission &e) {
                    e.flags = OR_LIGHT_FLAG_DELTA;
                    e.positionMeasure = OR_LIGHT_MEASURE_DELTA;
                    e.pdfPosition = 0.0f;
                    e.pdfDirection = (float)(1.0 / (4.0 * kPi));
                    evalLe(L, e.direction, e.Le);
                }
                static void evalLe(const Inst &L, const float *, float *Le) { std::memcpy(Le, L.le, 3 * sizeof(float)); }
                static void emissionPdfs(const Inst &, const SBound &, const OrLightPoint &, const float *, float &pp, float &pd) {
                    pp = 0.0f;
                    pd = (float)(1.0 / (4.0 * kPi));
                }
        };

        // ---- spot -------------------------------------------------------------------------------------------------------------------

        struct SSpot : SAnalytic {
                SSpot() : SAnalytic("spot") {}
                float from[3] = {0, 0, 0}, to[3] = {0, 0, 1};
                float cone = (float)(30.0 * kPi / 180.0), delta = (float)(5.0 * kPi / 180.0), beta = 2.0f;
                double axis[3] = {0, 0, 1};
                void finish() {
                    double f[3], t[3], a[3];
                    toDouble(from, f);
                    toDouble(to, t);
                    sub3(t, f, a);
                    const double fallback[3] = {0, 0, 1};
                    unit3(a, axis, fallback);
                }
                // the RISpec attenuation of a unit-length direction from the light with cosine `cosangle` to the axis (without 1 / r^2): 0 outside the cone
                double falloff(double cosangle) const {
                    if (cosangle < std::cos((double)cone))
                        return 0.0;
                    // pow(negative, non-integer) is NaN: a cone wider than pi / 2 with a fractional beamdistribution has directions with a negative cosine, which light 0 (rule 3)
                    const double f = std::pow(cosangle, (double)beta) * smoothstep(std::cos((double)cone), std::cos((double)cone - (double)delta), cosangle);
                    return std::isfinite(f) ? f : 0.0;
                }
        };

        struct SpotKind {
                using Inst = SSpot;
                static constexpr int kClass = OR_LIGHT_DELTA_POSITION;
                static void direct(const Inst &L, const double *o, double, double, SDirect &d) {
                    double f[3], v[3];
                    toDouble(L.from, f);
                    sub3(o, f, v); // from the light to the point, as RISpec's L
                    const double r2 = dot3(v, v);
                    d = noSample(kClass);
                    if (!(r2 > 0))
                        return;
                    const double r = std::sqrt(r2), cosangle = dot3(v, L.axis) / r;
                    if (cosangle < std::cos((double)L.cone))
                        return; // outside the cone: NO_SAMPLE, a zero contribution
                    const double atten = L.falloff(cosangle) / r2;
                    d.status = OR_LIGHT_STATUS_OK;
                    d.measure = OR_LIGHT_MEASURE_DELTA;
                    d.flags = OR_LIGHT_FLAG_DELTA;
                    for (int k = 0; k < 3; ++k) {
                        d.wi[k] = (float)(-v[k] / r);
                        d.contribution[k] = (float)((double)L.le[k] * atten);
                    }
                    d.distance = (float)r;
                    std::memcpy(d.point.P, L.from, sizeof(d.point.P));
                }
                static void density(const Inst &, const double *, const OrLightPoint &, float &pdf, uint8_t &measure) {
                    pdf = 0.0f;
                    measure = OR_LIGHT_MEASURE_DELTA;
                }
                static void emit(const Inst &L, const SBound &, const float *u, SEmission &e) {
                    double d[3];
                    lm::uniformSphere((double)u[0], (double)u[1], d);
                    toFloat(d, e.direction);
                    std::memcpy(e.origin, L.from, sizeof(e.origin));
                    std::memcpy(e.point.P, L.from, sizeof(e.point.P));
                    std::memcpy(e.point.N, e.direction, sizeof(e.point.N));
                    e.flags = OR_LIGHT_FLAG_DELTA;
                    e.positionMeasure = OR_LIGHT_MEASURE_DELTA;
                    e.pdfPosition = 0.0f;
                    e.pdfDirection = (float)(1.0 / (4.0 * kPi));
                    evalLe(L, e.direction, e.Le);
                }
                // I c falloff(direction): the intensity law of a spot, with no 1 / r^2
                static void evalLe(const Inst &L, const float *dir, float *Le) {
                    double d[3];
                    toDouble(dir, d);
                    const double f = L.falloff(dot3(d, L.axis));
                    for (int k = 0; k < 3; ++k)
                        Le[k] = (float)((double)L.le[k] * f);
                }
                static void emissionPdfs(const Inst &, const SBound &, const OrLightPoint &, const float *, float &pp, float &pd) {
                    pp = 0.0f;
                    pd = (float)(1.0 / (4.0 * kPi));
                }
        };

        // ---- distant ----------------------------------------------------------------------------------------------------------------

        struct SDistant : SAnalytic {
                SDistant() : SAnalytic("distant") {}
                float from[3] = {0, 0, 0}, to[3] = {0, 0, 1};
                double travel[3] = {0, 0, 1}; // the direction the light travels: normalize(to - from)
                SBound bound;                 // from prepare()
                void finish() {
                    double f[3], t[3], a[3];
                    toDouble(from, f);
                    toDouble(to, t);
                    sub3(t, f, a);
                    const double fallback[3] = {0, 0, 1};
                    unit3(a, travel, fallback);
                }
        };

        struct DistantKind {
                using Inst = SDistant;
                static constexpr int kClass = OR_LIGHT_DELTA_DIRECTION;
                static void direct(const Inst &L, const double *, double, double, SDirect &d) {
                    d = noSample(kClass);
                    d.status = OR_LIGHT_STATUS_OK;
                    d.measure = OR_LIGHT_MEASURE_DELTA;
                    d.flags = OR_LIGHT_FLAG_DELTA;
                    for (int k = 0; k < 3; ++k) {
                        d.wi[k] = (float)(-L.travel[k]); // toward the light
                        d.contribution[k] = L.le[k];
                    }
                    d.distance = std::numeric_limits<float>::infinity();
                }
                static void density(const Inst &, const double *, const OrLightPoint &, float &pdf, uint8_t &measure) {
                    pdf = 0.0f;
                    measure = OR_LIGHT_MEASURE_DELTA;
                }
                static void emit(const Inst &L, const SBound &b, const float *u, SEmission &e) {
                    double c[3], p[3];
                    for (int k = 0; k < 3; ++k)
                        c[k] = b.centre[k] - b.radius * L.travel[k];
                    lm::diskPoint(c, L.travel, b.radius, (double)u[0], (double)u[1], p);
                    toFloat(p, e.origin);
                    toFloat(L.travel, e.direction);
                    std::memcpy(e.point.P, e.origin, sizeof(e.point.P));
                    std::memcpy(e.point.N, e.direction, sizeof(e.point.N));
                    e.flags = OR_LIGHT_FLAG_DELTA;
                    e.directionMeasure = OR_LIGHT_MEASURE_DELTA;
                    e.pdfDirection = 0.0f;
                    e.pdfPosition = (float)b.pdfPosition();
                    evalLe(L, e.direction, e.Le);
                }
                static void evalLe(const Inst &L, const float *, float *Le) { std::memcpy(Le, L.le, 3 * sizeof(float)); }
                static void emissionPdfs(const Inst &, const SBound &b, const OrLightPoint &, const float *, float &pp, float &pd) {
                    pp = (float)b.pdfPosition();
                    pd = 0.0f;
                }
        };

        // ---- rect -------------------------------------------------------------------------------------------------------------------

        struct SRect : SAnalytic {
                SRect() : SAnalytic("rect") {}
                float P0f[3] = {0, 0, 0}, e1f[3] = {1, 0, 0}, e2f[3] = {0, 1, 0};
                float twosidedF = 0.0f;
                double P0[3] = {0, 0, 0}, e1[3] = {1, 0, 0}, e2[3] = {0, 1, 0}, n[3] = {0, 0, 1}, area = 0;
                bool isRect = false, twoSided = false;
                void finish() {
                    toDouble(P0f, P0);
                    toDouble(e1f, e1);
                    toDouble(e2f, e2);
                    double c[3];
                    cross3(e1, e2, c);
                    area = len3(c);
                    const double fallback[3] = {0, 0, 1};
                    unit3(c, n, fallback);
                    const double l1 = len3(e1), l2 = len3(e2);
                    isRect = area > kMinArea && std::fabs(dot3(e1, e2)) <= kRectAngleTol * l1 * l2;
                    twoSided = twosidedF != 0.0f;
                }
                bool hasArea() const { return area > kMinArea; }
                // the side of the reference point: > 0 in front of the normal
                double side(const double *o) const {
                    double v[3];
                    sub3(o, P0, v);
                    return dot3(v, n);
                }
                bool lights(const double *o) const {
                    const double s = side(o);
                    return twoSided ? s != 0.0 : s > 0.0;
                }
        };

        struct RectKind {
                using Inst = SRect;
                static constexpr int kClass = OR_LIGHT_AREA;
                // the density of a point of the rectangle, from the reference point alone for a rectangle, from the two points for a parallelogram
                static double densityAt(const Inst &L, const double *o, const double *q, bool *ok) {
                    *ok = false;
                    if (!L.hasArea() || !L.lights(o))
                        return 0.0;
                    if (L.isRect) {
                        const lm::SphericalRect r = lm::sphericalRectInit(L.P0, L.e1, L.e2, o);
                        if (!r.valid)
                            return 0.0;
                        *ok = true;
                        return 1.0 / r.S;
                    }
                    double v[3], w[3];
                    sub3(q, o, v);
                    const double r2 = dot3(v, v);
                    if (!(r2 > 0))
                        return 0.0;
                    unit3(v, w, v);
                    const double cosL = std::fabs(dot3(L.n, w));
                    if (!(cosL > kMinCosine))
                        return 0.0;
                    *ok = true;
                    return lm::areaToSolidAnglePdf(r2, L.area, cosL);
                }
                // the sample of point q (rounded to float first: everything below is computed from the rounded point)
                static void finishAt(const Inst &L, const double *o, const double *q, SDirect &d) {
                    toFloat(q, d.point.P);
                    double qf[3], v[3];
                    toDouble(d.point.P, qf);
                    bool ok;
                    const double pdf = densityAt(L, o, qf, &ok);
                    sub3(qf, o, v);
                    const double r = len3(v);
                    if (!ok || !(pdf > 0) || !(r > 0)) {
                        d = noSample(kClass);
                        return;
                    }
                    d.status = OR_LIGHT_STATUS_OK;
                    d.measure = OR_LIGHT_MEASURE_SOLID_ANGLE;
                    d.pdf = (float)pdf;
                    d.distance = (float)r;
                    for (int k = 0; k < 3; ++k) {
                        d.wi[k] = (float)(v[k] / r);
                        d.contribution[k] = L.le[k];
                        d.point.N[k] = (float)L.n[k];
                    }
                }
                static void direct(const Inst &L, const double *o, double u0, double u1, SDirect &d) {
                    d = noSample(kClass);
                    if (!L.hasArea() || !L.lights(o))
                        return;
                    double q[3];
                    if (L.isRect) {
                        const lm::SphericalRect r = lm::sphericalRectInit(L.P0, L.e1, L.e2, o);
                        if (!r.valid)
                            return;
                        lm::sphericalRectSample(r, u0, u1, q);
                    }
                    else {
                        for (int k = 0; k < 3; ++k)
                            q[k] = L.P0[k] + u0 * L.e1[k] + u1 * L.e2[k];
                    }
                    finishAt(L, o, q, d);
                }
                // spec 042 (light ABI 1.1.0): the entry along wi, the point where the ray meets the parallelogram
                static void eval(const Inst &L, const double *o, const double *wi, SDirect &d) {
                    d = noSample(kClass);
                    if (!L.hasArea() || !L.lights(o))
                        return;
                    const double denom = dot3(L.n, wi);
                    if (!(std::fabs(denom) > 1e-12))
                        return;
                    double w[3];
                    sub3(L.P0, o, w);
                    const double t = dot3(w, L.n) / denom;
                    if (!(t > 0.0) || !std::isfinite(t))
                        return;
                    double q[3], local[3];
                    for (int k = 0; k < 3; ++k)
                        q[k] = o[k] + t * wi[k];
                    sub3(q, L.P0, local);
                    const double a = dot3(L.e1, L.e1), b = dot3(L.e1, L.e2), c = dot3(L.e2, L.e2), d1 = dot3(local, L.e1), d2 = dot3(local, L.e2);
                    const double det = a * c - b * b;
                    if (!(std::fabs(det) > 0.0))
                        return;
                    const double su = (c * d1 - b * d2) / det, sv = (a * d2 - b * d1) / det;
                    if (!(su >= 0.0 && su <= 1.0 && sv >= 0.0 && sv <= 1.0))
                        return;
                    finishAt(L, o, q, d);
                }
                static void density(const Inst &L, const double *o, const OrLightPoint &lp, float &pdf, uint8_t &measure) {
                    double q[3];
                    toDouble(lp.P, q);
                    bool ok;
                    const double p = densityAt(L, o, q, &ok);
                    pdf = ok ? (float)p : 0.0f;
                    measure = ok ? OR_LIGHT_MEASURE_SOLID_ANGLE : OR_LIGHT_MEASURE_NONE;
                }
                // the density of leaving along `dir`: |dir . N| / pi one-sided (on the emitting side), |dir . N| / (2 pi) two-sided
                static double directionPdf(const Inst &L, const float *dir) {
                    double dd[3];
                    toDouble(dir, dd);
                    const double c = dot3(dd, L.n);
                    if (!L.twoSided && c < -kSideEpsilon)
                        return 0.0;
                    return std::fabs(c) / (L.twoSided ? 2.0 * kPi : kPi);
                }
                static void emit(const Inst &L, const SBound &, const float *u, SEmission &e) {
                    double q[3], nn[3], w[3];
                    for (int k = 0; k < 3; ++k)
                        q[k] = L.P0[k] + (double)u[0] * L.e1[k] + (double)u[1] * L.e2[k];
                    double u2 = (double)u[2];
                    bool lower = false;
                    if (L.twoSided) {
                        lower = u2 >= 0.5;
                        u2 = lower ? 2.0 * (u2 - 0.5) : 2.0 * u2;
                    }
                    for (int k = 0; k < 3; ++k)
                        nn[k] = lower ? -L.n[k] : L.n[k];
                    lm::cosineHemisphere(nn, u2, (double)u[3], w);
                    toFloat(q, e.origin);
                    toFloat(w, e.direction);
                    std::memcpy(e.point.P, e.origin, sizeof(e.point.P));
                    toFloat(L.n, e.point.N);
                    e.pdfPosition = (float)(1.0 / L.area);
                    e.pdfDirection = (float)directionPdf(L, e.direction);
                    evalLe(L, e.direction, e.Le);
                }
                static void evalLe(const Inst &L, const float *dir, float *Le) {
                    double dd[3];
                    toDouble(dir, dd);
                    const bool emits = L.twoSided || dot3(dd, L.n) >= -kSideEpsilon;
                    for (int k = 0; k < 3; ++k)
                        Le[k] = emits ? L.le[k] : 0.0f;
                }
                static void emissionPdfs(const Inst &L, const SBound &, const OrLightPoint &, const float *dir, float &pp, float &pd) {
                    pp = L.hasArea() ? (float)(1.0 / L.area) : 0.0f;
                    pd = (float)directionPdf(L, dir);
                }
        };

        // ---- sphere -----------------------------------------------------------------------------------------------------------------

        struct SSphere : SAnalytic {
                SSphere() : SAnalytic("sphere") {}
                float centerF[3] = {0, 0, 0}, radiusF = 1.0f;
                double C[3] = {0, 0, 0}, R = 1.0, area = 4.0 * kPi;
                void finish() {
                    toDouble(centerF, C);
                    R = (double)radiusF;
                    area = 4.0 * kPi * R * R;
                }
                bool exists() const { return R > 0.0; }
                bool insideOrOn(const double *o) const {
                    double v[3];
                    sub3(C, o, v);
                    return len3(v) <= R * (1.0 + kInsideRatio);
                }
                // the unit outward normal at a point of the surface, from the (rounded) point itself
                void normalAt(const double *q, double *n) const {
                    double v[3];
                    sub3(q, C, v);
                    const double fallback[3] = {0, 0, 1};
                    unit3(v, n, fallback);
                }
        };

        struct SphereKind {
                using Inst = SSphere;
                static constexpr int kClass = OR_LIGHT_AREA;
                // from inside or on the sphere: r^2 / (A |cos thetaL|) from the reference point and the light point
                static double insideDensity(const Inst &L, const double *o, const double *q, bool *ok) {
                    *ok = false;
                    double v[3], w[3], n[3];
                    sub3(q, o, v);
                    const double r2 = dot3(v, v);
                    if (!(r2 > 0))
                        return 0.0;
                    unit3(v, w, v);
                    L.normalAt(q, n);
                    const double cosL = std::fabs(dot3(n, w));
                    if (!(cosL > kMinCosine))
                        return 0.0;
                    *ok = true;
                    return lm::areaToSolidAnglePdf(r2, L.area, cosL);
                }
                // the sample of point q on the sphere seen from o (`inside`: o is inside or on the sphere)
                static void finishAt(const Inst &L, const double *o, const double *q, bool inside, SDirect &d) {
                    toFloat(q, d.point.P);
                    double qf[3], v[3], n[3];
                    toDouble(d.point.P, qf);
                    sub3(qf, o, v);
                    const double r = len3(v);
                    if (!(r > 0)) {
                        d = noSample(kClass);
                        return;
                    }
                    double pdf;
                    if (!inside) {
                        double d0[3];
                        sub3(L.C, o, d0);
                        pdf = lm::sphereConePdf(L.R, len3(d0));
                        if (!(pdf <= (double)FLT_MAX)) { // the cone is so narrow that its density overflows a float: no sample (rule 3)
                            d = noSample(kClass);
                            return;
                        }
                    }
                    else {
                        bool ok;
                        pdf = insideDensity(L, o, qf, &ok);
                        if (!ok) {
                            d = noSample(kClass);
                            return;
                        }
                    }
                    d.status = OR_LIGHT_STATUS_OK;
                    d.measure = OR_LIGHT_MEASURE_SOLID_ANGLE;
                    d.pdf = (float)pdf;
                    d.distance = (float)r;
                    L.normalAt(qf, n);
                    for (int k = 0; k < 3; ++k) {
                        d.wi[k] = (float)(v[k] / r);
                        d.contribution[k] = inside ? 0.0f : L.le[k]; // outward emission only: nothing reaches a point inside
                        d.point.N[k] = (float)n[k];
                    }
                }
                static void direct(const Inst &L, const double *o, double u0, double u1, SDirect &d) {
                    d = noSample(kClass);
                    if (!L.exists())
                        return;
                    double q[3];
                    const bool inside = L.insideOrOn(o);
                    if (!inside) {
                        lm::sphereConeSample(L.C, L.R, o, u0, u1, q);
                    }
                    else {
                        double nrm[3];
                        lm::uniformSphere(u0, u1, nrm);
                        for (int k = 0; k < 3; ++k)
                            q[k] = L.C[k] + L.R * nrm[k];
                    }
                    finishAt(L, o, q, inside, d);
                }
                // spec 042 (light ABI 1.1.0): the entry along wi, the first point where the ray meets the sphere (from inside, the far one)
                static void eval(const Inst &L, const double *o, const double *wi, SDirect &d) {
                    d = noSample(kClass);
                    if (!L.exists())
                        return;
                    double oc[3];
                    sub3(o, L.C, oc);
                    const double b = dot3(oc, wi), c = dot3(oc, oc) - L.R * L.R;
                    const double disc = b * b - c;
                    if (!(disc >= 0.0))
                        return;
                    const double root = std::sqrt(disc);
                    const bool inside = L.insideOrOn(o);
                    const double t = inside ? -b + root : -b - root;
                    if (!(t > 0.0) || !std::isfinite(t))
                        return;
                    double q[3];
                    for (int k = 0; k < 3; ++k)
                        q[k] = o[k] + t * wi[k];
                    finishAt(L, o, q, inside, d);
                }
                static void density(const Inst &L, const double *o, const OrLightPoint &lp, float &pdf, uint8_t &measure) {
                    pdf = 0.0f;
                    measure = OR_LIGHT_MEASURE_NONE;
                    if (!L.exists())
                        return;
                    if (!L.insideOrOn(o)) {
                        double d0[3];
                        sub3(L.C, o, d0);
                        const double p = lm::sphereConePdf(L.R, len3(d0));
                        if (!(p <= (double)FLT_MAX))
                            return; // as sampleDirect: no sample, measure NONE
                        pdf = (float)p;
                        measure = OR_LIGHT_MEASURE_SOLID_ANGLE;
                        return;
                    }
                    double q[3];
                    toDouble(lp.P, q);
                    bool ok;
                    const double p = insideDensity(L, o, q, &ok);
                    if (ok) {
                        pdf = (float)p;
                        measure = OR_LIGHT_MEASURE_SOLID_ANGLE;
                    }
                }
                static double directionPdf(const Inst &L, const OrLightPoint &lp, const float *dir) {
                    double q[3], n[3], dd[3];
                    toDouble(lp.P, q);
                    L.normalAt(q, n);
                    toDouble(dir, dd);
                    const double c = dot3(dd, n);
                    return c < -kSideEpsilon ? 0.0 : std::fabs(c) / kPi;
                }
                static void emit(const Inst &L, const SBound &, const float *u, SEmission &e) {
                    double nrm[3], q[3], n[3], w[3];
                    lm::uniformSphere((double)u[0], (double)u[1], nrm);
                    for (int k = 0; k < 3; ++k)
                        q[k] = L.C[k] + L.R * nrm[k];
                    toFloat(q, e.origin);
                    std::memcpy(e.point.P, e.origin, sizeof(e.point.P));
                    double qf[3];
                    toDouble(e.origin, qf);
                    L.normalAt(qf, n); // the normal of the rounded point
                    toFloat(n, e.point.N);
                    lm::cosineHemisphere(n, (double)u[2], (double)u[3], w);
                    toFloat(w, e.direction);
                    e.pdfPosition = L.exists() ? (float)(1.0 / L.area) : 0.0f;
                    e.pdfDirection = (float)directionPdf(L, e.point, e.direction);
                    evalLe(L, e.direction, e.Le, &e.point);
                }
                static void evalLe(const Inst &L, const float *dir, float *Le, const OrLightPoint *lp) {
                    double q[3], n[3], dd[3];
                    toDouble(lp->P, q);
                    L.normalAt(q, n);
                    toDouble(dir, dd);
                    const bool emits = dot3(dd, n) >= -kSideEpsilon;
                    for (int k = 0; k < 3; ++k)
                        Le[k] = emits ? L.le[k] : 0.0f;
                }
                static void emissionPdfs(const Inst &L, const SBound &, const OrLightPoint &lp, const float *dir, float &pp, float &pd) {
                    pp = L.exists() ? (float)(1.0 / L.area) : 0.0f;
                    pd = (float)directionPdf(L, lp, dir);
                }
        };

        // ---- environment ------------------------------------------------------------------------------------------------------------

        struct SEnvironment : SAnalytic {
                SEnvironment() : SAnalytic("environment") {}
                SBound bound; // from prepare()
        };

        struct EnvironmentKind {
                using Inst = SEnvironment;
                static constexpr int kClass = OR_LIGHT_INFINITE;
                static void at(const Inst &L, const double *w, SDirect &d) {
                    d = noSample(kClass);
                    d.status = OR_LIGHT_STATUS_OK;
                    d.measure = OR_LIGHT_MEASURE_SOLID_ANGLE;
                    d.pdf = (float)(1.0 / (4.0 * kPi));
                    d.distance = std::numeric_limits<float>::infinity();
                    for (int k = 0; k < 3; ++k) {
                        d.wi[k] = (float)w[k];
                        d.contribution[k] = L.le[k];
                        d.point.N[k] = (float)-w[k];
                    }
                }
                static void direct(const Inst &L, const double *, double u0, double u1, SDirect &d) {
                    double w[3];
                    lm::uniformSphere(u0, u1, w);
                    at(L, w, d);
                }
                // spec 042 (light ABI 1.1.0): the entry along wi: the whole sphere of directions emits, with the one density
                static void eval(const Inst &L, const double *, const double *wi, SDirect &d) { at(L, wi, d); }
                static void density(const Inst &, const double *, const OrLightPoint &, float &pdf, uint8_t &measure) {
                    pdf = (float)(1.0 / (4.0 * kPi));
                    measure = OR_LIGHT_MEASURE_SOLID_ANGLE;
                }
                static void emit(const Inst &L, const SBound &b, const float *u, SEmission &e) {
                    double w[3], c[3], p[3];
                    lm::uniformSphere((double)u[0], (double)u[1], w);
                    toFloat(w, e.direction);
                    double dd[3];
                    toDouble(e.direction, dd);
                    for (int k = 0; k < 3; ++k)
                        c[k] = b.centre[k] - b.radius * dd[k];
                    lm::diskPoint(c, dd, b.radius, (double)u[2], (double)u[3], p);
                    toFloat(p, e.origin);
                    std::memcpy(e.point.P, e.origin, sizeof(e.point.P));
                    std::memcpy(e.point.N, e.direction, sizeof(e.point.N));
                    e.pdfPosition = (float)b.pdfPosition();
                    e.pdfDirection = (float)(1.0 / (4.0 * kPi));
                    evalLe(L, e.direction, e.Le);
                }
                static void evalLe(const Inst &L, const float *, float *Le) { std::memcpy(Le, L.le, 3 * sizeof(float)); }
                static void emissionPdfs(const Inst &, const SBound &b, const OrLightPoint &, const float *, float &pp, float &pd) {
                    pp = (float)b.pdfPosition();
                    pd = (float)(1.0 / (4.0 * kPi));
                }
        };

        // ---- the table entry points of a kind -----------------------------------------------------------------------------------------

        // The bound lives in the instance of the kinds that need it (distant, environment); the others carry none
        template <class Inst, class = void>
        struct HasBound : std::false_type {};
        template <class Inst>
        struct HasBound<Inst, std::void_t<decltype(std::declval<Inst &>().bound)>> : std::true_type {};

        template <class Kind>
        struct Entry {
                using Inst = typename Kind::Inst;
                static const Inst &get(OrLightInstance *i) { return *static_cast<Inst *>(i); }
                static SBound boundOf(const Inst &L) {
                    if constexpr (HasBound<Inst>::value)
                        return L.bound;
                    else
                        return SBound();
                }
                static void prepare(OrLightInstance *i, OrLightHost *, const OrLightFrameView *view) {
                    if constexpr (HasBound<Inst>::value)
                        static_cast<Inst *>(i)->bound.set(view);
                }
                static void classify(OrLightInstance *, OrLightHost *, const OrLightRefBatch *ref, uint8_t *lightClass) {
                    for (int p = 0; p < ref->n; ++p)
                        lightClass[p] = (uint8_t)Kind::kClass;
                }
                static void sampleDirect(OrLightInstance *i, OrLightHost *, const OrLightRefBatch *ref, const float *u, OrDirectSamples *out) {
                    const Inst &L = get(i);
                    const int n = std::min(ref->n, out->capacity);
                    for (int p = 0; p < n; ++p) {
                        double o[3];
                        toDouble(ref->P + 3 * p, o);
                        SDirect d;
                        Kind::direct(L, o, (double)u[2 * p], (double)u[2 * p + 1], d);
                        writeDirect(out, p, d);
                    }
                }
                // spec 042 (light ABI 1.1.0), the kinds that are not delta: the entry along wi (3 floats per point), the same fields sampleDirect writes
                static void evalDirect(OrLightInstance *i, OrLightHost *, const OrLightRefBatch *ref, const float *wi, OrDirectSamples *out) {
                    const Inst &L = get(i);
                    const int n = std::min(ref->n, out->capacity);
                    for (int p = 0; p < n; ++p) {
                        double o[3], w[3];
                        toDouble(ref->P + 3 * p, o);
                        toDouble(wi + 3 * p, w);
                        const double len = std::sqrt(w[0] * w[0] + w[1] * w[1] + w[2] * w[2]);
                        SDirect d;
                        if (std::isfinite(len) && len > 0.0) {
                            for (int k = 0; k < 3; ++k)
                                w[k] /= len;
                            Kind::eval(L, o, w, d);
                        }
                        else
                            d = noSample(Kind::kClass);
                        writeDirect(out, p, d);
                    }
                }
                static void pdfDirect(OrLightInstance *i, OrLightHost *, const OrLightRefBatch *ref, const OrLightPoint *points, const float *, float *pdf, uint8_t *measure) {
                    const Inst &L = get(i);
                    for (int p = 0; p < ref->n; ++p) {
                        double o[3];
                        toDouble(ref->P + 3 * p, o);
                        Kind::density(L, o, points[p], pdf[p], measure[p]);
                    }
                }
                static void sampleEmission(OrLightInstance *i, OrLightHost *, int n, const float *u, const float *, const uint64_t *, OrEmissionSamples *out) {
                    const Inst &L = get(i);
                    const SBound b = boundOf(L);
                    for (int p = 0; p < n; ++p) {
                        SEmission e;
                        Kind::emit(L, b, u + 4 * p, e);
                        writeEmission(out, p, e);
                    }
                }
                static void pdfEmission(OrLightInstance *i, OrLightHost *, int n, const OrLightPoint *points, const float *dir, float *pdfPosition, float *pdfDirection, uint8_t *status) {
                    const Inst &L = get(i);
                    const SBound b = boundOf(L);
                    for (int p = 0; p < n; ++p) {
                        Kind::emissionPdfs(L, b, points[p], dir + 3 * p, pdfPosition[p], pdfDirection[p]);
                        status[p] = OR_LIGHT_STATUS_OK;
                    }
                }
                static void evalEmission(OrLightInstance *i, OrLightHost *, int n, const OrLightPoint *points, const float *dir, const float *, const uint64_t *, float *Le, uint8_t *status) {
                    const Inst &L = get(i);
                    for (int p = 0; p < n; ++p) {
                        if constexpr (std::is_same_v<Kind, SphereKind>)
                            Kind::evalLe(L, dir + 3 * p, Le + 3 * p, &points[p]);
                        else
                            Kind::evalLe(L, dir + 3 * p, Le + 3 * p);
                        status[p] = OR_LIGHT_STATUS_OK;
                    }
                }
        };

        // ---- create: the parameters of light-abi.md, with the ranges of rule 5 ---------------------------------------------------------

        constexpr double kPiFloat = (double)(float)kPi; // the largest cone angle: pi as a float

        const SParamSpec kPointParams[] = {kIntensity, kLightColor, kFrom};
        const SParamSpec kSpotParams[] = {kIntensity,
                                          kLightColor,
                                          kFrom,
                                          kTo,
                                          {"coneangle", OR_LIGHT_PARAM_FLOAT, 1, 0.0, kPiFloat},
                                          {"conedeltaangle", OR_LIGHT_PARAM_FLOAT, 1, 0.0, DBL_MAX},
                                          {"beamdistribution", OR_LIGHT_PARAM_FLOAT, 1, 0.0, DBL_MAX}};
        const SParamSpec kDistantParams[] = {kIntensity, kLightColor, kFrom, kTo};
        const SParamSpec kRectParams[] = {kIntensity,
                                          kLightColor,
                                          {"P0", OR_LIGHT_PARAM_POINT, 3},
                                          {"edge1", OR_LIGHT_PARAM_VECTOR, 3},
                                          {"edge2", OR_LIGHT_PARAM_VECTOR, 3},
                                          {"twosided", OR_LIGHT_PARAM_FLOAT, 1}};
        const SParamSpec kSphereParams[] = {kIntensity, kLightColor, {"center", OR_LIGHT_PARAM_POINT, 3}, {"radius", OR_LIGHT_PARAM_FLOAT, 1, 0.0, DBL_MAX}};
        const SParamSpec kEnvironmentParams[] = {kIntensity, kLightColor};

        void copy3(const float *src, float *dst) {
            if (src != nullptr)
                std::memcpy(dst, src, 3 * sizeof(float));
        }

        OrLightInstance *createPoint(int n, const OrLightParam *p) {
            if (!checkParams("point", n, p, kPointParams))
                return nullptr;
            auto *L = new SPoint;
            L->readColour(n, p);
            copy3(paramValues(n, p, "from"), L->from);
            return L;
        }

        OrLightInstance *createSpot(int n, const OrLightParam *p) {
            if (!checkParams("spot", n, p, kSpotParams))
                return nullptr;
            auto *L = new SSpot;
            L->readColour(n, p);
            copy3(paramValues(n, p, "from"), L->from);
            copy3(paramValues(n, p, "to"), L->to);
            if (const float *v = paramValues(n, p, "coneangle"))
                L->cone = v[0];
            if (const float *v = paramValues(n, p, "conedeltaangle"))
                L->delta = v[0];
            if (const float *v = paramValues(n, p, "beamdistribution"))
                L->beta = v[0];
            L->finish();
            return L;
        }

        OrLightInstance *createDistant(int n, const OrLightParam *p) {
            if (!checkParams("distant", n, p, kDistantParams))
                return nullptr;
            auto *L = new SDistant;
            L->readColour(n, p);
            copy3(paramValues(n, p, "from"), L->from);
            copy3(paramValues(n, p, "to"), L->to);
            L->finish();
            return L;
        }

        OrLightInstance *createRect(int n, const OrLightParam *p) {
            if (!checkParams("rect", n, p, kRectParams))
                return nullptr;
            auto *L = new SRect;
            L->readColour(n, p);
            copy3(paramValues(n, p, "P0"), L->P0f);
            copy3(paramValues(n, p, "edge1"), L->e1f);
            copy3(paramValues(n, p, "edge2"), L->e2f);
            if (const float *v = paramValues(n, p, "twosided"))
                L->twosidedF = v[0];
            L->finish();
            return L;
        }

        OrLightInstance *createSphere(int n, const OrLightParam *p) {
            if (!checkParams("sphere", n, p, kSphereParams))
                return nullptr;
            auto *L = new SSphere;
            L->readColour(n, p);
            copy3(paramValues(n, p, "center"), L->centerF);
            if (const float *v = paramValues(n, p, "radius"))
                L->radiusF = v[0];
            L->finish();
            return L;
        }

        OrLightInstance *createEnvironment(int n, const OrLightParam *p) {
            if (!checkParams("environment", n, p, kEnvironmentParams))
                return nullptr;
            auto *L = new SEnvironment;
            L->readColour(n, p);
            return L;
        }

        // evalDirect is the entry point of the kinds with an area or a sphere of directions; a delta kind (point, spot, distant) leaves it null (light ABI 1.1.0)
#define OR_ANALYTIC_TABLE(var, kindName, createFn, KindT, evalDirectFn) \
    const OrLightKindTable var = {{sizeof(OrLightKindTable), OR_LIGHT_ABI_VERSION}, kindName, nullptr, 0, createFn, destroyInstance, Entry<KindT>::prepare, Entry<KindT>::classify, Entry<KindT>::sampleDirect, Entry<KindT>::pdfDirect, Entry<KindT>::sampleEmission, Entry<KindT>::pdfEmission, Entry<KindT>::evalEmission, evalDirectFn}

        OR_ANALYTIC_TABLE(kPoint, "point", createPoint, PointKind, nullptr);
        OR_ANALYTIC_TABLE(kSpot, "spot", createSpot, SpotKind, nullptr);
        OR_ANALYTIC_TABLE(kDistant, "distant", createDistant, DistantKind, nullptr);
        OR_ANALYTIC_TABLE(kRect, "rect", createRect, RectKind, Entry<RectKind>::evalDirect);
        OR_ANALYTIC_TABLE(kSphere, "sphere", createSphere, SphereKind, Entry<SphereKind>::evalDirect);
        OR_ANALYTIC_TABLE(kEnvironment, "environment", createEnvironment, EnvironmentKind, Entry<EnvironmentKind>::evalDirect);

    } // namespace

    const OrLightKindTable *pointLightTable() { return &kPoint; }
    const OrLightKindTable *spotLightTable() { return &kSpot; }
    const OrLightKindTable *distantLightTable() { return &kDistant; }
    const OrLightKindTable *rectLightTable() { return &kRect; }
    const OrLightKindTable *sphereLightTable() { return &kSphere; }
    const OrLightKindTable *environmentLightTable() { return &kEnvironment; }

} // namespace openrender::shading
