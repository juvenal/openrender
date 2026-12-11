/**
 * Project: openRender
 *
 * File: lightSampling.cpp
 *
 * Description:
 *   The sampling math of the analytic light kinds (spec 041). See lightSampling.h.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#include "lightSampling.h"

#include <algorithm>
#include <cmath>

#include "bsdfMath.h"

namespace openrender::shading::lightmath {

    namespace {

        double dot(const double a[3], const double b[3]) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
        void cross(const double a[3], const double b[3], double r[3]) {
            r[0] = a[1] * b[2] - a[2] * b[1];
            r[1] = a[2] * b[0] - a[0] * b[2];
            r[2] = a[0] * b[1] - a[1] * b[0];
        }
        double length(const double a[3]) { return std::sqrt(dot(a, a)); }
        void normalizeInto(const double a[3], double r[3]) {
            const double l = length(a);
            for (int i = 0; i < 3; ++i)
                r[i] = l > 0 ? a[i] / l : 0.0;
        }

        // 1 - eps: below it the rectangle's last parameter reaches the far edge (Urena et al. 2013)
        constexpr double kEdgeEps = 1e-12;

    } // namespace

    SphericalRect sphericalRectInit(const double s[3], const double ex[3], const double ey[3], const double o[3]) {
        SphericalRect r;
        const double exl = length(ex), eyl = length(ey);
        if (!(exl > 0) || !(eyl > 0))
            return r;
        for (int i = 0; i < 3; ++i) {
            r.o[i] = o[i];
            r.x[i] = ex[i] / exl;
            r.y[i] = ey[i] / eyl;
        }
        cross(r.x, r.y, r.z);
        const double d[3] = {s[0] - o[0], s[1] - o[1], s[2] - o[2]};
        r.z0 = dot(d, r.z);
        // the point is in the plane: no solid angle, and the parametrization is undefined
        if (std::fabs(r.z0) < 1e-12 * std::max({exl, eyl, length(d)}))
            return r;
        r.inFront = r.z0 < 0.0; // z points along ex x ey; the point is in front when the corner is "below" it
        // z points against the rectangle: flip it when it does not (the paper's convention: z0 < 0)
        if (r.z0 > 0) {
            for (int i = 0; i < 3; ++i)
                r.z[i] = -r.z[i];
            r.z0 = -r.z0;
        }
        r.x0 = dot(d, r.x);
        r.y0 = dot(d, r.y);
        r.x1 = r.x0 + exl;
        r.y1 = r.y0 + eyl;
        const double v00[3] = {r.x0, r.y0, r.z0}, v01[3] = {r.x0, r.y1, r.z0}, v10[3] = {r.x1, r.y0, r.z0}, v11[3] = {r.x1, r.y1, r.z0};
        double n0[3], n1[3], n2[3], n3[3], c[3];
        cross(v00, v10, c);
        normalizeInto(c, n0);
        cross(v10, v11, c);
        normalizeInto(c, n1);
        cross(v11, v01, c);
        normalizeInto(c, n2);
        cross(v01, v00, c);
        normalizeInto(c, n3);
        const double g0 = std::acos(std::clamp(-dot(n0, n1), -1.0, 1.0)), g1 = std::acos(std::clamp(-dot(n1, n2), -1.0, 1.0));
        const double g2 = std::acos(std::clamp(-dot(n2, n3), -1.0, 1.0)), g3 = std::acos(std::clamp(-dot(n3, n0), -1.0, 1.0));
        r.b0 = n0[2];
        r.b1 = n2[2];
        r.k = 2.0 * kPi - g2 - g3;
        r.S = g0 + g1 - r.k;
        r.valid = r.S >= kMinSolidAngle && std::isfinite(r.S);
        return r;
    }

    void sphericalRectSample(const SphericalRect &r, double u, double v, double q[3]) {
        // 1. cu, the cosine of the first angle
        const double au = u * r.S + r.k;
        const double fu = (std::cos(au) * r.b0 - r.b1) / std::sin(au);
        double cu = 1.0 / std::sqrt(fu * fu + r.b0 * r.b0) * (fu > 0 ? 1.0 : -1.0);
        cu = std::clamp(cu, -1.0, 1.0); // avoid NaNs
        // 2. xu
        double xu = -(cu * r.z0) / std::sqrt(1.0 - cu * cu);
        xu = std::clamp(xu, r.x0, r.x1); // avoid infinities
        // 3. yv
        const double d = std::sqrt(xu * xu + r.z0 * r.z0);
        const double h0 = r.y0 / std::sqrt(d * d + r.y0 * r.y0), h1 = r.y1 / std::sqrt(d * d + r.y1 * r.y1);
        const double hv = h0 + v * (h1 - h0), hv2 = hv * hv;
        const double yv = hv2 < 1.0 - kEdgeEps ? (hv * d) / std::sqrt(1.0 - hv2) : r.y1;
        // 4. the point in world coordinates
        for (int i = 0; i < 3; ++i)
            q[i] = r.o[i] + xu * r.x[i] + yv * r.y[i] + r.z0 * r.z[i];
    }

    double areaToSolidAnglePdf(double r2, double area, double cosL) {
        return r2 / (area * cosL);
    }

    double sphereConePdf(double R, double d) {
        // 1 - cos a = sin^2 a / (1 + cos a) with sin^2 a = R^2 / d^2: the difference of two numbers close to 1 underflows to 0 below R / d of about 1e-8
        const double s2 = std::min(1.0, R * R / (d * d));
        const double cosAlpha = std::sqrt(1.0 - s2);
        return (1.0 + cosAlpha) / (2.0 * kPi * s2);
    }

    void uniformSphere(double u1, double u2, double n[3]) {
        const double z = 1.0 - 2.0 * u1, r = std::sqrt(std::max(0.0, 1.0 - z * z)), phi = 2.0 * kPi * u2;
        n[0] = r * std::cos(phi);
        n[1] = r * std::sin(phi);
        n[2] = z;
    }

    void sphereConeSample(const double C[3], double R, const double o[3], double u1, double u2, double q[3]) {
        const double toC[3] = {C[0] - o[0], C[1] - o[1], C[2] - o[2]};
        const double d = length(toC);
        double axis[3], t[3], b[3];
        normalizeInto(toC, axis);
        bsdf::orthonormalBasis(axis, t, b);
        // 1 - cos t = u1 (1 - cos a) without the cancellation of 1 - cos a (see sphereConePdf), and sin^2 t = (1 - cos t)(1 + cos t)
        const double s2 = std::min(1.0, R * R / (d * d));
        const double cosAlpha = std::sqrt(1.0 - s2);
        const double omc = u1 * (s2 / (1.0 + cosAlpha)), cosT = 1.0 - omc, sinT = std::sqrt(std::max(0.0, omc * (2.0 - omc))), phi = 2.0 * kPi * u2;
        double w[3];
        for (int i = 0; i < 3; ++i)
            w[i] = sinT * std::cos(phi) * t[i] + sinT * std::sin(phi) * b[i] + cosT * axis[i];
        // the nearer intersection of the ray o + s w with the sphere
        const double sinT2 = sinT * sinT;
        const double s = d * cosT - std::sqrt(std::max(0.0, R * R - d * d * sinT2));
        for (int i = 0; i < 3; ++i)
            q[i] = o[i] + s * w[i];
    }

    void diskPoint(const double c[3], const double n[3], double R, double u1, double u2, double p[3]) {
        double t[3], b[3];
        bsdf::orthonormalBasis(n, t, b);
        const double r = R * std::sqrt(u1), phi = 2.0 * kPi * u2;
        for (int i = 0; i < 3; ++i)
            p[i] = c[i] + r * std::cos(phi) * t[i] + r * std::sin(phi) * b[i];
    }

    void cosineHemisphere(const double n[3], double u1, double u2, double w[3]) {
        double t[3], b[3], l[3];
        bsdf::orthonormalBasis(n, t, b);
        bsdf::sampleCosineHemisphere(u1, u2, l);
        for (int i = 0; i < 3; ++i)
            w[i] = l[0] * t[i] + l[1] * b[i] + l[2] * n[i];
    }

    void uniformHemisphere(const double n[3], double u1, double u2, double w[3]) {
        double t[3], b[3];
        bsdf::orthonormalBasis(n, t, b);
        const double z = u1, r = std::sqrt(std::max(0.0, 1.0 - z * z)), phi = 2.0 * kPi * u2;
        for (int i = 0; i < 3; ++i)
            w[i] = r * std::cos(phi) * t[i] + r * std::sin(phi) * b[i] + z * n[i];
    }

} // namespace openrender::shading::lightmath