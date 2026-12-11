// Spec 052, Phase 11 (US3; T146, T148): a C++20 consumer of the INSTALLED RSLCompile.hpp and RSLShade.hpp. The same job as consume.c, through the wrappers: it
// compiles a shader from memory, loads it, answers an attribute, a named coordinate system and a texture through the host functions, runs a 16 x 16 grid and
// prints the results as text, one line per point, in the format of consume.c (so the runner compares the two programs' output with each other as well as with
// the in-tree reference). It writes no file (SC-001).
// usage: consume_cpp <rslo|slo>
#include <RSLCompile.hpp>
#include <RSLShade.hpp>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace {

    const char kSource[] =
        "surface consume_probe(string name = \"\";\n"
        "                      output varying float seen = 0;\n"
        "                      output varying point where = point(0, 0, 0);\n"
        "                      output varying color texel = color(0, 0, 0))\n"
        "{\n"
        "    float f = 0;\n"
        "    float ok = attribute(\"f\", f);\n"
        "    point q = transform(\"myspace\", \"current\", P);\n"
        "    color tx = texture(name, s, t);\n"
        "    seen = f;\n"
        "    where = q;\n"
        "    texel = tx;\n"
        "    Ci = tx * f + color(comp(q, 0), comp(q, 1), comp(q, 2));\n"
        "    Oi = color(1, 1, 1);\n"
        "    if (ok == 0)\n"
        "        Oi = color(0, 0, 0);\n"
        "}\n";

    constexpr unsigned kSide = 16;
    const float kAttribute = 2.5f;

    int fail(const char *what) {
        std::fprintf(stderr, "consume_cpp: %s\n", what);
        return 1;
    }

    float absf(float v) {
        return v < 0.0f ? -v : v;
    }

    // The run must mean something: with the attribute not found, the texture's substitute and no "myspace" the reference and the installed run would agree on
    // nothing at all. So the program fails by itself unless, at EVERY point, Oi is 1 (the attribute "f" was found), the attribute's value arrived (2.5), the named
    // system's matrix was used (where = (2x + 1, 2y + 2, 5), hand computed from scale 2 and translation (1, 2, 3) of the point (x, y, 1)), Ci is the value the
    // shader's own formula gives from them, and the texture is the host's image and not the engine's substitute (a texel in [0, 1] that varies across the grid).
    int verify(const std::vector<float> &ci, const std::vector<float> &oi, const std::vector<float> &seen, const std::vector<float> &where, const std::vector<float> &texel) {
        float lo = 2.0f, hi = -1.0f;
        for (unsigned k = 0; k < kSide * kSide; ++k) {
            const float x = static_cast<float>(k % kSide) / (kSide - 1), y = static_cast<float>(k / kSide) / (kSide - 1);
            const float expect[3] = {2.0f * x + 1.0f, 2.0f * y + 2.0f, 5.0f};
            if (oi[3 * k] != 1.0f || oi[3 * k + 1] != 1.0f || oi[3 * k + 2] != 1.0f)
                return fail("Oi is not 1: the host's attribute was not found");
            if (absf(seen[k] - 2.5f) > 1e-6f)
                return fail("the host's attribute value did not arrive (not 2.5)");
            for (unsigned c = 0; c < 3; ++c) {
                if (absf(where[3 * k + c] - expect[c]) > 1e-4f)
                    return fail("the host's named matrix was not used (where is not (2x + 1, 2y + 2, 5))");
                if (texel[3 * k + c] < 0.0f || texel[3 * k + c] > 1.0f)
                    return fail("a texel outside [0, 1]");
                if (absf(ci[3 * k + c] - (texel[3 * k + c] * 2.5f + where[3 * k + c])) > 1e-4f)
                    return fail("Ci is not the shader's formula of the attribute, the matrix and the texel");
            }
            lo = std::min(lo, texel[3 * k]);
            hi = std::max(hi, texel[3 * k]);
        }
        if (hi - lo < 0.05f)
            return fail("the texel does not vary across the grid: the host's image was not used (the engine's substitute is constant)");
        return 0;
    }

} // namespace

