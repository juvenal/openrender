/*
 * Spec 042, Phase 3 (T069): the image check of Direct_ThreadIdentity_raytrace and Direct_NetIdentity_raytrace (labels direct, determinism).
 *
 * render_identity.cmake renders the complete scene dr-identity-raytrace.rib (a classic point light, a bound quad light, a half-transparent Bxdf layer and a
 * moving Bxdf sphere, Hider "raytrace", Integrator "direct") twice with orender, -t:1 against -t:4 or against -P:2, and requires the two TIFFs to be byte for
 * byte equal. Two black images would be equal too, so this program reads the image and fails unless it is lit: at least `minLit` of the pixels non-black and
 * at least `minLevels` distinct 8-bit levels (a frame of one flat colour proves nothing about the ordering of draws). It prints what it measured.
 *
 *   test_thread_identity_raytrace <image.tif> <minLit fraction> <minLevels>
 */
#include <tiffio.h>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <set>
#include <vector>

int main(int argc, char **argv) {
    if (argc < 4) {
        std::printf("usage: test_thread_identity_raytrace <image.tif> <minLit fraction> <minLevels>\n");
        return 2;
    }
    TIFF *tif = TIFFOpen(argv[1], "r");
    if (tif == nullptr) {
        std::printf("FAIL: cannot open %s\n", argv[1]);
        return 1;
    }
    uint32_t w = 0, h = 0;
    TIFFGetField(tif, TIFFTAG_IMAGEWIDTH, &w);
    TIFFGetField(tif, TIFFTAG_IMAGELENGTH, &h);
    std::vector<uint32_t> pixels((size_t)w * h);
    const bool ok = w > 0 && h > 0 && TIFFReadRGBAImageOriented(tif, w, h, pixels.data(), ORIENTATION_TOPLEFT, 0) != 0;
    TIFFClose(tif);
    if (!ok) {
        std::printf("FAIL: cannot read %s\n", argv[1]);
        return 1;
    }
    size_t lit = 0;
    std::set<uint32_t> levels;
    for (uint32_t p : pixels) {
        const uint32_t rgb = p & 0x00FFFFFFu; // ABGR in memory order of TIFFRGBAImage: the colour is the low 24 bits
        if (rgb != 0)
            ++lit;
        levels.insert(rgb);
    }
    const double fraction = (double)lit / (double)pixels.size();
    std::printf("%s: %ux%u, lit fraction %.3f, %zu distinct colours\n", argv[1], w, h, fraction, levels.size());
    const double minLit = std::atof(argv[2]);
    const size_t minLevels = (size_t)std::atoi(argv[3]);
    if (fraction < minLit || levels.size() < minLevels) {
        std::printf("FAIL: the image is not lit enough to prove anything (need lit >= %.3f and >= %zu colours)\n", minLit, minLevels);
        return 1;
    }
    return 0;
}
