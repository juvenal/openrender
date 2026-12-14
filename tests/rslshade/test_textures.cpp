// Spec 052 (libRSLShade) Phase 8, textures (US2; FR-015; SC-003; tasks T115). Small image fixtures are made by the test in a scratch directory (a
// PNG of 8 and of 16 bits with 1 to 4 channels, and a flat RGBE file for the float case), then:
//
//   file     Shade_TextureFile: the host's resolveTexture gives a path; the probe's texture() equals the engine's own lookup (the oracle, with the
//            same directory behind its texture system) bit for bit, in both formats, for every fixture
//   memory   Shade_TextureMemoryParity: the same pixels through describeImage/readImage give bit-identical texture() results to the file's (8-bit,
//            16-bit, float; 1 to 4 channels)
//   stable   Shade_TextureNameStable: a name is read once per session: changed pixels under the same name are not seen; a new name sees them, and so
//            does a new session
//   missing  Shade_TextureMissing: a texture nobody has gives the engine's substitute (the oracle's) and one record per evaluation at most (the engine says so once per name per process) and at least one over the run
//   envmem   an environment() lookup of a name the host holds in memory (O-3): one record of category TEXTURE that names
//            OR_RSLS_FEATURE_ENV_MEMORY, the call's status stays OR_STATUS_OK, and the shader sees the engine's substitute (the oracle's)
//   absurd   Shade_TextureAbsurdImage: a description with a size of 0, a product that overflows, a byte count over the limit, a channel count outside 1 to 4 or
//            an unknown sample type is refused before any allocation and before readImage: the engine's substitute, one TEXTURE record
//   throws   Shade_TextureHostThrows: describeImage, readImage or resolveTexture that throw: the substitute, one SERVICE record, no unwinding through the library
//   reuse    Shade_TextureInstanceReuse: 200 instances made and freed over one session, each reading a texture of its own name: none sees the handle an earlier
//            instance left at the same address (the engine keys its per-call-site caches by the instance's address; SEngine::retired)
//   nofiles  the library creates no file: TMPDIR and the working directory, two empty directories, are empty at the end (the disk cache is off,
//            SC-003)
//
// Usage: rslshade_test_textures <mode> --probes=<dir> --oracle-exe=<engine_oracle> --work=<scratch dir>
#include <png.h>

#include <dirent.h>

#include <cstdio>
#include <cstdlib>

#include "probe_support.h"

using namespace rslsprobe;
using namespace rslshost;

namespace {

    std::string g_probes, g_oracle, g_work;
    const uint32_t kSize = 16;

    // ---- the fixtures ----------------------------------------------------------------------------------------------------------------

    struct SFixture {
            std::string name; // the file name in the fixture directory
            OrRslsSampleType type = OR_RSLS_SAMPLE_U8;
            uint32_t channels = 3;
            std::vector<unsigned char> pixels; // native sample bytes, top row first
    };

    // A value for pixel (x, y), channel c: not constant, not symmetric
    unsigned value(uint32_t x, uint32_t y, uint32_t c, unsigned maxv) {
        return (unsigned)(((x * 37u + y * 11u + c * 71u + x * y) % 251u) * (maxv / 250u)) % (maxv + 1u);
    }