int main(int argc, char **argv) {
    namespace rsls = openrender::rsls;
    if (argc < 2)
        return fail("usage: consume_cpp <rslo|slo>");
    const bool slo = std::strcmp(argv[1], "slo") == 0;
    const rsls::Capabilities caps = rsls::capabilities();
    if (caps.apiVersion != OR_RSLS_API_VERSION)
        return fail("the library's API version does not match the header");
    if (slo && !caps.hasJit)
        return 3; // a build without the JIT: the runner skips the format

    // compile from memory
    openrender::rslc::Options options;
    options.format = slo ? OR_RSLC_FORMAT_SLO : OR_RSLC_FORMAT_RSLO;
    openrender::rslc::Session compiler = openrender::rslc::Session::create(options);
    if (compiler.status() != OR_STATUS_OK)
        return fail("the compiler session failed");
    openrender::rslc::Result compiled = compiler.compileMemory(std::string(kSource), "consume_probe.sl");
    const std::vector<std::byte> object = compiled.objectCopy();
    if (compiled.status() != OR_STATUS_OK || object.empty())
        return fail("the shader did not compile");

    // the library session, with the host's answers
    rsls::SessionDesc desc;
    desc.host.getAttribute = [](OrRslsScope scope, const std::string &name, OrRslsValueType expected, OrRslsValue &out) {
        out.status = OR_RSLS_NOT_FOUND;
        if (scope == OR_RSLS_SCOPE_ATTRIBUTE && name == "f") {
            if (expected != OR_RSLS_VALUE_FLOAT) {
                out.status = OR_RSLS_TYPE_MISMATCH;
                return;
            }
            out.status = OR_RSLS_FOUND;
            out.type = OR_RSLS_VALUE_FLOAT;
            out.count = 1;
            out.floats = &kAttribute;
        }
    };
    desc.host.getMatrix = [](const std::string &name, OrRslsMatrixAnswer &out) {
        out.status = OR_RSLS_NOT_FOUND;
        if (name != "myspace")
            return;
        std::memset(out.from, 0, sizeof out.from);
        std::memset(out.to, 0, sizeof out.to);
        for (int i = 0; i < 3; ++i) {
            out.from[i * 5] = 2.0f;
            out.to[i * 5] = 0.5f;
        }
        out.from[15] = out.to[15] = 1.0f;
        out.from[12] = 1.0f;
        out.from[13] = 2.0f;
        out.from[14] = 3.0f;
        out.to[12] = -0.5f;
        out.to[13] = -1.0f;
        out.to[14] = -1.5f;
        out.hasShutterClose = 0;
        out.status = OR_RSLS_FOUND;
    };
    desc.host.describeImage = [](const std::string &name, OrRslsImageInfo &out) {
        if (name != "tex")
            return false;
        out.width = 4;
        out.height = 4;
        out.channels = 3;
        out.sampleType = OR_RSLS_SAMPLE_U8;
        return true;
    };
    desc.host.readImage = [](const std::string &name, void *dest, size_t rowStride) {
        if (name != "tex")
            return false;
        auto *rows = static_cast<unsigned char *>(dest);
        for (unsigned y = 0; y < 4; ++y)
            for (unsigned x = 0; x < 4; ++x)
                for (unsigned c = 0; c < 3; ++c)
                    rows[y * rowStride + x * 3 + c] = static_cast<unsigned char>(((x + 1) * 40 + (y + 1) * 20 + c * 30) % 256);
        return true;
    };
    auto session = rsls::Session::create(desc);
    if (!session.ok())
        return fail("the session failed");

    // the version behaviour (SC-010), as the C consumer checks it
    rsls::SessionDesc plain;
    auto other = rsls::Session::create(plain);
    if (!other.ok())
        return fail("a plain session failed");

    auto shader = session->loadMemory("consume_probe", std::span<const std::byte>(object.data(), object.size()));
    if (!shader.ok())
        return fail("the shader did not load");
    auto instance = shader->instantiate(rsls::Role::Surface);
    if (!instance.ok())
        return fail("the shader did not bind");
    const std::string_view names[1] = {"tex"};
    if (!instance->set("name", std::span<const std::string_view>(names, 1)).ok())
        return fail("the parameter was refused");

    std::vector<float> P(kSide * kSide * 3), Ci(kSide * kSide * 3), Oi(kSide * kSide * 3), Seen(kSide * kSide), Where(kSide * kSide * 3), Texel(kSide * kSide * 3);
    for (unsigned j = 0; j < kSide; ++j)
        for (unsigned i = 0; i < kSide; ++i) {
            float *p = P.data() + 3 * (j * kSide + i);
            p[0] = static_cast<float>(i) / (kSide - 1);
            p[1] = static_cast<float>(j) / (kSide - 1);
            p[2] = 1.0f;
        }
    rsls::Batch batch;
    batch.shape = rsls::Shape::Grid;
    batch.numPoints = kSide * kSide;
    batch.gridU = kSide;
    batch.gridV = kSide;
    batch.P = {P, 3};
    rsls::Outputs outputs;
    outputs.Ci = Ci;
    outputs.Oi = Oi;
    outputs.extra.push_back({"seen", Seen, 1});
    outputs.extra.push_back({"where", Where, 3});
    outputs.extra.push_back({"texel", Texel, 3});
    rsls::Evaluation what;
    what.surface = &instance.value();
    if (!session->evaluate(what, batch, outputs).ok())
        return fail("the evaluation failed");
    if (verify(Ci, Oi, Seen, Where, Texel) != 0)
        return 1;

    std::printf("consume_cpp %s: %u points\n", argv[1], kSide * kSide);
    for (unsigned i = 0; i < kSide * kSide; ++i)
        std::printf("%u %.9g %.9g %.9g %.9g %.9g %.9g\n", i, static_cast<double>(Ci[3 * i]), static_cast<double>(Ci[3 * i + 1]), static_cast<double>(Ci[3 * i + 2]),
                    static_cast<double>(Oi[3 * i]), static_cast<double>(Oi[3 * i + 1]), static_cast<double>(Oi[3 * i + 2]));
    return 0;
}
