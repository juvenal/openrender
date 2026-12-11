/**
 * Project: openRender
 *
 * File: lightSampling.h
 *
 * Description:
 *   The sampling math of the analytic light kinds (spec 041, research R4, FR-012), in namespace openrender::shading::lightmath. Everything is in double and pure: a
 *   function of its arguments, no state, no generator. Reused from closures/bsdfMath.h: only orthonormalBasis and sampleCosineHemisphere (bsdfMath.h is not edited).
 *
 *     - spherical rectangle sampling: Urena, Fajardo and King, "An Area-Preserving Parametrization for Spherical Rectangles", EGSR 2013. Exact solid-angle sampling of
 *       a rectangle seen from a point in front of it, density 1 / S with S the solid angle. A parallelogram that is not a rectangle takes the documented area-sampling
 *       branch (a point uniform by area, density r^2 / (A |cos thetaL|) in solid angle) written by the caller from areaToSolidAnglePdf().
 *     - a sphere: cone sampling of the visible cap from outside (density 1 / (2 pi (1 - cos alpha)), cos alpha = sqrt(1 - R^2 / d^2)); from inside or on the sphere
 *       the point is uniform by area over the whole sphere.
 *     - uniform sphere directions, uniform disk points, the cosine hemisphere about a normal.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#ifndef LIGHTSAMPLING_H
#define LIGHTSAMPLING_H

namespace openrender::shading::lightmath {

    inline constexpr double kPi = 3.14159265358979323846;

    // ---- the spherical rectangle ------------------------------------------------------------------------------------------------

    // A rectangle (corner s, perpendicular edges ex and ey) as seen from a point o: the local frame, the corner coordinates and the constants of the parametrization.
    // `valid` is false for a rectangle of no area, a point in its plane, or a solid angle below kMinSolidAngle.
    struct SphericalRect {
            bool valid = false;
            bool inFront = false; // the point is on the side of the normal ex x ey
            double S = 0.0;       // the solid angle
            double o[3] = {0, 0, 0};
            double x[3] = {0, 0, 0}, y[3] = {0, 0, 0}, z[3] = {0, 0, 0}; // the local axes; z points against the rectangle (z0 < 0)
            double x0 = 0, x1 = 0, y0 = 0, y1 = 0, z0 = 0;
            double b0 = 0, b1 = 0, k = 0;
    };

    inline constexpr double kMinSolidAngle = 1e-12;

    // The rectangle with corner s and edges ex, ey (their dot product must be ~0: the caller tests it) seen from o
    SphericalRect sphericalRectInit(const double s[3], const double ex[3], const double ey[3], const double o[3]);
    // The point of the rectangle that parameters (u, v) in [0, 1)^2 map to, with density 1 / S in solid angle
    void sphericalRectSample(const SphericalRect &r, double u, double v, double q[3]);

    // ---- area to solid angle -----------------------------------------------------------------------------------------------------

    // The solid angle density of a point at squared distance r2 on a surface of area A whose normal makes cosine cosL (absolute value) with the direction: r2 / (A cosL)
    double areaToSolidAnglePdf(double r2, double area, double cosL);

    // ---- the sphere ----------------------------------------------------------------------------------------------------------------

    // The density of cone sampling from a point at distance d > R from the centre of a sphere of radius R
    double sphereConePdf(double R, double d);
    // The point of the visible cap that (u1, u2) map to; o is outside the sphere (d > R)
    void sphereConeSample(const double C[3], double R, const double o[3], double u1, double u2, double q[3]);
    // A unit vector uniform on the sphere
    void uniformSphere(double u1, double u2, double n[3]);

    // ---- the disk and the hemisphere -------------------------------------------------------------------------------------------

    // A point of the disk of radius R perpendicular to the unit vector n, centred at c (uniform by area)
    void diskPoint(const double c[3], const double n[3], double R, double u1, double u2, double p[3]);
    // A unit vector in the hemisphere about the unit normal n with density cos / pi
    void cosineHemisphere(const double n[3], double u1, double u2, double w[3]);
    // A direction uniform on the hemisphere about the unit vector n: cos theta = u1, the azimuth 2 pi u2 (density 1 / (2 pi))
    void uniformHemisphere(const double n[3], double u1, double u2, double w[3]);

} // namespace openrender::shading::lightmath

#endif