    SFixture makeFixture(const std::string &dir, OrRslsSampleType type, uint32_t channels, unsigned shift = 0) {
        SFixture f;
        f.type = type;
        f.channels = channels;
        const size_t bytes = type == OR_RSLS_SAMPLE_U8 ? 1 : type == OR_RSLS_SAMPLE_U16 ? 2
                                                                                        : 4;
        f.pixels.resize((size_t)kSize * kSize * channels * bytes);
        for (uint32_t y = 0; y < kSize; ++y)
            for (uint32_t x = 0; x < kSize; ++x)
                for (uint32_t c = 0; c < channels; ++c) {
                    unsigned char *at = &f.pixels[(((size_t)y * kSize + x) * channels + c) * bytes];
                    if (type == OR_RSLS_SAMPLE_U8) {
                        *at = (unsigned char)value(x + shift, y, c, 255);
                    }
                    else if (type == OR_RSLS_SAMPLE_U16) {
                        const uint16_t v = (uint16_t)value(x + shift, y, c, 65535);
                        std::memcpy(at, &v, 2);
                    }
                    else {
                        // multiples of 1/256 with one channel of every pixel at 0.5 or more: an RGBE file holds them exactly
                        const unsigned k = c == 0 ? 128u + value(x + shift, y, c, 127) : value(x + shift, y, c, 255);
                        const float v = (float)k / 256.0f;
                        std::memcpy(at, &v, 4);
                    }
                }
        static const char *const kinds[] = {"u8", "u16", "f32"};
        f.name = std::string("p8_") + kinds[type] + "_" + std::to_string(channels) + "ch" + (shift != 0 ? "_shifted" : "") + (type == OR_RSLS_SAMPLE_F32 ? ".hdr" : ".png");
        const std::string path = dir + "/" + f.name;
        if (type == OR_RSLS_SAMPLE_F32) {
            FILE *fp = fopen(path.c_str(), "wb");
            if (fp != nullptr) {
                fprintf(fp, "#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n\n-Y %u +X %u\n", kSize, kSize);
                for (uint32_t i = 0; i < kSize * kSize; ++i) {
                    float rgb[3];
                    std::memcpy(rgb, &f.pixels[i * 12], 12);
                    unsigned char e[4] = {(unsigned char)(rgb[0] * 256.0f), (unsigned char)(rgb[1] * 256.0f), (unsigned char)(rgb[2] * 256.0f), 128};
                    fwrite(e, 1, 4, fp);
                }
                fclose(fp);
            }
        }
        else {
            FILE *volatile fp = fopen(path.c_str(), "wb"); // volatile: read after a longjmp (GCC's -Wclobbered)
            png_structp png = png_create_write_struct(PNG_LIBPNG_VER_STRING, nullptr, nullptr, nullptr);
            png_infop info = png_create_info_struct(png);
            if (fp != nullptr && setjmp(png_jmpbuf(png)) == 0) {
                png_init_io(png, fp);
                static const int colorTypes[] = {0, PNG_COLOR_TYPE_GRAY, PNG_COLOR_TYPE_GRAY_ALPHA, PNG_COLOR_TYPE_RGB, PNG_COLOR_TYPE_RGB_ALPHA};
                png_set_IHDR(png, info, kSize, kSize, type == OR_RSLS_SAMPLE_U16 ? 16 : 8, colorTypes[channels], PNG_INTERLACE_NONE, PNG_COMPRESSION_TYPE_DEFAULT, PNG_FILTER_TYPE_DEFAULT);
                png_write_info(png, info);
                if (type == OR_RSLS_SAMPLE_U16) {
                    const uint16_t probe = 1;
                    if (*reinterpret_cast<const unsigned char *>(&probe) == 1)
                        png_set_swap(png); // the rows are native 16-bit values, the file is big endian
                }
                std::vector<png_bytep> rows(kSize);
                for (uint32_t y = 0; y < kSize; ++y)
                    rows[y] = &f.pixels[(size_t)y * kSize * channels * bytes];
                png_write_image(png, rows.data());
                png_write_end(png, nullptr);
            }
            png_destroy_write_struct(&png, &info);
            if (fp != nullptr)
                fclose(fp);
        }
        return f;
    }

    void addMemory(CHost &host, const std::string &name, const SFixture &f) {
        SImage img;
        img.info.structSize = sizeof(img.info);
        img.info.width = kSize;
        img.info.height = kSize;
        img.info.channels = f.channels;
        img.info.sampleType = f.type;
        img.pixels = f.pixels;
        host.images[name] = std::move(img);
    }

    // ---- the engine's own lookup: the oracle ---------------------------------------------------------------------------------------

