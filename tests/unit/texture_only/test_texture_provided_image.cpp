/**
 * tests/unit/texture_only/test_texture_provided_image.cpp
 *
 * TextureSystem_ProvidedImage (spec 052, tasks T040, change T1, FR-012, O-3).
 *
 * The shading runtime library has no files to give Texturing: its host (a shader editor) holds the pixels of a texture in
 * memory. T1 lets a texture file resolver answer a name with an image instead of a path:
 *
 *     CTextureFileResolver::provideImage(const char *name, CProvidedImage &out) const    // default body: return false
 *
 * textureLoadTexture() asks it before it asks the resolver to locate a file. When it answers, the same mip pyramid is built
 * from the provided pixels that the file route builds from the decoded file (the same size adjustment, the same 2 x 2
 * reductions, the same periodic wrap), and the lookup code after it is unchanged. So:
 *
 *   - for every source below, the texture() results of a texture system whose resolver provides the decoded pixels
 *     equal, bit for bit, those of a texture system whose resolver locates the file, over a sweep of centres (the
 *     periodic wrap included), filter widths and filter functions;
 *   - a provided image whose rows are padded (rowStride larger than the tight row) gives the same results as a tight one
 *     (the copy is stride aware);
 *   - the memory route never asks the resolver to locate a file for a name it provides, and the resolver that does not
 *     override provideImage (this test's directory resolver, which stands for the renderer's CSearchPathResolver) takes
 *     today's route: its default answers false and its locate() is called.
 *
 * The shape the test relies on (T049 defines it in textureResolver.h): CProvidedImage { CImageInfo info; const void *pixels;
 * size_t rowStride; }, pixels in the source's native sample type, row-major, rowStride bytes per row.
 *
 * Red on the starting tree: provideImage and CProvidedImage do not exist (a build failure). It was
 * written first and seen red; it is registered unconditionally since T1 landed.
 *
 *   argv[1] tests/unit/image_input/fixtures
 *   argv[2] tests/unit/texture_tile/fixtures    (nonpot_rgb.png)
 */
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "common/memory.h"
#include "common/os.h"
#include "ri/texture/imageInput.h"
#include "ri/texture/textureResolver.h"
#include "ri/texture/textureSystem.h"

namespace {

    int failures = 0;

#define CHECK(cond, ...)                                         \
    do {                                                         \
        if (!(cond)) {                                           \
            fprintf(stderr, "FAIL %s:%d: ", __FILE__, __LINE__); \
            fprintf(stderr, __VA_ARGS__);                        \
            fprintf(stderr, "\n");                               \
            failures++;                                          \
        }                                                        \
    } while (0)

    // The file route's resolver: a list of directories, no provideImage override (stands for CSearchPathResolver)
    class CDirectoryResolver : public CTextureFileResolver {
        public:
            explicit CDirectoryResolver(std::vector<std::string> dirs) : dirs_(std::move(dirs)) {}

            int locate(char *result, const char *name) const override {
                ++locateCalls;
                for (const std::string &dir : dirs_) {
                    const std::string path = dir + "/" + name;
                    if (osFileExists(path.c_str())) {
                        snprintf(result, OS_MAX_PATH_LENGTH, "%s", path.c_str());
                        return TRUE;
                    }
                }
                return FALSE;
            }

            mutable int locateCalls = 0;

        private:
            std::vector<std::string> dirs_;
    };

    // The memory route's resolver: no file at all, only provided images
    class CMemoryResolver : public CTextureFileResolver {
        public:
            struct SImage {
                    CImageInfo info;
                    std::vector<unsigned char> bytes; // rowStride * height
                    size_t rowStride = 0;
            };

            int locate(char *, const char *) const override {
                ++locateCalls;
                return FALSE; // there is no file: only provideImage can answer
            }

            bool provideImage(const char *name, CProvidedImage &out) const override {
                ++provideCalls;
                auto it = images.find(name);
                if (it == images.end())
                    return false;
                out.info = it->second.info;
                out.pixels = it->second.bytes.data();
                out.rowStride = it->second.rowStride;
                return true;
            }

            std::map<std::string, SImage> images;
            mutable int locateCalls = 0;
            mutable int provideCalls = 0;
    };

