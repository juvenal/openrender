/**
 * tests/unit/image_input/test_image_input_tiled.cpp
 *
 * ImageInput_TiledTiffRead (spec 060, Phase 8, T119, FR-027, research R11, GitHub #256): CTiffImageInput::readImage reads a tiled TIFF tile by tile and
 * gives exactly what it gives for the same data written as strips, partial edge tiles included, for every sample layout the renderer writes: the file
 * display driver's (8, 16 and 32-bit unsigned, 32-bit float; one, three and four samples) and a baked map's. The data of a case is a pattern that
 * depends on the sample's position, so a tile copied to the wrong place or a missing edge fails; the strip and the tiled file are written by this test
 * with libtiff, the same way (LZW with the predictor the display driver chooses for the format).
 *
 * Red on the starting tree: the tiled read stops at the first scanline ("Can not read scanlines from a tiled image") and returns false.
 */

#include "imageInputTiff.h"
#include "ri.h"

#include <tiffio.h>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <unistd.h>
#include <vector>

static int failures = 0;
#define CHECK(cond, ...)                                                                    \
    do {                                                                                    \
        if (!(cond)) {                                                                      \
            fprintf(stderr, "  FAIL %s:%d: %s  ", __FILE__, __LINE__, #cond);              \
            fprintf(stderr, __VA_ARGS__);                                                   \
            fprintf(stderr, "\n");                                                          \
            ++failures;                                                                     \
        }                                                                                   \
    } while (0)

struct Layout {
        int bits;
        int format; // SAMPLEFORMAT_*
        int ns;
        const char *name;
};

// The bytes of the image: a position-dependent pattern, in the layout of the file (contiguous samples, rows top to bottom)
static std::vector<unsigned char> pattern(const Layout &l, int w, int h) {
    const int bytes = l.bits / 8;
    std::vector<unsigned char> data((size_t)w * h * l.ns * bytes);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
            for (int c = 0; c < l.ns; ++c) {
                const uint32_t v = (uint32_t)(x * 7 + y * 131 + c * 17 + (x * y) % 29);
                unsigned char *p = &data[(((size_t)y * w + x) * l.ns + c) * bytes];
                if (l.format == SAMPLEFORMAT_IEEEFP) {
                    const float f = (float)(v % 1000) * 0.25f - 31.5f;
                    memcpy(p, &f, sizeof(f));
                }
                else if (bytes == 1) {
                    p[0] = (unsigned char)v;
                }
                else if (bytes == 2) {
                    const uint16_t s = (uint16_t)(v * 37);
                    memcpy(p, &s, sizeof(s));
                }
                else {
                    const uint32_t u = v * 40503u + 7u;
                    memcpy(p, &u, sizeof(u));
                }
            }
    return data;
}

static TIFF *openWriter(const std::string &path, const Layout &l, int w, int h, int compression) {
    TIFF *t = TIFFOpen(path.c_str(), "w");
    if (t == NULL)
        return NULL;
    TIFFSetField(t, TIFFTAG_IMAGEWIDTH, (uint32_t)w);
    TIFFSetField(t, TIFFTAG_IMAGELENGTH, (uint32_t)h);
    TIFFSetField(t, TIFFTAG_PLANARCONFIG, PLANARCONFIG_CONTIG);
    TIFFSetField(t, TIFFTAG_BITSPERSAMPLE, (uint16_t)l.bits);
    TIFFSetField(t, TIFFTAG_SAMPLEFORMAT, (uint16_t)l.format);
    TIFFSetField(t, TIFFTAG_SAMPLESPERPIXEL, (uint16_t)l.ns);
    TIFFSetField(t, TIFFTAG_PHOTOMETRIC, l.ns == 1 ? PHOTOMETRIC_MINISBLACK : PHOTOMETRIC_RGB);
    if (l.ns == 4) {
        const uint16_t extra = EXTRASAMPLE_ASSOCALPHA;
        TIFFSetField(t, TIFFTAG_EXTRASAMPLES, 1, &extra);
    }
    TIFFSetField(t, TIFFTAG_COMPRESSION, (uint16_t)compression);
    if (compression == COMPRESSION_LZW)
        TIFFSetField(t, TIFFTAG_PREDICTOR, l.format == SAMPLEFORMAT_IEEEFP ? PREDICTOR_FLOATINGPOINT : PREDICTOR_HORIZONTAL);
    return t;
}

static bool writeStrips(const std::string &path, const Layout &l, int w, int h, const std::vector<unsigned char> &data, int compression) {
    TIFF *t = openWriter(path, l, w, h, compression);
    if (t == NULL)
        return false;
    TIFFSetField(t, TIFFTAG_ROWSPERSTRIP, (uint32_t)8);
    const size_t row = (size_t)w * l.ns * (l.bits / 8);
    std::vector<unsigned char> line(row);
    for (int y = 0; y < h; ++y) {
        // a copy of the row: libtiff's predictor (LZW with PREDICTOR_HORIZONTAL or FLOATINGPOINT) encodes the buffer it is given in place (libtiff 4.5), which would
        // change `data`, the reference the reads are compared with
        memcpy(line.data(), &data[y * row], row);
        if (TIFFWriteScanline(t, line.data(), (uint32_t)y, 0) < 0) {
            TIFFClose(t);
            return false;
        }
    }
    TIFFClose(t);
    return true;
}

static bool writeTiles(const std::string &path, const Layout &l, int w, int h, const std::vector<unsigned char> &data, int compression, int tile) {
    TIFF *t = openWriter(path, l, w, h, compression);
    if (t == NULL)
        return false;
    TIFFSetField(t, TIFFTAG_TILEWIDTH, (uint32_t)tile);
    TIFFSetField(t, TIFFTAG_TILELENGTH, (uint32_t)tile);
    const int px = l.ns * (l.bits / 8);
    std::vector<unsigned char> buffer((size_t)tile * tile * px);
    for (int ty = 0; ty < h; ty += tile)
        for (int tx = 0; tx < w; tx += tile) {
            memset(buffer.data(), 0, buffer.size()); // the part of an edge tile outside the image is padding
            for (int y = ty; y < ty + tile && y < h; ++y)
                for (int x = tx; x < tx + tile && x < w; ++x)
                    memcpy(&buffer[((size_t)(y - ty) * tile + (x - tx)) * px], &data[((size_t)y * w + x) * px], px);
            if (TIFFWriteTile(t, buffer.data(), (uint32_t)tx, (uint32_t)ty, 0, 0) < 0) {
                TIFFClose(t);
                return false;
            }
        }
    TIFFClose(t);
    return true;
}

static bool readBack(const std::string &path, const Layout &l, int w, int h, std::vector<unsigned char> &out) {
    CTiffImageInput input;
    CImageInfo info;
    if (!input.open(path.c_str(), info))
        return false;
    if (info.width != w || info.height != h || info.numChannels != l.ns || info.bitsPerSample != l.bits)
        return false;
    out.assign((size_t)w * h * l.ns * (l.bits / 8), 0xCD); // a sentinel: a pixel the read does not write stays 0xCD
    const bool ok = input.readImage(out.data());
    input.close();
    return ok;
}

int main() {
    RiBegin(RI_NULL);

    const char *tmp = getenv("TMPDIR");
    const std::string dir = std::string(tmp != NULL ? tmp : "/tmp") + "/orender_tiled_read_" + std::to_string((long)getpid());
    if (system((std::string("mkdir -p \"") + dir + "\"").c_str()) != 0)
        return 2;

    const Layout layouts[] = {
        {8, SAMPLEFORMAT_UINT, 1, "8-bit, 1 sample"},   {8, SAMPLEFORMAT_UINT, 3, "8-bit, 3 samples"},     {16, SAMPLEFORMAT_UINT, 1, "16-bit, 1 sample"},
        {16, SAMPLEFORMAT_UINT, 4, "16-bit, 4 samples"}, {32, SAMPLEFORMAT_UINT, 1, "32-bit unsigned, 1 sample"}, {32, SAMPLEFORMAT_IEEEFP, 1, "float, 1 sample (a depth file)"},
        {32, SAMPLEFORMAT_IEEEFP, 3, "float, 3 samples"}, {32, SAMPLEFORMAT_IEEEFP, 4, "float, 4 samples"},
    };
    // sizes: a partial edge tile on both axes, one exact tile, a single row, a width that is not a multiple of the tile
    const int sizes[][2] = {{70, 45}, {32, 32}, {64, 17}, {33, 1}, {1, 40}};
    const int compressions[] = {COMPRESSION_LZW, COMPRESSION_NONE};

    int cases = 0;
    for (const Layout &l : layouts)
        for (const auto &s : sizes)
            for (int compression : compressions)
                for (int tile : {16, 32}) {
                    const int w = s[0], h = s[1];
                    const std::string what = std::string(l.name) + " " + std::to_string(w) + "x" + std::to_string(h) + (compression == COMPRESSION_LZW ? " LZW" : " raw") +
                                             " tile " + std::to_string(tile);
                    const std::vector<unsigned char> data = pattern(l, w, h);
                    const std::string strips = dir + "/strips.tif", tiles = dir + "/tiles.tif";
                    if (!writeStrips(strips, l, w, h, data, compression) || !writeTiles(tiles, l, w, h, data, compression, tile)) {
                        fprintf(stderr, "  the fixtures could not be written: %s\n", what.c_str());
                        return 2;
                    }
                    std::vector<unsigned char> fromStrips, fromTiles;
                    const bool okStrips = readBack(strips, l, w, h, fromStrips);
                    const bool okTiles = readBack(tiles, l, w, h, fromTiles);
                    ++cases;
                    CHECK(okStrips, "the strip file reads: %s", what.c_str());
                    CHECK(okStrips && fromStrips == data, "the strip read equals the data: %s", what.c_str());
                    CHECK(okTiles, "the tiled file reads: %s", what.c_str());
                    CHECK(okTiles && fromTiles == data, "the tiled read equals the data: %s", what.c_str());
                    CHECK(okStrips && okTiles && fromTiles == fromStrips, "the tiled read equals the strip read: %s", what.c_str());
                }

    const int removed = system((std::string("rm -rf \"") + dir + "\"").c_str());
    (void)removed;
    RiEnd();
    printf("ImageInput_TiledTiffRead: %d cases, %d failed check(s)\n", cases, failures);
    return failures == 0 ? 0 : 1;
}