    // The oracle's Ci then Oi of `probe` with the string parameter name = `texture`, over the texture directory `dir` (the file may not exist)
    bool oracleLookup(const std::string &probe, const std::string &dir, const std::string &texture, uint8_t fmt, std::vector<float> &data, const std::string &tag) {
        const std::string out = g_work + "/oracle_" + tag + ".bin";
        const std::string cmd = "\"" + g_oracle + "\" --shaders=\"" + g_probes + "\" --out=\"" + out + "\" --only=" + probe + " --shapes=grid --paramsets=default --formats=" +
                                (fmt == 2 ? "slo" : "rslo") + " --texture-dir=\"" + dir + "\" --string=name=\"" + texture + "\" > \"" + out + ".log\" 2>&1";
        if (std::system(cmd.c_str()) != 0)
            return false;
        std::vector<SOracleEntry> entries;
        if (!readOracleFile(out, entries))
            return false;
        for (const SOracleEntry &e : entries)
            if (e.record.format == fmt && e.record.shape == 1 && e.record.paramSet == 0 && e.record.status == kOracleOk) {
                data = e.data;
                return true;
            }
        return false;
    }

    // The probe over the host, on the 16 x 16 grid; Ci then Oi as the oracle writes them
    std::vector<float> facadeLookup(OrRslsSession *session, const std::string &probe, uint8_t fmt, const std::string &name, std::vector<rslstest::SRecord> *records = nullptr, float kind = 0) {
        SProbe p(session, probePath(g_probes, probe, fmt), formatOf(fmt), OR_RSLS_ROLE_SURFACE);
        std::vector<float> data;
        if (p.instance == nullptr)
            return data;
        setString(p.instance, "name", name.c_str());
        if (probe == "rsls_probe_texture")
            setFloat(p.instance, "kind", kind);
        const SOut out = evaluateBoth(session, p.instance, nullptr, makeBatch(true));
        EXPECT_MSG(out.status == OR_STATUS_OK, probe << " " << name << ": " << recordsText(out.records));
        if (records != nullptr)
            *records = out.records;
        data = out.ci;
        data.insert(data.end(), out.oi.begin(), out.oi.end());
        return data;
    }

    std::vector<SFixture> allFixtures(const std::string &dir) {
        std::vector<SFixture> v;
        for (uint32_t c = 1; c <= 4; ++c) {
            v.push_back(makeFixture(dir, OR_RSLS_SAMPLE_U8, c));
            v.push_back(makeFixture(dir, OR_RSLS_SAMPLE_U16, c));
        }
        v.push_back(makeFixture(dir, OR_RSLS_SAMPLE_F32, 3));
        return v;
    }

    bool isSubstitute(const std::vector<float> &data) {
        // a texture that was read is not the same colour everywhere; the substitute is
        for (size_t i = 3; i < data.size() / 2; i += 3)
            if (std::memcmp(&data[i], &data[0], 3 * sizeof(float)) != 0)
                return false;
        return true;
    }

    // ---- the modes -------------------------------------------------------------------------------------------------------------------

    void file(const std::string &fixtures, bool memoryToo) {
        const std::vector<SFixture> all = allFixtures(fixtures);
        for (uint8_t fmt : formats()) {
            for (const SFixture &fx : all) {
                const std::string label = fx.name + (fmt == 2 ? " .slo" : " .rslo");
                std::vector<float> engine;
                const bool haveOracle = oracleLookup("rsls_probe_texture", fixtures, fx.name, fmt, engine, std::string("tex_") + std::to_string(fmt) + "_" + fx.name);
                EXPECT_MSG(haveOracle, label << ": the oracle gave no lookup");
                EXPECT_MSG(haveOracle && !isSubstitute(engine), label << ": the engine did not read the fixture (every point is one colour)");
                // the file route
                CHost host;
                host.paths[fx.name] = fixtures + "/" + fx.name;
                OrRslsSession *session = hostSession(&host);
                if (session == nullptr)
                    return;
                const std::vector<float> viaFile = facadeLookup(session, "rsls_probe_texture", fmt, fx.name);
                EXPECT_MSG(haveOracle && sameBits(viaFile, engine), label << ": the file route differs from the engine's own lookup");
                EXPECT_MSG(host.count("resolve", fx.name) >= 1, label << ": the host's resolveTexture was not asked");
                orRslsSessionDestroy(session);
                if (!memoryToo)
                    continue;
                // the memory route: another name, the same pixels
                CHost mem;
                addMemory(mem, "mem_" + fx.name, fx);
                OrRslsSession *msession = hostSession(&mem);
                if (msession == nullptr)
                    return;
                const std::vector<float> viaMemory = facadeLookup(msession, "rsls_probe_texture", fmt, "mem_" + fx.name);
                EXPECT_MSG(!isSubstitute(viaMemory) && sameBits(viaMemory, viaFile), label << ": the memory route differs from the file route (or gave the substitute)");
                EXPECT_MSG(mem.count("describe", "mem_" + fx.name) >= 1 && mem.count("read", "mem_" + fx.name) == 1, label << ": the image was not described once and read once");
                orRslsSessionDestroy(msession);
            }
        }
    }