    // A decoded source: the file's own pixels, tightly packed
    struct SDecoded {
            CImageInfo info;
            std::vector<unsigned char> pixels;
    };

    bool decode(const std::string &path, SDecoded &out) {
        std::unique_ptr<CImageInput> input(createImageInput(path.c_str()));
        if (input == nullptr)
            return false;
        if (!input->open(path.c_str(), out.info))
            return false;
        const size_t bytesPerSample = out.info.bitsPerSample / 8;
        out.pixels.resize((size_t)out.info.width * out.info.height * out.info.numChannels * bytesPerSample);
        const bool ok = input->readImage(out.pixels.data());
        input->close();
        return ok;
    }

    CTextureSystem *makeSystem(const CTextureFileResolver *resolver) {
        CTextureSystemSettings settings = {};
        settings.numThreads = 1;
        settings.maxMemory = 64 * 1024 * 1024;
        settings.resolver = resolver;
        settings.diskCacheEnabled = false;
        settings.diskCacheDirectory = nullptr;
        static const matrix kIdentity = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
        memcpy(settings.toWorld, kIdentity, sizeof(matrix));
        settings.loadMutex = nullptr;
        return createTextureSystem(settings);
    }

    struct SFilter {
            const char *name;
            RtFilterFunc filter;
    };

    // The lookups: 9 centres (the last two outside [0,1], to take the periodic wrap), 4 footprint widths, 3 filters
    struct SResult {
            float rgb[3];
    };

    std::vector<SResult> sweep(CTextureSystem *system, const char *name) {
        std::vector<SResult> results;
        TextureHandle *handle = system->handle(name, ETextureKind::Texture);
        if (handle == nullptr)
            return results;
        TexturePerthread *perthread = system->perthread(0);

        static const SFilter filters[] = {{"box", RiBoxFilter}, {"gaussian", RiGaussianFilter}, {"catmull-rom", RiCatmullRomFilter}};
        static const float widths[] = {0.01f, 0.05f, 0.2f, 0.6f};
        static const float centres[][2] = {{0.1f, 0.1f}, {0.3f, 0.7f}, {0.5f, 0.5f}, {0.75f, 0.2f}, {0.9f, 0.9f}, {0.0f, 0.0f}, {0.99f, 0.01f}, {1.05f, 0.5f}, {-0.2f, 1.3f}};

        for (const SFilter &f : filters) {
            for (float w : widths) {
                for (const auto &c : centres) {
                    TextureOpt opt = {};
                    opt.filter = f.filter;
                    opt.blur = 0;
                    opt.width = opt.swidth = opt.twidth = 1;
                    opt.fill = 0;
                    opt.samples = 1;
                    opt.traceSamples = 1;
                    opt.bias = 0;
                    opt.stream = {openrender::sampling::Backend::Sobol, {0, 0}, 0};
                    const float s[4] = {c[0], c[0] + w, c[0], c[0] + w};
                    const float t[4] = {c[1], c[1], c[1] + w, c[1] + w};
                    SResult r = {{0, 0, 0}};
                    system->texture(handle, opt, perthread, s, t, r.rgb);
                    results.push_back(r);
                }
            }
        }

        // the point lookup too (no footprint)
        TextureOpt opt = {};
        opt.filter = RiBoxFilter;
        opt.fill = 0;
        opt.samples = 1;
        opt.traceSamples = 1;
        opt.stream = {openrender::sampling::Backend::Sobol, {0, 0}, 0};
        for (const auto &c : centres) {
            SResult r = {{0, 0, 0}};
            system->texturePoint(handle, opt, perthread, c[0], c[1], r.rgb);
            results.push_back(r);
        }
        return results;
    }

    struct SSource {
            const char *file;  // the file name in the directories of the resolver
            const char *label; // what it covers
    };

} // namespace

