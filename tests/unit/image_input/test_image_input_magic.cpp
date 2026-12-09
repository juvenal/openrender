/**
 * tests/unit/image_input/test_image_input_magic.cpp
 *
 * ImageInput_TiffMagicByContent (spec 060, Phase 8, T119, FR-028, research R11, GitHub #265): createImageInput() recognises a TIFF by its first bytes
 * (classic little and big endian, BigTIFF little and big endian) when the suffix is one the table does not know, so a depth file written under a
 * customary name (spot-depth.z) is read; a suffix the table knows is never second-guessed (a PNG under .tif stays an ordinary TIFF read error, a TIFF
 * under .png an ordinary PNG one); and a file that is no recognisable image keeps the refusal (nullptr), the JPEG, TGA, BMP and WebP files of the
 * imageio refusal fixtures (fmt.jpg, fmt.tga, fmt.bmp, fmt.webp) among them.
 *
 * Red on the starting tree: the table has no content test (an unknown suffix is nullptr whatever the file holds).
 */

#include "imageInputPng.h"
#include "imageInputTiff.h"
#include "ri.h"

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

static std::string dir;

static std::string writeFile(const char *name, const std::vector<unsigned char> &bytes) {
    const std::string path = dir + "/" + name;
    if (FILE *f = fopen(path.c_str(), "wb")) {
        if (!bytes.empty())
            fwrite(bytes.data(), 1, bytes.size(), f);
        fclose(f);
    }
    return path;
}

static std::vector<unsigned char> bytesOf(const char *text, size_t n) {
    return std::vector<unsigned char>(text, text + n);
}

static std::vector<unsigned char> padded(std::vector<unsigned char> v, size_t n) {
    v.resize(n, 0);
    return v;
}

static std::vector<unsigned char> readAll(const std::string &path) {
    std::vector<unsigned char> v;
    if (FILE *f = fopen(path.c_str(), "rb")) {
        unsigned char buf[4096];
        size_t n;
        while ((n = fread(buf, 1, sizeof(buf), f)) > 0)
            v.insert(v.end(), buf, buf + n);
        fclose(f);
    }
    return v;
}

static bool isTiff(CImageInput *in) {
    return dynamic_cast<CTiffImageInput *>(in) != NULL;
}

int main() {
    RiBegin(RI_NULL);

    const char *tmp = getenv("TMPDIR");
    dir = std::string(tmp != NULL ? tmp : "/tmp") + "/orender_tiff_magic_" + std::to_string((long)getpid());
    if (system((std::string("mkdir -p \"") + dir + "\"").c_str()) != 0)
        return 2;
    const char *fixtures = getenv("IMAGE_INPUT_FIXTURES_DIR");
    const std::string tiny = std::string(fixtures != NULL ? fixtures : "tests/unit/image_input/fixtures") + "/tiny_rgb.tif";

    // the four TIFF headers, under suffixes the table does not know (and none): TIFF
    struct {
            const char *what;
            std::vector<unsigned char> head;
    } magics[] = {
        {"classic little endian (II*)", padded({'I', 'I', 0x2A, 0x00}, 16)},
        {"classic big endian (MM*)", padded({'M', 'M', 0x00, 0x2A}, 16)},
        {"BigTIFF little endian (II+)", padded({'I', 'I', 0x2B, 0x00, 0x08, 0x00, 0x00, 0x00}, 32)},
        {"BigTIFF big endian (MM+)", padded({'M', 'M', 0x00, 0x2B, 0x00, 0x08, 0x00, 0x00}, 32)},
    };
    for (const auto &m : magics)
        for (const char *name : {"depth.z", "spot-depth.dat", "depth", "depth.zfile", "DEPTH.TIFFX"}) {
            const std::string path = writeFile(name, m.head);
            CImageInput *in = createImageInput(path.c_str());
            CHECK(in != NULL && isTiff(in), "%s under the name %s is a TIFF", m.what, name);
            delete in;
        }

    // a whole TIFF under an unknown suffix reads
    {
        const std::string path = writeFile("spot-depth.z", readAll(tiny));
        CImageInput *in = createImageInput(path.c_str());
        CHECK(in != NULL && isTiff(in), "a whole TIFF under .z is a TIFF input");
        CImageInfo info;
        const bool opened = in != NULL && in->open(path.c_str(), info);
        CHECK(opened && info.width == 4 && info.height == 4 && info.numChannels == 3, "and it opens");
        std::vector<unsigned char> pixels(4 * 4 * 3);
        CHECK(opened && in->readImage(pixels.data()), "and reads");
        if (in != NULL)
            in->close();
        delete in;
    }

    // a suffix the table knows is never second-guessed
    {
        const std::string path = writeFile("png-as.tif", padded({0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A}, 64));
        CImageInput *in = createImageInput(path.c_str());
        CHECK(in != NULL && isTiff(in), "a PNG under .tif is still the TIFF input (no second-guessing)");
        CImageInfo info;
        CHECK(in != NULL && !in->open(path.c_str(), info), "and it is an ordinary read error, not an image");
        delete in;

        const std::string path2 = writeFile("tiff-as.png", readAll(tiny));
        CImageInput *in2 = createImageInput(path2.c_str());
        CHECK(in2 != NULL && dynamic_cast<CPngImageInput *>(in2) != NULL, "a TIFF under .png is still the PNG input");
        CImageInfo info2;
        CHECK(in2 != NULL && !in2->open(path2.c_str(), info2), "and it is an ordinary read error, not an image");
        delete in2;
    }

    // no recognisable image: the refusal
    struct {
            const char *name;
            std::vector<unsigned char> bytes;
    } refused[] = {
        {"fmt.jpg", padded({0xFF, 0xD8, 0xFF, 0xE0, 0x00, 0x10, 'J', 'F', 'I', 'F'}, 64)},
        {"fmt.tga", padded({0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x04, 0x00, 0x04, 0x00, 0x18, 0x20}, 64)},
        {"fmt.bmp", padded({'B', 'M', 0x46, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x36, 0x00}, 64)},
        {"fmt.webp", padded(bytesOf("RIFF\x24\x00\x00\x00WEBPVP8 ", 16), 64)},
        {"notes.z", bytesOf("this is not an image at all\n", 28)},
        {"empty.z", {}},
        {"three.z", {'I', 'I', '*'}},
        {"almost.z", padded({'I', 'I', 0x2A, 0x01}, 16)},
        {"noext", bytesOf("plain text", 10)},
    };
    for (const auto &r : refused) {
        const std::string path = writeFile(r.name, r.bytes);
        CImageInput *in = createImageInput(path.c_str());
        CHECK(in == NULL, "%s holds no recognisable image and keeps the refusal", r.name);
        delete in;
    }
    // a name that does not exist: the refusal too (nothing to read the content of), no crash
    {
        CImageInput *in = createImageInput((dir + "/does_not_exist.z").c_str());
        CHECK(in == NULL, "a missing file under an unknown suffix is refused");
        delete in;
    }

    const int removed = system((std::string("rm -rf \"") + dir + "\"").c_str());
    (void)removed;
    RiEnd();
    printf("ImageInput_TiffMagicByContent: %d failed check(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
