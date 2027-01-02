/**
 * tests/unit/texture_tile/test_cube_face_fov.cpp
 *
 * GitHub #558: MakeCubeFaceEnvironment's `fov` is the full field of view the six faces were rendered with (RISpec 3.2,
 * section 7.1.2). A face rendered wider than 90 degrees covers more than the cube face the lookup assumes, so the bake
 * crops it to the central 90 degrees. The faces are pinholes, so the crop is a linear window of the image plane,
 * tan(45) / tan(fov / 2) of the face, and the baked face keeps the source's size.
 *
 * Six 64 x 64 grey faces hold a linear ramp in the image-plane x (0 at the left edge, 255 at the right edge). Baked at
 * fov 120 (half-width tan(60) = 1.732 at unit distance), the cube face edge (x = +-1) sits at 1 / 1.732 of the ramp, so
 * the baked ramp must run from 255 * (1 - 0.577) / 2 = 53.8 to 255 * (1 + 0.577) / 2 = 201.1, not 0 to 255. At fov 90
 * (and with no fov) the baked face is the source, byte for byte.
 *
 * usage: test_cube_face_fov
 */

#include "common/diagnostics.h"
#include "common/memory.h"
#include "ri/parse/ri.h"
#include "ri/parse/riInterface.h"
#include "ri/texture/texmake.h"
#include "texture_system_test_doubles.h"

#include <tiffio.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#define CHECK(cond)                                                              \
    do {                                                                         \
        if (!(cond)) {                                                           \
            fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
            return 1;                                                            \
        }                                                                        \
    } while (0)

static const int kSize = 64;

static bool writeRamp(const std::string &path) {
    TIFF *tif = TIFFOpen(path.c_str(), "w");
    if (tif == nullptr)
        return false;
    TIFFSetField(tif, TIFFTAG_IMAGEWIDTH, kSize);
    TIFFSetField(tif, TIFFTAG_IMAGELENGTH, kSize);
    TIFFSetField(tif, TIFFTAG_BITSPERSAMPLE, 8);
    TIFFSetField(tif, TIFFTAG_SAMPLESPERPIXEL, 1);
    TIFFSetField(tif, TIFFTAG_PHOTOMETRIC, PHOTOMETRIC_MINISBLACK);
    TIFFSetField(tif, TIFFTAG_PLANARCONFIG, PLANARCONFIG_CONTIG);
    TIFFSetField(tif, TIFFTAG_ROWSPERSTRIP, kSize);
    std::vector<unsigned char> row(kSize);
    for (int x = 0; x < kSize; x++)
        row[x] = (unsigned char)lround(255.0 * (x + 0.5) / kSize);
    for (int y = 0; y < kSize; y++)
        TIFFWriteScanline(tif, row.data(), y, 0);
    TIFFClose(tif);
    return true;
}

// Level 0 of the first face of a baked cubic environment: width, height and the 8-bit grey samples.
static bool readFirstLevel(const std::string &path, int &w, int &h, std::vector<unsigned char> &pix) {
    TIFF *tif = TIFFOpen(path.c_str(), "r");
    if (tif == nullptr)
        return false;
    uint32_t tw = 0, th = 0, iw = 0, ih = 0;
    TIFFGetField(tif, TIFFTAG_IMAGEWIDTH, &iw);
    TIFFGetField(tif, TIFFTAG_IMAGELENGTH, &ih);
    if (!TIFFGetField(tif, TIFFTAG_TILEWIDTH, &tw) || !TIFFGetField(tif, TIFFTAG_TILELENGTH, &th)) {
        TIFFClose(tif);
        return false;
    }
    w = (int)iw;
    h = (int)ih;
    pix.assign((size_t)w * h, 0);
    std::vector<unsigned char> tile(TIFFTileSize(tif));
    for (uint32_t ty = 0; ty < ih; ty += th) {
        for (uint32_t tx = 0; tx < iw; tx += tw) {
            if (TIFFReadTile(tif, tile.data(), tx, ty, 0, 0) < 0) {
                TIFFClose(tif);
                return false;
            }
            for (uint32_t y = 0; y < th && ty + y < ih; y++)
                for (uint32_t x = 0; x < tw && tx + x < iw; x++)
                    pix[(size_t)(ty + y) * w + tx + x] = tile[y * tw + x];
        }
    }
    TIFFClose(tif);
    return true;
}

