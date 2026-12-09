/**
 * tests/unit/texture_tile/test_texture_system_families.cpp
 *
 * TextureSystem_FamiliesByKind (spec 060, Phase 8, T119, FR-026, research R10, GitHub #104): the texture system keeps one name family per kind. One file
 * name used by texture() and by shadow()/environment() holds one object of each kind, in either order; a name that cannot give the kind asked for is the
 * existing "Failed open ..." error with a substitute of that kind (never the other kind's object); textureinfo() (Info) searches the environments, then
 * the textures, and a load it makes goes into the family of what it loaded.
 *
 * The file the two kinds share is a shadow map made by this test with makeSideEnvironment() from a depth image it writes (a shadow map is both an
 * environment, which is what shadow() reads, and a baked texture); the file only a texture can be is the suite's concurrency_rgb.tex.
 *
 * Red on the starting tree: one family, so the second kind of a name gets the object the first one cached.
 */

#include "texture_system_test_doubles.h"

#include "ri.h"
#include "texmake.h"

#include <tiffio.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <unistd.h>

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

// A 32 x 32 one-channel float depth image with the matrices a depth display writes
static bool writeDepth(const std::string &path) {
    TIFF *t = TIFFOpen(path.c_str(), "w");
    if (t == NULL)
        return false;
    TIFFSetField(t, TIFFTAG_IMAGEWIDTH, (uint32_t)32);
    TIFFSetField(t, TIFFTAG_IMAGELENGTH, (uint32_t)32);
    TIFFSetField(t, TIFFTAG_PLANARCONFIG, PLANARCONFIG_CONTIG);
    TIFFSetField(t, TIFFTAG_BITSPERSAMPLE, (uint16_t)32);
    TIFFSetField(t, TIFFTAG_SAMPLEFORMAT, (uint16_t)SAMPLEFORMAT_IEEEFP);
    TIFFSetField(t, TIFFTAG_SAMPLESPERPIXEL, (uint16_t)1);
    TIFFSetField(t, TIFFTAG_PHOTOMETRIC, PHOTOMETRIC_MINISBLACK);
    TIFFSetField(t, TIFFTAG_COMPRESSION, COMPRESSION_NONE);
    TIFFSetField(t, TIFFTAG_ROWSPERSTRIP, (uint32_t)8);
    float identity[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    TIFFSetField(t, TIFFTAG_PIXAR_MATRIX_WORLDTOSCREEN, identity);
    TIFFSetField(t, TIFFTAG_PIXAR_MATRIX_WORLDTOCAMERA, identity);
    float row[32];
    for (int y = 0; y < 32; ++y) {
        for (int x = 0; x < 32; ++x)
            row[x] = 1.0f + (float)(x + y) * 0.01f;
        TIFFWriteScanline(t, row, (uint32_t)y, 0);
    }
    TIFFClose(t);
    return true;
}

static const char *typeOf(CTextureSystem *system, TextureHandle *handle, TextureInfo &info) {
    system->describe(handle, info);
    return info.type != NULL ? info.type : "";
}

int main() {
    RiBegin(RI_NULL);

    const char *fixtures = getenv("TEXTURE_TILE_FIXTURES_DIR");
    const char *tmp = getenv("TMPDIR");
    const std::string dir = std::string(tmp != NULL ? tmp : "/tmp") + "/orender_families_" + std::to_string((long)getpid());
    if (system((std::string("mkdir -p \"") + dir + "\"").c_str()) != 0)
        return 2;

    CDirectoryResolver directories({dir, fixtures != NULL ? fixtures : "tests/unit/texture_tile/fixtures"});
    CCountingDiagnostics diagnostics;
    CDiagnosticSink *previous = installDiagnosticSink(&diagnostics);

    // the shared file: a shadow map made from a depth image
    if (!writeDepth(dir + "/depth.tif")) {
        fprintf(stderr, "  the depth image could not be written\n");
        return 2;
    }
    makeSideEnvironment("depth.tif", (dir + "/shared.sm").c_str(), &directories, RI_CLAMP, RI_CLAMP, RiBoxFilter, 1, 1, 0, NULL, NULL, TRUE);
    CHECK(osFileExists((dir + "/shared.sm").c_str()), "the shadow map is made");
    CHECK(diagnostics.total() == 0, "making the map reports nothing, got %d: %s", diagnostics.total(), diagnostics.lastMessage().c_str());
    diagnostics.reset();

    // --- one name, both kinds, in both orders
    for (int order = 0; order < 2; ++order) {
        CTextureSystem *system = createTextureSystem(testSystemSettings(&directories, 1));
        TextureHandle *asTexture, *asEnvironment;
        if (order == 0) {
            asTexture = system->handle("shared.sm", ETextureKind::Texture);
            asEnvironment = system->handle("shared.sm", ETextureKind::Environment);
        }
        else {
            asEnvironment = system->handle("shared.sm", ETextureKind::Environment);
            asTexture = system->handle("shared.sm", ETextureKind::Texture);
        }
        CHECK(asTexture != NULL && asEnvironment != NULL, "order %d: both kinds give an object", order);
        CHECK(asTexture != asEnvironment, "order %d: the texture and the environment of one name are two objects", order);
        CHECK(diagnostics.total() == 0, "order %d: no report for a name that gives both kinds, got %d: %s", order, diagnostics.total(), diagnostics.lastMessage().c_str());
        TextureInfo environmentInfo;
        CHECK(strcmp(typeOf(system, asEnvironment, environmentInfo), "shadow") == 0, "order %d: the environment is the shadow map (textureinfo type \"shadow\"), got \"%s\"",
              order, environmentInfo.type != NULL ? environmentInfo.type : "(null)");
        // each is cached in its own family
        CHECK(system->handle("shared.sm", ETextureKind::Texture) == asTexture, "order %d: the texture is cached", order);
        CHECK(system->handle("shared.sm", ETextureKind::Environment) == asEnvironment, "order %d: the environment is cached", order);
        // textureinfo() searches the environments first
        CHECK(system->handle("shared.sm", ETextureKind::Info) == asEnvironment, "order %d: Info answers the environment of the name", order);
        CHECK(diagnostics.total() == 0, "order %d: nothing was reported, got %d", order, diagnostics.total());
        delete system;
        diagnostics.reset();
    }

    // --- a name that cannot give the kind asked for: the existing error, with a substitute of that kind
    {
        CTextureSystem *system = createTextureSystem(testSystemSettings(&directories, 1));
        TextureHandle *texture = system->handle("concurrency_rgb.tex", ETextureKind::Texture);
        CHECK(texture != NULL && diagnostics.noFile() == 0, "a baked texture is a texture, with no report");
        TextureHandle *environment = system->handle("concurrency_rgb.tex", ETextureKind::Environment);
        CHECK(environment != NULL, "a texture file asked for as an environment still answers (a substitute)");
        CHECK(environment != texture, "and the substitute is not the texture");
        CHECK(diagnostics.noFile() == 1, "after one \"Failed open environment\" error, got %d: %s", diagnostics.noFile(), diagnostics.lastMessage().c_str());
        CHECK(system->handle("concurrency_rgb.tex", ETextureKind::Texture) == texture, "the texture is still the texture");
        CHECK(system->handle("concurrency_rgb.tex", ETextureKind::Environment) == environment, "and the substitute is cached, the error not repeated");
        CHECK(diagnostics.noFile() == 1, "still one error, got %d", diagnostics.noFile());
        delete system;
        diagnostics.reset();
    }

    // --- Info inserts into the family of what it loaded
    {
        CTextureSystem *system = createTextureSystem(testSystemSettings(&directories, 1));
        TextureHandle *info = system->handle("concurrency_rgb.tex", ETextureKind::Info); // an environment attempt fails, a texture loads
        CHECK(info != NULL, "Info finds a texture");
        CHECK(system->handle("concurrency_rgb.tex", ETextureKind::Texture) == info, "and a later texture() gets that same object (the texture family)");
        TextureHandle *shared = system->handle("shared.sm", ETextureKind::Info); // an environment loads
        CHECK(shared != NULL, "Info finds a shadow map");
        TextureInfo sharedInfo;
        CHECK(strcmp(typeOf(system, shared, sharedInfo), "shadow") == 0, "as the environment (type \"shadow\")");
        CHECK(system->handle("shared.sm", ETextureKind::Environment) == shared, "and a later shadow() gets that same object (the environment family)");
        TextureHandle *again = system->handle("shared.sm", ETextureKind::Texture);
        CHECK(again != NULL && again != shared, "the same name as a texture is another object");
        delete system;
        diagnostics.reset();
    }

    installDiagnosticSink(previous);
    const int removed = system((std::string("rm -rf \"") + dir + "\"").c_str());
    (void)removed;
    RiEnd();
    printf("TextureSystem_FamiliesByKind: %d failed check(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