    void stable(const std::string &fixtures) {
        const SFixture a = makeFixture(fixtures, OR_RSLS_SAMPLE_U8, 3);
        const SFixture b = makeFixture(fixtures, OR_RSLS_SAMPLE_U8, 3, 5); // other pixels
        for (uint8_t fmt : formats()) {
            const std::string label = fmt == 2 ? " .slo" : " .rslo";
            CHost host;
            addMemory(host, "tex", a);
            OrRslsSession *session = hostSession(&host);
            if (session == nullptr)
                return;
            const std::vector<float> first = facadeLookup(session, "rsls_probe_texture", fmt, "tex");
            EXPECT_MSG(host.count("read", "tex") == 1 && !isSubstitute(first), "the first lookup read the image once" << label);
            addMemory(host, "tex", b); // the host changes the pixels under the same name
            const std::vector<float> again = facadeLookup(session, "rsls_probe_texture", fmt, "tex");
            EXPECT_MSG(sameBits(first, again) && host.count("read", "tex") == 1, "changed pixels under the same name were seen in the same session" << label);
            addMemory(host, "tex2", b);
            const std::vector<float> renamed = facadeLookup(session, "rsls_probe_texture", fmt, "tex2");
            EXPECT_MSG(!sameBits(first, renamed) && host.count("read", "tex2") == 1, "a new name did not see the new pixels" << label);
            orRslsSessionDestroy(session);
            OrRslsSession *second = hostSession(&host);
            if (second == nullptr)
                return;
            const std::vector<float> fresh = facadeLookup(second, "rsls_probe_texture", fmt, "tex");
            EXPECT_MSG(sameBits(fresh, renamed) && host.count("read", "tex") == 2, "a new session did not read the new pixels" << label);
            orRslsSessionDestroy(second);
        }
    }

    void missing(const std::string &fixtures) {
        size_t recordsOverRun = 0;
        for (uint8_t fmt : formats()) {
            const std::string label = fmt == 2 ? " .slo" : " .rslo";
            std::vector<float> engine;
            EXPECT_MSG(oracleLookup("rsls_probe_texture", fixtures, "no_such_texture.png", fmt, engine, std::string("missing_") + std::to_string(fmt)), "the oracle gave no lookup" << label);
            CHost host; // knows nothing
            OrRslsSession *session = hostSession(&host);
            if (session == nullptr)
                return;
            std::vector<rslstest::SRecord> records;
            const std::vector<float> got = facadeLookup(session, "rsls_probe_texture", fmt, "no_such_texture.png", &records);
            EXPECT_MSG(sameBits(got, engine), "a missing texture is not the engine's substitute" << label);
            // the engine says so once per name per process, whichever session or format asked first: at most one record here, at least one over the run
            const size_t named = countRecords(records, "no_such_texture.png");
            EXPECT_MSG(named <= 1, "a missing texture left " << named << " records naming it" << label);
            recordsOverRun += named;
            orRslsSessionDestroy(session);
        }
        EXPECT_MSG(recordsOverRun >= 1, "no record named the missing texture over the run");
    }

