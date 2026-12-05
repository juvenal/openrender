/**
 * tests/shadow/test_pixel_pair.cpp
 *
 * Whole-image comparison driver for the spec 060 probes whose answer is a relation between renders (the pixels of two scenes equal, or different) or
 * inside one render (two channels equal), not a number written in the test: the call of a probe that only changes a parameter value draws the same
 * sample stream, so its image equals another's byte for byte. test_pixel_probe reads one pixel against a constant and cannot say that.
 *
 * Usage:
 *   test_pixel_pair equal  <orender> <ribA> <tifA> <ribB> <tifB>   every pixel and channel of the two images is exactly equal
 *   test_pixel_pair differ <orender> <ribA> <tifA> <ribB> <tifB>   at least one pixel or channel differs
 *   test_pixel_pair chan01 <orender> <ribA> <tifA> [--mixed]       channel 0 equals channel 1 exactly at every pixel; with --mixed channel 0 also
 *                                                                  holds a value at or below 0.001 and one at or above 0.999 (the test engaged)
 *   test_pixel_pair count  <orender> <ribA> <tifA> <needle> <n>... the scene renders, and its stdout and stderr hold each needle exactly n times
 *   test_pixel_pair chaneq <orender> <ribA> <tifA> <chA> <ribB> <tifB> <chB>   channel chA of every pixel of A equals channel chB of B exactly
 *
 * Every scene must write a 32-bit float TIFF (Quantize ... 0 0 0 0).
 */

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "depth_tiff.h"

static bool render(const char *orender, const char *rib, const char *tif, DepthImage &img) {
    const std::string command = std::string("\"") + orender + "\" \"" + rib + "\"";
    return renderScene(command, tif) && readFloatTiff(tif, img);
}

int main(int argc, char *argv[]) {
    if (argc < 5) {
        fprintf(stderr, "usage: %s equal|differ <orender> <ribA> <tifA> <ribB> <tifB> | chan01 <orender> <ribA> <tifA> [--mixed]\n", argv[0]);
        return 2;
    }
    const std::string mode = argv[1];
    DepthImage a, b;
    if (mode == "chan01") {
        const bool mixed = argc > 5 && strcmp(argv[5], "--mixed") == 0;
        if (!render(argv[2], argv[3], argv[4], a))
            return 2;
        if (a.channels < 2) {
            fprintf(stderr, "  the image has %u channel(s)\n", a.channels);
            return 2;
        }
        size_t mismatches = 0, lo = 0, hi = 0;
        for (size_t p = 0; p < (size_t)a.width * a.height; ++p) {
            const float c0 = a.z[p * a.channels], c1 = a.z[p * a.channels + 1];
            mismatches += (c0 == c1) ? 0 : 1;
            lo += c0 <= 0.001f ? 1 : 0;
            hi += c0 >= 0.999f ? 1 : 0;
        }
        printf("  %zu of %u pixels differ between channel 0 and channel 1; channel 0 has %zu value(s) <= 0.001 and %zu >= 0.999\n", mismatches,
               a.width * a.height, lo, hi);
        if (mismatches != 0)
            return 1;
        if (mixed && (lo == 0 || hi == 0)) {
            printf("  the image holds no edge (not both 0 and 1): the test did not engage  FAIL\n");
            return 1;
        }
        return 0;
    }
    if (mode == "chaneq") {
        if (argc < 9) {
            fprintf(stderr, "  chaneq needs <ribA> <tifA> <chA> <ribB> <tifB> <chB>\n");
            return 2;
        }
        const unsigned chA = (unsigned)atoi(argv[5]), chB = (unsigned)atoi(argv[8]);
        if (!render(argv[2], argv[3], argv[4], a) || !render(argv[2], argv[6], argv[7], b))
            return 2;
        if (a.width != b.width || a.height != b.height || chA >= a.channels || chB >= b.channels) {
            fprintf(stderr, "  the two images have different sizes or too few channels\n");
            return 2;
        }
        size_t differing = 0;
        float largest = 0;
        for (size_t p = 0; p < (size_t)a.width * a.height; ++p) {
            const float x = a.z[p * a.channels + chA], y = b.z[p * b.channels + chB];
            if (x != y) {
                ++differing;
                largest = std::fmax(largest, std::fabs(x - y));
            }
        }
        printf("  %zu of %u pixels differ between channel %u of A and channel %u of B (largest difference %.6f)\n", differing, a.width * a.height, chA, chB, (double)largest);
        return differing == 0 ? 0 : 1;
    }
    if (mode == "count") {
        if (argc < 7 || (argc - 5) % 2 != 0) {
            fprintf(stderr, "  count needs pairs of <needle> <n>\n");
            return 2;
        }
        const std::string log = std::string(argv[4]) + ".log";
        remove(argv[4]);
        const std::string command = std::string("\"") + argv[2] + "\" \"" + argv[3] + "\" > \"" + log + "\" 2>&1";
        if (system(command.c_str()) != 0) {
            fprintf(stderr, "  orender failed\n");
            return 2;
        }
        std::string text;
        if (FILE *f = fopen(log.c_str(), "rb")) {
            char buf[4096];
            size_t n;
            while ((n = fread(buf, 1, sizeof(buf), f)) > 0)
                text.append(buf, n);
            fclose(f);
        }
        int failures = 0;
        for (int a = 5; a + 1 < argc; a += 2) {
            const std::string needle = argv[a];
            const int want = atoi(argv[a + 1]);
            int got = 0;
            for (size_t at = text.find(needle); at != std::string::npos; at = text.find(needle, at + needle.size()))
                ++got;
            printf("  \"%s\": %d time(s), want %d%s\n", needle.c_str(), got, want, got == want ? "" : "  FAIL");
            failures += got == want ? 0 : 1;
        }
        if (failures != 0)
            printf("%s\n", text.c_str());
        return failures == 0 ? 0 : 1;
    }
    if ((mode != "equal" && mode != "differ") || argc < 7) {
        fprintf(stderr, "  unknown mode or missing arguments\n");
        return 2;
    }
    if (!render(argv[2], argv[3], argv[4], a) || !render(argv[2], argv[5], argv[6], b))
        return 2;
    if (a.width != b.width || a.height != b.height || a.channels != b.channels) {
        fprintf(stderr, "  the two images have different sizes\n");
        return 2;
    }
    size_t differing = 0;
    float largest = 0;
    for (size_t i = 0; i < a.z.size(); ++i) {
        if (a.z[i] != b.z[i]) {
            ++differing;
            largest = std::fmax(largest, std::fabs(a.z[i] - b.z[i]));
        }
    }
    printf("  %zu of %zu values differ (largest difference %.6f)\n", differing, a.z.size(), (double)largest);
    if (mode == "equal")
        return differing == 0 ? 0 : 1;
    return differing != 0 ? 0 : 1;
}
