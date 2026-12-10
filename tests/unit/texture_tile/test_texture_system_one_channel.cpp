/**
 * tests/unit/texture_tile/test_texture_system_one_channel.cpp
 *
 * TextureSystem_OneChannelPixel (GitHub #297, found by the spec 060 JitPL investigation): the pixel lookup of a tiled texture with fewer than three samples
 * per pixel read three samples at every pixel it fetched (CTiledTexture<T>::lookupPixel and CBasicTexture<T>::lookupPixel, texture.cpp: res[0..2] =
 * data[0..2] * M), so the last pixel of a tile read up to two floats past the end of the tile's buffer: an AddressSanitizer heap-buffer-overflow, a SIGBUS
 * when the buffer ends at a page. RISpec 3.2 (table 15.1, "fill") says a channel the texture file does not have is the lookup's "fill" value (default 0).
 *
 * The test bakes a 64 x 64 one-channel and a 64 x 64 two-channel float texture, looks both up where the pixels read are the last pixels of their 32 x 32 tile
 * (the right and bottom edge), and requires: one channel gives (c0, fill, fill) and two give (c0, c1, fill), with the default fill 0 and with fill 0.75.
 * Red on the starting tree: channels 1 and 2 are the next pixels' (or the memory after the buffer's) values.
 *
 * Arguments: none. Writes its files in a scratch directory.
 */
#include "texture_system_test_doubles.h"

#include "ri/texture/texmake.h"

#include "common/diagnostics.h"
#include "common/memory.h"
#include "ri/parse/riInterface.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include <tiffio.h>
#include <unistd.h>
#include "../../support/scopedTempDir.h"

// c0 = 0.25 + 0.5 x / (size - 1); c1 = 0.9 - 0.4 x / (size - 1); channels = 1 or 2
static float expectedChannel(int channel, float x) { return channel == 0 ? 0.25f + 0.5f * x : 0.9f - 0.4f * x; }

static bool writeSource(const std::string &path, int size, int channels) {
    TIFF *out = TIFFOpen(path.c_str(), "w");
    if (!out)
        return false;
    TIFFSetField(out, TIFFTAG_IMAGEWIDTH, size);
    TIFFSetField(out, TIFFTAG_IMAGELENGTH, size);
    TIFFSetField(out, TIFFTAG_SAMPLESPERPIXEL, channels);
    TIFFSetField(out, TIFFTAG_BITSPERSAMPLE, 32);
    TIFFSetField(out, TIFFTAG_SAMPLEFORMAT, SAMPLEFORMAT_IEEEFP);
    TIFFSetField(out, TIFFTAG_PLANARCONFIG, PLANARCONFIG_CONTIG);
    TIFFSetField(out, TIFFTAG_PHOTOMETRIC, PHOTOMETRIC_MINISBLACK);
    TIFFSetField(out, TIFFTAG_ROWSPERSTRIP, 8);
    if (channels > 1) {
        uint16_t extra = EXTRASAMPLE_UNSPECIFIED;
        TIFFSetField(out, TIFFTAG_EXTRASAMPLES, 1, &extra);
    }
    std::vector<float> row((size_t)size * channels);
    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x)
            for (int c = 0; c < channels; ++c)
                row[(size_t)x * channels + c] = expectedChannel(c, (float)x / (float)(size - 1));
        if (TIFFWriteScanline(out, row.data(), y, 0) < 0) {
            TIFFClose(out);
            return false;
        }
    }
    TIFFClose(out);
    return true;
}

int main() {
    ScopedTempDir scratch("texture_one_channel");
    const char *workDir = scratch.ok() ? scratch.path().c_str() : nullptr;
    if (!workDir)
        return 2;
    const std::string work = workDir;
    CRiInterface *testInterface = new CRiInterface();
    riInstallContext(testInterface);
    globalArena.init();

    CDirectoryResolver sources({work});
    CDirectoryResolver search({work});
    CTextureSystem *textures = createTextureSystem(testSystemSettings(&search, 1));
    TexturePerthread *pt = textures->perthread(0);

    int failures = 0, checked = 0;
    for (int channels = 1; channels <= 2; ++channels) {
        const std::string base = channels == 1 ? "grey" : "pair";
        if (!writeSource(work + "/" + base + ".tif", 64, channels)) {
            fprintf(stderr, "cannot write the %d-channel source\n", channels);
            return 2;
        }
        makeTexture((base + ".tif").c_str(), (work + "/" + base + ".tex").c_str(), &sources, "clamp", "clamp", RiBoxFilter, 1, 1, 0, nullptr, nullptr);
        // the baked file is a tiled texture (CTiledTexture); the plain source TIFF is read as a regular texture (CBasicTexture): both pixel lookups are covered
        for (const char *ext : {".tex", ".tif"}) {
            TextureHandle *handle = textures->handle((base + ext).c_str(), ETextureKind::Texture);
            TextureInfo info;
            textures->describe(handle, info);
            printf("%s%s has %d channel(s)\n", base.c_str(), ext, info.numChannels);
            if (info.numChannels != channels) {
                fprintf(stderr, "FAIL: %s%s must have %d channel(s), it has %d\n", base.c_str(), ext, channels, info.numChannels);
                ++failures;
                continue;
            }

            for (const float fill : {0.0f, 0.75f}) {
                TextureOpt opt = {};
                opt.filter = RiBoxFilter;
                opt.width = opt.swidth = opt.twidth = 1;
                opt.samples = 1;
                opt.traceSamples = 1;
                opt.fill = fill;
                opt.stream = {openrender::sampling::Backend::Sobol, {0x1234abcdULL, 7}, 5};
                // a row of lookups from the middle to the right and bottom edge (the last pixels of the 32 x 32 tiles are x = 31 and x = 63)
                // and, as the thirteenth, the last pixel of the whole image (the one a regular texture's buffer ends at)
                for (int i = 0; i < 13; ++i) {
                    const float s = i < 12 ? 0.48f + 0.045f * (float)i : 0.9995f, t = i < 12 ? 0.97f : 0.9995f;
                    const float s4[4] = {s, s + 0.001f, s, s + 0.001f}, t4[4] = {t, t, t + 0.001f, t + 0.001f};
                    float result[3] = {-1, -1, -1};
                    textures->texture(handle, opt, pt, s4, t4, result);
                    ++checked;
                    // channels the texture has are its own (a loose bound: the filter blends neighbouring pixels); the others are exactly the fill value
                    const float x = std::fmin(1.0f, s * 64.0f / 63.0f - 0.5f / 63.0f);
                    bool bad = false;
                    for (int c = 0; c < 3; ++c) {
                        if (c < channels)
                            bad |= std::fabs(result[c] - expectedChannel(c, x)) > 0.02f;
                        else
                            bad |= std::fabs(result[c] - fill) > 1e-6f;
                    }
                    if (bad) {
                        fprintf(stderr, "FAIL: %s%s, %d channel(s), fill %.2f, s=%.3f: got (%.6f, %.6f, %.6f), want (%s%.3f, %s%.3f, %s%.3f)\n", base.c_str(), ext, channels, fill, s, result[0], result[1], result[2],
                                "c0~", expectedChannel(0, x), channels > 1 ? "c1~" : "fill ", channels > 1 ? expectedChannel(1, x) : fill, "fill ", fill);
                        ++failures;
                    }
                }
            }
        }
    }
    printf("TextureSystem_OneChannelPixel: %d lookups, %d failure(s)\n", checked, failures);
    return failures == 0 ? 0 : 1;
}