    void envmem(const std::string &fixtures) {
        const SFixture a = makeFixture(fixtures, OR_RSLS_SAMPLE_U8, 3);
        for (uint8_t fmt : formats()) {
            const std::string label = fmt == 2 ? " .slo" : " .rslo";
            std::vector<float> engine;
            EXPECT_MSG(oracleLookup("rsls_probe_environment", fixtures, "env_mem", fmt, engine, std::string("env_") + std::to_string(fmt)), "the oracle gave no lookup" << label);
            CHost host;
            addMemory(host, "env_mem", a);
            OrRslsSession *session = hostSession(&host);
            if (session == nullptr)
                return;
            SProbe p(session, probePath(g_probes, "rsls_probe_environment", fmt), formatOf(fmt), OR_RSLS_ROLE_SURFACE);
            if (p.instance != nullptr) {
                setString(p.instance, "name", "env_mem");
                const SOut out = evaluateBoth(session, p.instance, nullptr, makeBatch(true));
                EXPECT_MSG(out.status == OR_STATUS_OK, "the status of a lookup of an environment held in memory is " << (int)out.status << label);
                size_t texture = 0;
                for (const rslstest::SRecord &r : out.records)
                    if (r.category == OR_RSLS_CAT_TEXTURE && r.message.find("OR_RSLS_FEATURE_ENV_MEMORY") != std::string::npos)
                        ++texture;
                EXPECT_MSG(texture == 1, "records of category TEXTURE naming OR_RSLS_FEATURE_ENV_MEMORY: " << texture << label);
                std::vector<float> data = out.ci;
                data.insert(data.end(), out.oi.begin(), out.oi.end());
                EXPECT_MSG(sameBits(data, engine), "the shader does not see the engine's substitute" << label);
            }
            orRslsSessionDestroy(session);
        }
    }

    // A description the library must refuse before it allocates anything or calls readImage: sizes of 0, a product that overflows 32 and 64 bits, a
    // byte count above the limit, a channel count outside 1 to 4 and an unknown sample type. Each gives the engine's substitute and one record of
    // category TEXTURE naming the image; readImage is never called
    void absurd(const std::string &fixtures) {
        (void)fixtures;
        struct SCase {
                const char *label;
                uint32_t width, height, channels;
                OrRslsSampleType type;
        };
        const SCase cases[] = {
            {"width 0", 0, 8, 3, OR_RSLS_SAMPLE_U8},
            {"height 0", 8, 0, 3, OR_RSLS_SAMPLE_U8},
            {"channels 0", 8, 8, 0, OR_RSLS_SAMPLE_U8},
            {"channels 5", 8, 8, 5, OR_RSLS_SAMPLE_U8},
            {"an unknown sample type", 8, 8, 3, static_cast<OrRslsSampleType>(9)},
            {"65536 x 65536 x 4 floats (32-bit overflow)", 65536, 65536, 4, OR_RSLS_SAMPLE_F32},
            {"4294967295 x 4294967295 (64-bit product)", 0xFFFFFFFFu, 0xFFFFFFFFu, 4, OR_RSLS_SAMPLE_F32},
            {"a width that does not fit an int", 0x80000000u, 1, 1, OR_RSLS_SAMPLE_U8},
            {"32768 x 16384 x 4 bytes, over the limit", 32768, 16384, 4, OR_RSLS_SAMPLE_U8},
        };
        for (uint8_t fmt : formats()) {
            const std::string f = fmt == 2 ? " .slo" : " .rslo";
            std::vector<float> substitute;
            {
                CHost none;
                OrRslsSession *session = hostSession(&none);
                if (session == nullptr)
                    return;
                substitute = facadeLookup(session, "rsls_probe_texture", fmt, "never_described");
                orRslsSessionDestroy(session);
            }
            for (const SCase &c : cases) {
                CHost host;
                SImage img;
                img.info.structSize = sizeof(img.info);
                img.info.width = c.width;
                img.info.height = c.height;
                img.info.channels = c.channels;
                img.info.sampleType = c.type;
                // no pixels: the library must never ask for them (a readImage that ran would write past this empty buffer)
                host.images["absurd"] = img;
                OrRslsSession *session = hostSession(&host);
                if (session == nullptr)
                    return;
                std::vector<rslstest::SRecord> records;
                const std::vector<float> got = facadeLookup(session, "rsls_probe_texture", fmt, "absurd", &records);
                EXPECT_MSG(host.count("read", "absurd") == 0, std::string(c.label) + f + ": readImage was called for a description that cannot be an image");
                EXPECT_MSG(sameBits(got, substitute), std::string(c.label) + f + ": the shader does not see the engine's substitute");
                size_t texture = 0;
                for (const rslstest::SRecord &r : records)
                    if (r.category == OR_RSLS_CAT_TEXTURE && r.message.find("absurd") != std::string::npos)
                        ++texture;
                EXPECT_MSG(texture >= 1, std::string(c.label) + f + ": no OR_RSLS_CAT_TEXTURE record names the refused image");
                orRslsSessionDestroy(session);
            }
        }
    }

