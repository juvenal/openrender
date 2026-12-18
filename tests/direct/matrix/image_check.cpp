/*
 * Spec 042, Phase 6 (T113): the image properties of the matrix driver (run_cell.cmake), as one small program over the display files of a cell. Reads a TIFF written
 * by the `file` display, float (quantize 0, what the matrix frames write) or 8-bit, as RGB values in [0, inf) (8-bit scaled by 1/255). Every mode prints what it measured
 * and exits 0 when the property holds, 1 when it does not, 2 on a usage error or an unreadable file.
 *
 *   nonblack <img>                      some pixel is above 0 (a render that is black passes no property that follows)
 *   centre <img> <expected> <relTol>    the mean of the centre 4 x 4 block of every channel is within relTol * expected of `expected`, finite, and not black
 *   same <a> <b>                        every sample of the two images is bit for bit equal, the images have one size, and `a` is not black
 *   maxdiff <a> <b> <absTol>            the largest absolute difference of any sample of the two images is at most absTol, same size, `a` not black
 *   shadow <shadowed> <clear> <lo> <hi> the centre block of `shadowed` over the centre block of `clear` lies strictly between lo and hi (a penumbra: darker than the
 *                                       unshadowed value, not black), and the clear image is not black
 */
#include <tiffio.h>

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace {

    struct Image {
            uint32_t w = 0, h = 0;
            std::vector<float> rgb; // 3 per pixel, top row first
    };

    bool readImage(const char *path, Image &img) {
        TIFF *tif = TIFFOpen(path, "r");
        if (tif == nullptr) {
            std::printf("FAIL: cannot open %s\n", path);
            return false;
        }
        uint16_t spp = 0, bps = 0, fmt = SAMPLEFORMAT_UINT;
        TIFFGetField(tif, TIFFTAG_IMAGEWIDTH, &img.w);
        TIFFGetField(tif, TIFFTAG_IMAGELENGTH, &img.h);
        TIFFGetField(tif, TIFFTAG_SAMPLESPERPIXEL, &spp);
        TIFFGetField(tif, TIFFTAG_BITSPERSAMPLE, &bps);
        TIFFGetFieldDefaulted(tif, TIFFTAG_SAMPLEFORMAT, &fmt);
        img.rgb.assign((size_t)img.w * img.h * 3, 0.0f);
        bool ok = img.w > 0 && img.h > 0;
        if (ok && bps == 32 && fmt == SAMPLEFORMAT_IEEEFP && spp >= 3) {
            std::vector<float> line((size_t)TIFFScanlineSize(tif) / sizeof(float));
            for (uint32_t y = 0; ok && y < img.h; ++y) {
                ok = TIFFReadScanline(tif, line.data(), y) >= 0;
                for (uint32_t x = 0; ok && x < img.w; ++x)
                    for (int c = 0; c < 3; ++c)
                        img.rgb[3 * ((size_t)y * img.w + x) + c] = line[(size_t)x * spp + c];
            }
        }
        else if (ok) {
            std::vector<uint32_t> px((size_t)img.w * img.h);
            ok = TIFFReadRGBAImageOriented(tif, img.w, img.h, px.data(), ORIENTATION_TOPLEFT, 0) != 0;
            for (size_t i = 0; ok && i < px.size(); ++i) {
                img.rgb[3 * i + 0] = (float)TIFFGetR(px[i]) / 255.0f;
                img.rgb[3 * i + 1] = (float)TIFFGetG(px[i]) / 255.0f;
                img.rgb[3 * i + 2] = (float)TIFFGetB(px[i]) / 255.0f;
            }
        }
        TIFFClose(tif);
        if (!ok)
            std::printf("FAIL: cannot read %s\n", path);
        return ok;
    }

    size_t litCount(const Image &img) {
        size_t n = 0;
        for (size_t i = 0; i < (size_t)img.w * img.h; ++i)
            if (img.rgb[3 * i] > 0.0f || img.rgb[3 * i + 1] > 0.0f || img.rgb[3 * i + 2] > 0.0f)
                ++n;
        return n;
    }

    // The mean of channel c over the centre 4 x 4 block
    double centreMean(const Image &img, int c) {
        const uint32_t x0 = img.w / 2 - 2, y0 = img.h / 2 - 2;
        double sum = 0;
        for (uint32_t y = y0; y < y0 + 4; ++y)
            for (uint32_t x = x0; x < x0 + 4; ++x)
                sum += img.rgb[3 * ((size_t)y * img.w + x) + c];
        return sum / 16.0;
    }

    int modeNonblack(const Image &a) {
        const size_t lit = litCount(a);
        std::printf("nonblack: %zu of %zu pixels lit\n", lit, (size_t)a.w * a.h);
        return lit > 0 ? 0 : 1;
    }

    int modeCentre(const Image &a, double expected, double relTol) {
        int rc = litCount(a) > 0 ? 0 : 1;
        if (rc)
            std::printf("FAIL: the image is black\n");
        for (int c = 0; c < 3; ++c) {
            const double m = centreMean(a, c);
            const bool ok = std::isfinite(m) && std::fabs(m - expected) <= relTol * std::fabs(expected);
            std::printf("centre: channel %d mean %.6f, expected %.6f, limit %.3e%s\n", c, m, expected, relTol * std::fabs(expected), ok ? "" : "  FAIL");
            rc |= ok ? 0 : 1;
        }
        return rc;
    }

    int modeSame(const Image &a, const Image &b) {
        if (a.w != b.w || a.h != b.h) {
            std::printf("FAIL: sizes differ (%ux%u against %ux%u)\n", a.w, a.h, b.w, b.h);
            return 1;
        }
        const bool lit = litCount(a) > 0;
        size_t differing = 0;
        for (size_t i = 0; i < a.rgb.size(); ++i)
            differing += std::memcmp(&a.rgb[i], &b.rgb[i], sizeof(float)) != 0 ? 1 : 0;
        std::printf("same: %zu of %zu samples differ, %zu pixels lit\n", differing, a.rgb.size(), litCount(a));
        if (!lit)
            std::printf("FAIL: the images are black: equal black images prove nothing\n");
        return lit && differing == 0 ? 0 : 1;
    }

    int modeMaxdiff(const Image &a, const Image &b, double tol) {
        if (a.w != b.w || a.h != b.h) {
            std::printf("FAIL: sizes differ (%ux%u against %ux%u)\n", a.w, a.h, b.w, b.h);
            return 1;
        }
        double worst = 0;
        for (size_t i = 0; i < a.rgb.size(); ++i)
            worst = std::fmax(worst, std::fabs((double)a.rgb[i] - (double)b.rgb[i]));
        const bool lit = litCount(a) > 0;
        std::printf("maxdiff: %.6e (limit %.6e), %zu pixels lit\n", worst, tol, litCount(a));
        if (!lit)
            std::printf("FAIL: the image is black\n");
        return lit && std::isfinite(worst) && worst <= tol ? 0 : 1;
    }

    int modeShadow(const Image &s, const Image &c, double lo, double hi) {
        if (s.w != c.w || s.h != c.h) {
            std::printf("FAIL: sizes differ\n");
            return 1;
        }
        if (litCount(c) == 0) {
            std::printf("FAIL: the clear image is black\n");
            return 1;
        }
        const double ratio = centreMean(s, 0) / centreMean(c, 0);
        std::printf("shadow: centre %.6f shadowed against %.6f clear, ratio %.4f (must lie between %.2f and %.2f)\n", centreMean(s, 0), centreMean(c, 0), ratio, lo, hi);
        return std::isfinite(ratio) && ratio > lo && ratio < hi ? 0 : 1;
    }

} // namespace

int main(int argc, char **argv) {
    const std::string mode = argc > 1 ? argv[1] : "";
    Image a, b;
    if (mode == "nonblack" && argc == 3) {
        return readImage(argv[2], a) ? modeNonblack(a) : 2;
    }
    if (mode == "centre" && argc == 5) {
        return readImage(argv[2], a) ? modeCentre(a, std::atof(argv[3]), std::atof(argv[4])) : 2;
    }
    if ((mode == "same" || mode == "maxdiff") && argc >= 4) {
        if (!readImage(argv[2], a) || !readImage(argv[3], b))
            return 2;
        return mode == "same" ? modeSame(a, b) : modeMaxdiff(a, b, argc > 4 ? std::atof(argv[4]) : 0.0);
    }
    if (mode == "shadow" && argc == 6) {
        if (!readImage(argv[2], a) || !readImage(argv[3], b))
            return 2;
        return modeShadow(a, b, std::atof(argv[4]), std::atof(argv[5]));
    }
    std::printf("usage: test_matrix_image nonblack <img> | centre <img> <expected> <relTol> | same <a> <b> | maxdiff <a> <b> <absTol> | shadow <shadowed> <clear> <lo> <hi>\n");
    return 2;
}
