/**
 * tests/shadow/tiff_strip_copy.cpp
 *
 * Shadow060_makeshadow_256 helper (spec 060, Phase 8, T118, research Q4/M6): rewrites directory 0 of a TIFF (tiled or strips) as an uncompressed strip TIFF
 * with the same size, samples, format and Pixar matrices, using libtiff only (not tiffcp, not the renderer's reader). MakeShadow of the strip copy is the
 * reference the map made from the tiled file is compared with, byte for byte.
 *
 * Usage: tiff_strip_copy <in.tif> <out.tif>
 */

#include <tiffio.h>

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

int main(int argc, char **argv) {
    if (argc != 3) {
        fprintf(stderr, "usage: %s <in.tif> <out.tif>\n", argv[0]);
        return 2;
    }
    TIFF *in = TIFFOpen(argv[1], "r");
    if (in == NULL) {
        fprintf(stderr, "cannot open %s\n", argv[1]);
        return 2;
    }
    uint32_t w = 0, h = 0;
    uint16_t spp = 1, bps = 8, format = SAMPLEFORMAT_UINT, photometric = PHOTOMETRIC_MINISBLACK, planar = PLANARCONFIG_CONTIG;
    TIFFGetField(in, TIFFTAG_IMAGEWIDTH, &w);
    TIFFGetField(in, TIFFTAG_IMAGELENGTH, &h);
    TIFFGetFieldDefaulted(in, TIFFTAG_SAMPLESPERPIXEL, &spp);
    TIFFGetFieldDefaulted(in, TIFFTAG_BITSPERSAMPLE, &bps);
    TIFFGetFieldDefaulted(in, TIFFTAG_SAMPLEFORMAT, &format);
    TIFFGetFieldDefaulted(in, TIFFTAG_PHOTOMETRIC, &photometric);
    TIFFGetFieldDefaulted(in, TIFFTAG_PLANARCONFIG, &planar);
    if (planar != PLANARCONFIG_CONTIG) {
        fprintf(stderr, "only contiguous samples are copied\n");
        return 2;
    }
    const size_t pixel = (size_t)spp * (bps / 8);
    std::vector<unsigned char> image((size_t)w * h * pixel);

    if (TIFFIsTiled(in)) {
        uint32_t tw = 0, th = 0;
        TIFFGetField(in, TIFFTAG_TILEWIDTH, &tw);
        TIFFGetField(in, TIFFTAG_TILELENGTH, &th);
        std::vector<unsigned char> tile(TIFFTileSize(in));
        for (uint32_t y = 0; y < h; y += th)
            for (uint32_t x = 0; x < w; x += tw) {
                if (TIFFReadTile(in, tile.data(), x, y, 0, 0) < 0) {
                    fprintf(stderr, "cannot read the tile at %u, %u\n", x, y);
                    return 2;
                }
                for (uint32_t ty = 0; ty < th && y + ty < h; ++ty)
                    for (uint32_t tx = 0; tx < tw && x + tx < w; ++tx)
                        memcpy(&image[((size_t)(y + ty) * w + (x + tx)) * pixel], &tile[((size_t)ty * tw + tx) * pixel], pixel);
            }
    }
    else {
        for (uint32_t y = 0; y < h; ++y)
            if (TIFFReadScanline(in, &image[(size_t)y * w * pixel], y, 0) < 0) {
                fprintf(stderr, "cannot read scanline %u\n", y);
                return 2;
            }
    }

    TIFF *out = TIFFOpen(argv[2], "w");
    if (out == NULL) {
        fprintf(stderr, "cannot write %s\n", argv[2]);
        return 2;
    }
    TIFFSetField(out, TIFFTAG_IMAGEWIDTH, w);
    TIFFSetField(out, TIFFTAG_IMAGELENGTH, h);
    TIFFSetField(out, TIFFTAG_SAMPLESPERPIXEL, spp);
    TIFFSetField(out, TIFFTAG_BITSPERSAMPLE, bps);
    TIFFSetField(out, TIFFTAG_SAMPLEFORMAT, format);
    TIFFSetField(out, TIFFTAG_PHOTOMETRIC, photometric);
    TIFFSetField(out, TIFFTAG_PLANARCONFIG, PLANARCONFIG_CONTIG);
    TIFFSetField(out, TIFFTAG_COMPRESSION, COMPRESSION_NONE);
    TIFFSetField(out, TIFFTAG_ROWSPERSTRIP, (uint32_t)8);
    float *matrix = NULL;
    if (TIFFGetField(in, TIFFTAG_PIXAR_MATRIX_WORLDTOSCREEN, &matrix) == 1 && matrix != NULL)
        TIFFSetField(out, TIFFTAG_PIXAR_MATRIX_WORLDTOSCREEN, matrix);
    matrix = NULL;
    if (TIFFGetField(in, TIFFTAG_PIXAR_MATRIX_WORLDTOCAMERA, &matrix) == 1 && matrix != NULL)
        TIFFSetField(out, TIFFTAG_PIXAR_MATRIX_WORLDTOCAMERA, matrix);
    for (uint32_t y = 0; y < h; ++y)
        if (TIFFWriteScanline(out, &image[(size_t)y * w * pixel], y, 0) < 0) {
            fprintf(stderr, "cannot write scanline %u\n", y);
            return 2;
        }
    TIFFClose(out);
    TIFFClose(in);
    return 0;
}