static bool sameBytes(const std::string &a, const std::string &b) {
    FILE *fa = fopen(a.c_str(), "rb"), *fb = fopen(b.c_str(), "rb");
    bool same = fa != nullptr && fb != nullptr;
    while (same) {
        char ca[4096], cb[4096];
        size_t na = fread(ca, 1, sizeof(ca), fa), nb = fread(cb, 1, sizeof(cb), fb);
        if (na != nb || memcmp(ca, cb, na) != 0)
            same = false;
        if (na == 0)
            break;
    }
    if (fa != nullptr)
        fclose(fa);
    if (fb != nullptr)
        fclose(fb);
    return same;
}

int main() {
    char dirTemplate[] = "/tmp/cube_face_fov_XXXXXX";
    const char *dir = mkdtemp(dirTemplate);
    CHECK(dir != nullptr);
    const std::string work = dir;

    CRiInterface *testInterface = new CRiInterface();
    riInstallContext(testInterface);
    globalArena.init();

    CHECK(writeRamp(work + "/face.tif"));
    CDirectoryResolver sources({work});
    const char *f = "face.tif";
    const std::string plain = work + "/plain.env", fov90 = work + "/fov90.env", fov120 = work + "/fov120.env";

    makeCubicEnvironment(f, f, f, f, f, f, plain.c_str(), "clamp", "clamp", &sources, RiBoxFilter, 1, 1, 0, nullptr, nullptr, TRUE);
    makeCubicEnvironment(f, f, f, f, f, f, fov90.c_str(), "clamp", "clamp", &sources, RiBoxFilter, 1, 1, 0, nullptr, nullptr, TRUE, 90.0f);
    makeCubicEnvironment(f, f, f, f, f, f, fov120.c_str(), "clamp", "clamp", &sources, RiBoxFilter, 1, 1, 0, nullptr, nullptr, TRUE, 120.0f);

    // fov 90 is the unchanged path: the same file, byte for byte, as a bake that names no fov
    CHECK(sameBytes(plain, fov90));

    int w = 0, h = 0;
    std::vector<unsigned char> pix;
    CHECK(readFirstLevel(plain, w, h, pix));
    CHECK(w == kSize && h == kSize);
    for (int x = 0; x < kSize; x++)
        CHECK(pix[(size_t)32 * w + x] == (unsigned char)lround(255.0 * (x + 0.5) / kSize));

    // fov 120: the cube face edges are the central tan(45) / tan(60) of the ramp
    CHECK(readFirstLevel(fov120, w, h, pix));
    CHECK(w == kSize && h == kSize);
    const double t = std::tan(60.0 * M_PI / 180.0);
    int worst = 0;
    for (int y = 0; y < kSize; y += 9) {
        for (int x = 0; x < kSize; x++) {
            const double u = (x + 0.5) / kSize * 2.0 - 1.0; // the cube face coordinate, -1 to 1
            const double expected = 255.0 * (u / t + 1.0) / 2.0;
            const int diff = (int)std::lround(std::fabs(pix[(size_t)y * w + x] - expected));
            if (diff > worst)
                worst = diff;
        }
    }
    printf("fov 120: first %d last %d (expected 54 and 201), largest difference from the ramp %d\n", pix[32 * w], pix[32 * w + w - 1], worst);
    CHECK(worst <= 2);

    const std::string cleanup = "rm -rf '" + work + "'";
    (void)!system(cleanup.c_str());
    return 0;
}