int main(int argc, char **argv) {
    if (argc < 3) {
        fprintf(stderr, "usage: %s <image_input fixtures> <texture_tile fixtures>\n", argv[0]);
        return 2;
    }
    const std::string imageInputDir = argv[1];

    // Synthesising an unbaked source decodes into the process-wide arena, which RiBegin initialises in a renderer and
    // nothing else does here
    globalArena.init();

    // The sources: 8-bit with 1, 2, 3 and 4 channels, 16-bit, a non-power-of-two size (the size adjustment), float
    // (OpenEXR builds only). The fixtures of tests/unit/image_input are tiny (a handful of pixels), so the reductions are short
    // and the periodic wrap dominates; nonpot_rgb.png is the one that is resized.
    std::vector<SSource> sources = {
        {"tiny_gray8.png", "8-bit, 1 channel"},
        {"tiny_gray_alpha8.png", "8-bit, 2 channels"},
        {"tiny_rgb8.png", "8-bit, 3 channels"},
        {"tiny_rgba8.png", "8-bit, 4 channels"},
        {"tiny_gray16.png", "16-bit, 1 channel"},
        {"nonpot_rgb.png", "8-bit, 3 channels, not a power of two"},
#ifdef HAVE_OPENEXR
        {"tiny_luminance.exr", "float, 1 channel"},
        {"tiny_rgb.exr", "float, 3 channels"},
        {"tiny_rgba.exr", "float, 4 channels"},
#endif
    };

    CDirectoryResolver fileResolver({argv[1], argv[2]});
    CMemoryResolver tightResolver, paddedResolver;
    std::vector<SSource> usable;
    std::map<std::string, bool> varying; // per source: its pixels are not all one value (a constant source gives a constant lookup whatever the route)

    for (const SSource &src : sources) {
        SDecoded decoded;
        std::string path = imageInputDir + "/" + src.file;
        if (!osFileExists(path.c_str()))
            path = std::string(argv[2]) + "/" + src.file;
        if (!decode(path, decoded)) {
            CHECK(false, "cannot decode the fixture %s (%s)", path.c_str(), src.label);
            continue;
        }
        usable.push_back(src);
        {
            // do the decoded pixels differ from one pixel to another?
            const size_t pixelBytes = (size_t)decoded.info.numChannels * (decoded.info.bitsPerSample / 8);
            bool differs = false;
            for (size_t off = pixelBytes; off + pixelBytes <= decoded.pixels.size() && !differs; off += pixelBytes)
                differs = memcmp(&decoded.pixels[off], &decoded.pixels[0], pixelBytes) != 0;
            varying[src.file] = differs;
        }
        const size_t bytesPerSample = decoded.info.bitsPerSample / 8;
        const size_t tightRow = (size_t)decoded.info.width * decoded.info.numChannels * bytesPerSample;

        // tight rows
        CMemoryResolver::SImage tight;
        tight.info = decoded.info;
        tight.rowStride = tightRow;
        tight.bytes = decoded.pixels;
        tightResolver.images[src.file] = tight;

        // padded rows: 16 bytes of 0xEE after every row, which a stride-aware copy never reads as pixels
        CMemoryResolver::SImage padded;
        padded.info = decoded.info;
        padded.rowStride = tightRow + 16;
        padded.bytes.assign(padded.rowStride * decoded.info.height, 0xEE);
        for (int y = 0; y < decoded.info.height; y++)
            memcpy(&padded.bytes[(size_t)y * padded.rowStride], &decoded.pixels[(size_t)y * tightRow], tightRow);
        paddedResolver.images[src.file] = padded;
    }
    CHECK(usable.size() == sources.size(), "only %zu of the %zu fixtures of the list were used", usable.size(), sources.size());

    // the resolver that does not override provideImage answers false by default (today's route)
    {
        CProvidedImage unused = {};
        CHECK(!fileResolver.provideImage("tiny_rgb8.png", unused), "a resolver with no override must answer false");
    }

    std::unique_ptr<CTextureSystem> fileSystem(makeSystem(&fileResolver));
    std::unique_ptr<CTextureSystem> tightSystem(makeSystem(&tightResolver));
    std::unique_ptr<CTextureSystem> paddedSystem(makeSystem(&paddedResolver));
    CHECK(fileSystem && tightSystem && paddedSystem, "createTextureSystem failed");
    if (!fileSystem || !tightSystem || !paddedSystem)
        return 1;

    int lookups = 0;
    for (const SSource &src : usable) {
        const std::vector<SResult> fromFile = sweep(fileSystem.get(), src.file);
        const std::vector<SResult> fromTight = sweep(tightSystem.get(), src.file);
        const std::vector<SResult> fromPadded = sweep(paddedSystem.get(), src.file);
        CHECK(!fromFile.empty(), "%s (%s): the file route gave no lookups", src.file, src.label);
        // Two substitutes (an unreadable file answers its substitute on both routes) would compare equal: the file route must have read a
        // real image, so its sweep is not all zero and, where the source's pixels differ, not one constant
        {
            bool anyNonZero = false, anyDifferent = false;
            for (size_t i = 0; i < fromFile.size(); i++) {
                for (int c = 0; c < 3; c++)
                    if (fromFile[i].rgb[c] != 0.0f)
                        anyNonZero = true;
                if (memcmp(fromFile[i].rgb, fromFile[0].rgb, sizeof(float) * 3) != 0)
                    anyDifferent = true;
            }
            CHECK(anyNonZero, "%s (%s): every lookup of the file route is zero: a substitute, not the image", src.file, src.label);
            if (varying[src.file])
                CHECK(anyDifferent, "%s (%s): the pixels differ but every lookup of the file route is one value", src.file, src.label);
        }
        CHECK(fromFile.size() == fromTight.size() && fromFile.size() == fromPadded.size(), "%s (%s): the sweeps differ in length", src.file, src.label);
        if (fromFile.size() != fromTight.size() || fromFile.size() != fromPadded.size())
            continue;
        int differing = 0, differingPadded = 0;
        for (size_t i = 0; i < fromFile.size(); i++) {
            if (memcmp(fromFile[i].rgb, fromTight[i].rgb, sizeof(float) * 3) != 0)
                differing++;
            if (memcmp(fromFile[i].rgb, fromPadded[i].rgb, sizeof(float) * 3) != 0)
                differingPadded++;
        }
        CHECK(differing == 0, "%s (%s): %d of %zu texture() results through the memory route differ from the file route", src.file, src.label, differing, fromFile.size());
        CHECK(differingPadded == 0, "%s (%s): %d of %zu results with padded rows differ from the file route", src.file, src.label, differingPadded, fromFile.size());
        lookups += (int)fromFile.size();

        // the same description (resolution) from both routes
        TextureInfo a = {}, b = {};
        fileSystem->describe(fileSystem->handle(src.file, ETextureKind::Texture), a);
        tightSystem->describe(tightSystem->handle(src.file, ETextureKind::Texture), b);
        CHECK(a.resolution[0] == b.resolution[0] && a.resolution[1] == b.resolution[1], "%s (%s): the resolution %gx%g differs from the file route's %gx%g", src.file, src.label, b.resolution[0], b.resolution[1], a.resolution[0], a.resolution[1]);
        CHECK(a.numChannels == b.numChannels, "%s (%s): %d channels against %d", src.file, src.label, b.numChannels, a.numChannels);
    }

    // the memory route asked the resolver to provide, and never to locate a file; the file route located
    CHECK(tightResolver.provideCalls >= (int)usable.size(), "the memory route never asked provideImage (%d calls)", tightResolver.provideCalls);
    CHECK(tightResolver.locateCalls == 0, "the memory route asked the resolver to locate a file %d times", tightResolver.locateCalls);
    CHECK(paddedResolver.locateCalls == 0, "the padded route asked the resolver to locate a file %d times", paddedResolver.locateCalls);
    CHECK(fileResolver.locateCalls >= (int)usable.size(), "the file route located %d times for %zu sources", fileResolver.locateCalls, usable.size());

    // a name the provider does not know falls through to locate() (and, there being no file, to the substitute): the provider
    // answering false is the same as having no provider
    {
        const int before = tightResolver.locateCalls;
        TextureHandle *h = tightSystem->handle("not_provided.png", ETextureKind::Texture);
        CHECK(h != nullptr, "a texture that is neither provided nor a file must still give a substitute handle");
        CHECK(tightResolver.locateCalls > before, "a name that is not provided must be located (it was not)");
    }

    fileSystem.reset();
    tightSystem.reset();
    paddedSystem.reset();
    globalArena.tini();

    if (failures != 0) {
        fprintf(stderr, "TextureSystem_ProvidedImage: %d failures\n", failures);
        return 1;
    }
    printf("TextureSystem_ProvidedImage: %zu sources, %d lookups equal bit for bit through the file route and the memory route (tight and padded rows)\n", usable.size(), lookups);
    return 0;
}