    // A host callback that throws: the texture is the engine's substitute, one OR_RSLS_CAT_SERVICE record, and nothing unwinds through the library
    void throwing(const std::string &fixtures) {
        const SFixture a = makeFixture(fixtures, OR_RSLS_SAMPLE_U8, 3);
        for (uint8_t fmt : formats()) {
            const std::string f = fmt == 2 ? " .slo" : " .rslo";
            std::vector<float> substitute;
            {
                CHost none;
                OrRslsSession *session = hostSession(&none);
                if (session == nullptr)
                    return;
                substitute = facadeLookup(session, "rsls_probe_texture", fmt, "never_described");
                orRslsSessionDestroy(session);
            }
            for (const char *member : {"describe", "read", "resolve"}) {
                CHost host;
                addMemory(host, "mem", a);
                host.paths["viafile"] = fixtures + "/" + a.name; // a real file the host would answer
                host.throwIn.insert(member);
                OrRslsSession *session = hostSession(&host);
                if (session == nullptr)
                    return;
                std::vector<rslstest::SRecord> records;
                const std::string name = std::string(member) == "resolve" ? "viafile" : "mem";
                const std::vector<float> got = facadeLookup(session, "rsls_probe_texture", fmt, name, &records);
                EXPECT_MSG(host.count(member) >= 1, std::string("the host's ") + member + " was never called" + f);
                EXPECT_MSG(sameBits(got, substitute), std::string("a throwing ") + member + " did not give the engine's substitute" + f);
                size_t service = 0;
                for (const rslstest::SRecord &r : records)
                    if (r.category == OR_RSLS_CAT_SERVICE && r.message.find("threw") != std::string::npos)
                        ++service;
                EXPECT_MSG(service >= 1, std::string("a throwing ") + member + " left no OR_RSLS_CAT_SERVICE record" + f);
                orRslsSessionDestroy(session);
            }
        }
    }

