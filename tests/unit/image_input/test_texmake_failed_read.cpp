/**
 * tests/unit/image_input/test_texmake_failed_read.cpp
 *
 * Texmake_FailedReadWritesNothing (spec 060, Phase 8, T119, FR-027, research R11): a source image that opens but cannot be read (here a TIFF whose strip
 * offset points past the end of the file) is a failed read in every bake otexmake reaches (a texture, a shadow map, a latitude-longitude environment):
 * the bake says so once ("Failed to read the source image") and writes no output file, where it used to bake whatever the unread buffer held. The
 * exit status of otexmake is not asserted: it is GitHub #174 (exit 0 for an undecodable source), named and left open by decision D6.
 *
 * Usage: test_texmake_failed_read <otexmake>
 */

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

// One strip of 16 x 16 8-bit samples, uncompressed
static bool writeSource(const std::string &path, bool corrupt) {
    TIFF *t = TIFFOpen(path.c_str(), "w");
    if (t == NULL)
        return false;
    TIFFSetField(t, TIFFTAG_IMAGEWIDTH, (uint32_t)16);
    TIFFSetField(t, TIFFTAG_IMAGELENGTH, (uint32_t)16);
    TIFFSetField(t, TIFFTAG_PLANARCONFIG, PLANARCONFIG_CONTIG);
    TIFFSetField(t, TIFFTAG_BITSPERSAMPLE, (uint16_t)8);
    TIFFSetField(t, TIFFTAG_SAMPLESPERPIXEL, (uint16_t)1);
    TIFFSetField(t, TIFFTAG_PHOTOMETRIC, PHOTOMETRIC_MINISBLACK);
    TIFFSetField(t, TIFFTAG_COMPRESSION, COMPRESSION_NONE);
    TIFFSetField(t, TIFFTAG_ROWSPERSTRIP, (uint32_t)16);
    unsigned char row[16];
    for (int y = 0; y < 16; ++y) {
        for (int x = 0; x < 16; ++x)
            row[x] = (unsigned char)(x * 9 + y * 5 + 40);
        TIFFWriteScanline(t, row, (uint32_t)y, 0);
    }
    TIFFClose(t);
    if (!corrupt)
        return true;

    // point the one strip past the end of the file: the directory still reads, the data does not
    FILE *f = fopen(path.c_str(), "r+b");
    if (f == NULL)
        return false;
    unsigned char head[8];
    if (fread(head, 1, 8, f) != 8 || head[0] != 'I' || head[1] != 'I') { // little endian classic TIFF only (the machines the tests run on)
        fclose(f);
        return false;
    }
    uint32_t ifd = (uint32_t)head[4] | ((uint32_t)head[5] << 8) | ((uint32_t)head[6] << 16) | ((uint32_t)head[7] << 24);
    fseek(f, (long)ifd, SEEK_SET);
    unsigned char countBytes[2];
    if (fread(countBytes, 1, 2, f) != 2) {
        fclose(f);
        return false;
    }
    const int entries = countBytes[0] | (countBytes[1] << 8);
    bool patched = false;
    for (int i = 0; i < entries && !patched; ++i) {
        unsigned char e[12];
        if (fread(e, 1, 12, f) != 12)
            break;
        const int tag = e[0] | (e[1] << 8);
        if (tag == 273) { // StripOffsets, one strip: the value is the offset itself
            const unsigned char beyond[4] = {0xF0, 0xFF, 0xFF, 0x7F};
            fseek(f, -4, SEEK_CUR);
            patched = fwrite(beyond, 1, 4, f) == 4;
        }
    }
    fclose(f);
    return patched;
}

static std::string slurp(const std::string &path) {
    std::string text;
    if (FILE *f = fopen(path.c_str(), "rb")) {
        char buf[4096];
        size_t n;
        while ((n = fread(buf, 1, sizeof(buf), f)) > 0)
            text.append(buf, n);
        fclose(f);
    }
    return text;
}

static int count(const std::string &text, const std::string &needle) {
    int n = 0;
    for (size_t at = text.find(needle); at != std::string::npos; at = text.find(needle, at + needle.size()))
        ++n;
    return n;
}

static bool exists(const std::string &path) {
    return access(path.c_str(), F_OK) == 0;
}

int main(int argc, char **argv) {
    if (argc < 2) {
        fprintf(stderr, "usage: %s <otexmake>\n", argv[0]);
        return 2;
    }
    const std::string otexmake = argv[1];
    const char *tmp = getenv("TMPDIR");
    const std::string dir = std::string(tmp != NULL ? tmp : "/tmp") + "/orender_failed_read_" + std::to_string((long)getpid());
    if (system((std::string("mkdir -p \"") + dir + "\"").c_str()) != 0)
        return 2;

    const std::string bad = dir + "/unreadable.tif", good = dir + "/readable.tif";
    if (!writeSource(bad, true) || !writeSource(good, false)) {
        fprintf(stderr, "  the sources could not be written\n");
        return 2;
    }

    struct {
            const char *what;
            const char *flag;
    } modes[] = {{"a texture", ""}, {"a shadow map", "-shadow"}, {"a latitude-longitude environment", "-envlatl"}};
    for (const auto &m : modes) {
        const std::string outBad = dir + "/bad_out.tex", outGood = dir + "/good_out.tex", log = dir + "/log.txt", logGood = dir + "/log_good.txt";
        remove(outBad.c_str());
        remove(outGood.c_str());
        const std::string cmd = "\"" + otexmake + "\" " + m.flag + " \"" + bad + "\" \"" + outBad + "\" > \"" + log + "\" 2>&1";
        const int rc = system(cmd.c_str());
        (void)rc; // the exit status is GitHub #174
        const std::string text = slurp(log);
        CHECK(!exists(outBad), "%s: an unreadable source writes no output file", m.what);
        CHECK(count(text, "Failed to read the source image") == 1, "%s: the failed read is reported once, got %d\n%s", m.what,
              count(text, "Failed to read the source image"), text.c_str());

        // the control: the same data with an intact strip bakes
        const std::string cmdGood = "\"" + otexmake + "\" " + m.flag + " \"" + good + "\" \"" + outGood + "\" > \"" + logGood + "\" 2>&1";
        const int rcGood = system(cmdGood.c_str());
        (void)rcGood;
        CHECK(exists(outGood), "%s: the readable control bakes\n%s", m.what, slurp(logGood).c_str());
        CHECK(count(slurp(logGood), "Failed to read the source image") == 0, "%s: the control reports no failed read", m.what);
    }

    const int removed = system((std::string("rm -rf \"") + dir + "\"").c_str());
    (void)removed;
    printf("Texmake_FailedReadWritesNothing: %d failed check(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
