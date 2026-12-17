/**
 * tests/visual/test_filter_support.cpp
 *
 * Pixel filter support check (GitHub #383): renders a scene whose image holds one vertical edge
 * and requires, in every row, that
 *   - a pixel whose centre is at least <radius> inside the edge holds the plateau value (read at
 *     pixel 4) within a relative tolerance; pixels 0 and 1 are skipped, the image border cuts their
 *     filter, and
 *   - a pixel whose centre is at least <radius> beyond the edge holds exactly 0: the filter has no
 *     weight there, so no sample of the covered side may reach it.
 * The plateau and the edge are in the scene, so the check is independent of either hider. The scene
 * writes a 32-bit float TIFF (Quantize ... 0 0 0 0).
 *
 * Usage:
 *   test_filter_support <orender> <rib> <output_tif> <channel> <edge_x> <radius>
 */

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>

#include "depth_tiff.h"

int main(int argc, char *argv[]) {
    if (argc != 7) {
        fprintf(stderr, "usage: %s <orender> <rib> <output_tif> <channel> <edge_x> <radius>\n", argv[0]);
        return 2;
    }
    const std::string command = std::string("\"") + argv[1] + "\" \"" + argv[2] + "\"";
    const char *tif = argv[3];
    const uint32_t channel = (uint32_t)atoi(argv[4]);
    const double edge = atof(argv[5]);
    const double radius = atof(argv[6]);

    if (!renderScene(command, tif))
        return 2;
    DepthImage img;
    if (!readFloatTiff(tif, img))
        return 2;
    if (channel >= img.channels) {
        fprintf(stderr, "  image has %u channels, channel %u asked for\n", img.channels, channel);
        return 2;
    }

    int failures = 0;
    int checkedInside = 0, checkedOutside = 0;
    // The first and last rows are the polygon's own top and bottom edges: skip them
    for (uint32_t y = 1; y + 1 < img.height; ++y) {
        const float *row = &img.z[(size_t)y * img.width * img.channels];
        const double plateau = row[(size_t)4 * img.channels + channel];
        if (!(std::fabs(plateau) > 0.0)) {
            fprintf(stderr, "  row %u: the plateau is %g\n", y, plateau);
            return 2;
        }
        for (uint32_t x = 0; x < img.width; ++x) {
            const double centre = x + 0.5;
            const double v = row[(size_t)x * img.channels + channel];
            if (x >= 2 && centre <= edge - radius - 1e-3) {
                ++checkedInside;
                if (std::fabs(v - plateau) > 1e-4 * std::fabs(plateau)) {
                    if (failures++ < 8)
                        fprintf(stderr, "  row %u pixel %u (centre %.1f, inside the edge by %.2f): %.6g, plateau %.6g\n", y, x, centre, edge - centre, v, plateau);
                }
            }
            else if (centre >= edge + radius + 1e-3) {
                ++checkedOutside;
                if (v != 0.0f) {
                    if (failures++ < 8)
                        fprintf(stderr, "  row %u pixel %u (centre %.1f, beyond the edge by %.2f, support radius %.2f): %.6g, expected 0 (%.4f of the plateau)\n", y, x, centre,
                                centre - edge, radius, v, v / plateau);
                }
            }
        }
    }
    if (failures > 0) {
        fprintf(stderr, "FAIL: %d pixel(s) outside the filter support or off the plateau\n", failures);
        return 1;
    }
    printf("PASS: %d pixels checked inside, %d beyond the support\n", checkedInside, checkedOutside);
    return 0;
}