    // Instances are made and freed over one session while its contexts live; the engine keys caches by an instance's ADDRESS (the texture handle of a call
    // site, the bound parameter list, the shader key), and malloc reuses addresses. Each iteration makes a new instance of the probe, which reads a texture of
    // its own name whose pixels alternate between two images: it must see ITS pixels, never the handle an earlier instance left at the same address
    void reuse(const std::string &fixtures) {
        const SFixture a = makeFixture(fixtures, OR_RSLS_SAMPLE_U8, 3);
        const SFixture b = makeFixture(fixtures, OR_RSLS_SAMPLE_U8, 3, 5);
        for (uint8_t fmt : formats()) {
            const std::string f = fmt == 2 ? " .slo" : " .rslo";
            std::vector<float> refA, refB;
            {
                CHost host;
                addMemory(host, "ref", a);
                OrRslsSession *session = hostSession(&host);
                if (session == nullptr)
                    return;
                refA = facadeLookup(session, "rsls_probe_texture", fmt, "ref");
                orRslsSessionDestroy(session);
                CHost hostB;
                addMemory(hostB, "ref", b);
                session = hostSession(&hostB);
                if (session == nullptr)
                    return;
                refB = facadeLookup(session, "rsls_probe_texture", fmt, "ref");
                orRslsSessionDestroy(session);
            }
            EXPECT_MSG(!sameBits(refA, refB) && !isSubstitute(refA) && !isSubstitute(refB), "the two images do not differ for the probe" << f);
            CHost host;
            for (int i = 0; i < 200; ++i)
                addMemory(host, "t" + std::to_string(i), (i % 2) == 0 ? a : b);
            OrRslsSession *session = hostSession(&host);
            if (session == nullptr)
                return;
            // a shader loaded once; each iteration binds a new instance of it and frees the last (the address is free to be reused)
            OrRslsShader *shader = loadFile(session, probePath(g_probes, "rsls_probe_texture", fmt), formatOf(fmt));
            if (shader == nullptr) {
                orRslsSessionDestroy(session);
                return;
            }
            size_t wrong = 0;
            for (int i = 0; i < 200; ++i) {
                OrRslsInstance *in = nullptr;
                EXPECT(orRslsInstanceCreate(shader, OR_RSLS_ROLE_SURFACE, nullptr, &in, nullptr) == OR_STATUS_OK);
                if (in == nullptr)
                    break;
                setString(in, "name", ("t" + std::to_string(i)).c_str());
                const SOut out = evaluateBoth(session, in, nullptr, makeBatch(true));
                std::vector<float> got = out.ci;
                got.insert(got.end(), out.oi.begin(), out.oi.end());
                if (!sameBits(got, (i % 2) == 0 ? refA : refB))
                    ++wrong;
                orRslsInstanceRelease(in);
            }
            EXPECT_MSG(wrong == 0, wrong << " of 200 instances saw another instance's texture" << f);
            orRslsShaderRelease(shader);
            orRslsSessionDestroy(session);
        }
    }

    size_t entries(const std::string &dir) {
        size_t n = 0;
        if (DIR *d = opendir(dir.c_str())) {
            while (dirent *e = readdir(d))
                if (strcmp(e->d_name, ".") != 0 && strcmp(e->d_name, "..") != 0)
                    ++n;
            closedir(d);
        }
        return n;
    }

} // namespace

int main(int argc, char **argv) {
    initFailStream();
    if (argc < 2) {
        fprintf(failStream(), "usage: rslshade_test_textures <file|memory|stable|missing|envmem> --probes=<dir> --oracle-exe=<exe> --work=<dir>\n");
        return 2;
    }
    const std::string mode = argv[1];
    g_probes = argValue(argc, argv, "probes");
    g_oracle = argValue(argc, argv, "oracle-exe");
    g_work = argValue(argc, argv, "work");
    // the fixtures, TMPDIR and the working directory: three scratch directories; the last two stay empty (the library creates no file)
    ScopedTempDir fixtures("rslshade_fixtures");
    ScopedTempDir tmp("rslshade_tmp");
    ScopedTempDir cwd("rslshade_cwd");
    if (!fixtures.ok() || !tmp.ok() || !cwd.ok() || g_probes.empty() || g_oracle.empty() || g_work.empty()) {
        fprintf(failStream(), "no scratch directory or a missing argument\n");
        return 2;
    }
    setenv("TMPDIR", tmp.path().c_str(), 1);
    if (chdir(cwd.path().c_str()) != 0)
        return 2;
    if (mode == "file")
        file(fixtures.path(), false);
    else if (mode == "memory")
        file(fixtures.path(), true);
    else if (mode == "stable")
        stable(fixtures.path());
    else if (mode == "missing")
        missing(fixtures.path());
    else if (mode == "envmem")
        envmem(fixtures.path());
    else if (mode == "absurd")
        absurd(fixtures.path());
    else if (mode == "throws")
        throwing(fixtures.path());
    else if (mode == "reuse")
        reuse(fixtures.path());
    else {
        fprintf(failStream(), "unknown mode %s\n", mode.c_str());
        return 2;
    }
    EXPECT_MSG(entries(tmp.path()) == 0, "TMPDIR holds " << entries(tmp.path()) << " entries: the library created a file");
    EXPECT_MSG(entries(cwd.path()) == 0, "the working directory holds " << entries(cwd.path()) << " entries: the library created a file");
    return finish(mode.c_str());
}
