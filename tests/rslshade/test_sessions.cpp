// Spec 052 (libRSLShade) Phase 10, independent sessions (US5; FR-026; SC-006; task T135). Two sessions with DIFFERENT hosts (a different answer to attribute(), a
// different named coordinate system, and a texture of the SAME name with different pixels) never see each other's answers:
//
//   solo     (not a test: the child) runs one host's corpus alone, in a fresh process, and writes a fingerprint per (shader, format) to --out
//   compare  Shade_Sessions: each host's corpus, run in this process one session after the other and from two threads at once, equals its solo run in a fresh
//            process, bit for bit, over the host-dependent probes and every shipped surface shader (both formats): 0 differ. Recorded as coverage of two threads
//            on this machine (the platform and the count are printed), never as "race-free"
//   churn    Shade_Sessions_Churn: sessions created, used and destroyed concurrently on several threads (the process mutex of T083 and the arena count)
//
// Usage: rslshade_test_sessions <solo A|B|compare|churn> --shaders=<test shaders> --probes=<probes> --shipped=<shipped shaders> [--out=<file>]
#include <atomic>
#include <map>
#include <thread>

#include "p10_support.h"

using namespace rslsp10;
using namespace rslshost;

namespace {

    std::string g_shaders, g_probes, g_shipped;

    SImage image(unsigned shift) {
        SImage img;
        img.info.structSize = sizeof(img.info);
        img.info.width = 16;
        img.info.height = 16;
        img.info.channels = 3;
        img.info.sampleType = OR_RSLS_SAMPLE_U8;
        img.pixels.resize(16 * 16 * 3);
        for (unsigned y = 0; y < 16; ++y)
            for (unsigned x = 0; x < 16; ++x)
                for (unsigned c = 0; c < 3; ++c)
                    img.pixels[(y * 16 + x) * 3 + c] = (unsigned char)(((x + shift) * 37u + y * 11u + c * 71u + (x + shift) * y) % 251u);
        return img;
    }

    // The two hosts: they answer the same questions differently
    void configure(CHost &host, char which) {
        const bool a = which == 'A';
        host.setFloats(OR_RSLS_SCOPE_ATTRIBUTE, "f", {a ? 2.5f : -1.5f}, OR_RSLS_VALUE_FLOAT);
        host.setFloats(OR_RSLS_SCOPE_ATTRIBUTE, "c", a ? std::vector<float>{1, 2, 3} : std::vector<float>{-4, 5, -6}, OR_RSLS_VALUE_TRIPLE);
        host.setString(OR_RSLS_SCOPE_ATTRIBUTE, "s", {a ? "hello" : "world"});
        // the same three names in the option and renderer-information scopes, with answers of their own: the .rslo half of the corpus alone (a build without
        // the JIT) must still tell the two hosts apart, so the corpus does not lean on the .slo half for its size
        host.setFloats(OR_RSLS_SCOPE_OPTION, "f", {a ? 7.25f : -3.75f}, OR_RSLS_VALUE_FLOAT);
        host.setFloats(OR_RSLS_SCOPE_OPTION, "c", a ? std::vector<float>{0.25f, 0.5f, 0.75f} : std::vector<float>{-8, 9, -10}, OR_RSLS_VALUE_TRIPLE);
        host.setString(OR_RSLS_SCOPE_OPTION, "s", {a ? "alpha" : "beta"});
        host.setFloats(OR_RSLS_SCOPE_RENDERERINFO, "f", {a ? 11.5f : -6.5f}, OR_RSLS_VALUE_FLOAT);
        host.setFloats(OR_RSLS_SCOPE_RENDERERINFO, "c", a ? std::vector<float>{3, 2, 1} : std::vector<float>{-1, -2, -3}, OR_RSLS_VALUE_TRIPLE);
        host.setString(OR_RSLS_SCOPE_RENDERERINFO, "s", {a ? "one" : "two"});
        float m[16], inv[16];
        if (a) {
            scaleTranslate(m, 2, 3, 4, 10, 20, 30);
            scaleTranslateInverse(inv, 2, 3, 4, 10, 20, 30);
        }
        else {
            scaleTranslate(m, 0.5f, 0.5f, 0.5f, -5, 0, 7);
            scaleTranslateInverse(inv, 0.5f, 0.5f, 0.5f, -5, 0, 7);
        }
        host.setMatrix("myspace", m, inv);
        host.images["tex"] = image(a ? 0 : 5); // one name, two images
    }

    struct SPrint {
            std::string key;
            uint64_t hash;
    };

    // The host-dependent probes (attribute(), option(), rendererinfo(), a named space, a texture) and the shipped surfaces: one fingerprint each (the grid, defaults; the probes with the parameters that reach the host)
    std::vector<SPrint> corpusOf(char which) {
        std::vector<SPrint> prints;
        CHost host;
        configure(host, which);
        OrRslsSession *session = hostSession(&host, nullptr, 4);
        if (session == nullptr)
            return prints;
        auto note = [&](const std::string &key, const std::vector<float> &data) {
            SHash h;
            h.add(data);
            prints.push_back({key, h.h});
        };
        for (uint8_t fmt : formats()) {
            const std::string f = fmt == 2 ? ".slo" : ".rslo";
            // attribute(), option() and rendererinfo(): a float, a triple and a string each
            for (const char *family : {"attribute", "option", "rendererinfo"}) {
                for (int kind : {0, 1, 3}) {
                    SProbe p(session, probePath(g_probes, std::string("rsls_probe_") + family, fmt), formatOf(fmt), OR_RSLS_ROLE_SURFACE);
                    if (p.instance == nullptr)
                        continue;
                    setString(p.instance, "name", kind == 0 ? "f" : kind == 1 ? "c"
                                                                              : "s");
                    setFloat(p.instance, "kind", (float)kind);
                    const bool isA = which == 'A';
                    const std::string fam = family;
                    const char *expect = fam == "attribute" ? (isA ? "hello" : "world") : fam == "option" ? (isA ? "alpha" : "beta")
                                                                                                          : (isA ? "one" : "two");
                    setString(p.instance, "expect", expect);
                    const SOut out = evaluateBoth(session, p.instance, nullptr, makeBatch(false));
                    std::vector<float> d = out.ci;
                    d.insert(d.end(), out.oi.begin(), out.oi.end());
                    note(std::string(family) + " " + std::to_string(kind) + f, d);
                }
            }
            // a host-named coordinate system
            {
                SProbe p(session, probePath(g_probes, "rsls_probe_matrix_lit", fmt), formatOf(fmt), OR_RSLS_ROLE_SURFACE);
                if (p.instance != nullptr) {
                    setFloat(p.instance, "which", 5.0f); // "myspace"
                    const SOut out = evaluateBoth(session, p.instance, nullptr, makeBatch(false));
                    note("matrix" + f, out.ci);
                }
            }
            // a texture of the same name with different pixels
            {
                SProbe p(session, probePath(g_probes, "rsls_probe_texture", fmt), formatOf(fmt), OR_RSLS_ROLE_SURFACE);
                if (p.instance != nullptr) {
                    setString(p.instance, "name", "tex");
                    const SOut out = evaluateBoth(session, p.instance, nullptr, makeBatch(true));
                    std::vector<float> d = out.ci;
                    d.insert(d.end(), out.oi.begin(), out.oi.end());
                    note("texture" + f, d);
                }
            }
        }
        // every shipped surface, defaults, both formats
        for (const std::string &name : listCompiled(g_shipped, "rslo")) {
            for (uint8_t fmt : formats()) {
                const std::string file = probePath(g_shipped, name, fmt);
                if (!std::ifstream(file).good())
                    continue;
                OrRslsShader *sh = loadFile(session, file, formatOf(fmt));
                if (sh == nullptr)
                    continue;
                if (orRslsShaderType(sh) == OR_RSLS_TYPE_SURFACE) {
                    OrStatus st = OR_STATUS_OK;
                    note(name + (fmt == 2 ? ".slo" : ".rslo"), surfaceRun(session, sh, true, &st));
                }
                orRslsShaderRelease(sh);
            }
        }
        orRslsSessionDestroy(session);
        return prints;
    }

    void writePrints(const std::string &path, const std::vector<SPrint> &prints) {
        FILE *f = fopen(path.c_str(), "w");
        if (f == nullptr)
            return;
        for (const SPrint &p : prints)
            fprintf(f, "%s\t%016llx\n", p.key.c_str(), (unsigned long long)p.hash);
        fclose(f);
    }

    std::map<std::string, uint64_t> readPrints(const std::string &path) {
        std::map<std::string, uint64_t> m;
        std::ifstream in(path);
        std::string line;
        while (std::getline(in, line)) {
            const size_t tab = line.find('\t');
            if (tab == std::string::npos)
                continue;
            m[line.substr(0, tab)] = std::stoull(line.substr(tab + 1), nullptr, 16);
        }
        return m;
    }

    size_t differing(const char *label, const std::vector<SPrint> &got, const std::map<std::string, uint64_t> &solo) {
        size_t bad = 0;
        for (const SPrint &p : got) {
            auto it = solo.find(p.key);
            if (it == solo.end() || it->second != p.hash) {
                ++bad;
                EXPECT_MSG(false, label << ": '" << p.key << "' differs from the solo run in a fresh process");
            }
        }
        EXPECT_MSG(got.size() == solo.size(), label << ": " << got.size() << " fingerprints against the solo run's " << solo.size());
        return bad;
    }

    void compare(const std::string &exe, const std::string &work) {
        // the solo runs, each in a fresh process
        for (char which : {'A', 'B'}) {
            const std::string cmd = "\"" + exe + "\" solo " + which + " --shaders=\"" + g_shaders + "\" --probes=\"" + g_probes + "\" --shipped=\"" + g_shipped + "\" --out=\"" + work + "/solo" + which + ".txt\" > \"" + work + "/solo" + which + ".log\" 2>&1";
            EXPECT_MSG(std::system(cmd.c_str()) == 0, "the solo run of host " << which << " failed");
        }
        const std::map<std::string, uint64_t> soloA = readPrints(work + "/soloA.txt"), soloB = readPrints(work + "/soloB.txt");
        EXPECT_MSG(soloA.size() >= 40 && soloB.size() >= 40, "the solo corpora are too small (" << soloA.size() << ", " << soloB.size() << ")");
        // the two hosts must differ from each other somewhere, or the test proves nothing
        size_t apart = 0;
        for (const auto &kv : soloA)
            if (soloB.count(kv.first) != 0 && soloB.at(kv.first) != kv.second)
                ++apart;
        EXPECT_MSG(apart >= 6, "the two hosts give " << apart << " different fingerprints: the corpus does not tell them apart");
        size_t bad = 0, compared = 0;
        // one after the other
        {
            const std::vector<SPrint> a = corpusOf('A'), b = corpusOf('B');
            bad += differing("serial A", a, soloA);
            bad += differing("serial B", b, soloB);
            compared += a.size() + b.size();
        }
        // from two threads at once, several rounds
        for (int round = 0; round < 3; ++round) {
            std::vector<SPrint> a, b;
            std::thread ta([&] { a = corpusOf('A'); });
            std::thread tb([&] { b = corpusOf('B'); });
            ta.join();
            tb.join();
            bad += differing("threaded A", a, soloA);
            bad += differing("threaded B", b, soloB);
            compared += a.size() + b.size();
        }
        printf("sessions: %zu fingerprints compared, %zu differ; coverage: 2 threads x 3 rounds on %s (a pass is coverage of that many threads, not a proof of absence of races)\n", compared, bad,
#if defined(__APPLE__)
               "macOS"
#else
               "Linux"
#endif
        );
        EXPECT_MSG(bad == 0, bad << " fingerprints differ");
    }

    void churn() {
        // the reference of each format, taken first on a session of its own; every churned session's result is compared with the reference of the format it used
        std::map<uint8_t, std::vector<float>> reference;
        for (uint8_t fmt : formats()) {
            OrRslsSession *s = makeSession();
            OrRslsShader *sh = loadFile(s, probePath(g_shaders, "rsls_anchor", fmt), formatOf(fmt));
            reference[fmt] = surfaceRun(s, sh);
            EXPECT_MSG(!reference[fmt].empty(), "the anchor does not run in format " << (int)fmt);
            orRslsShaderRelease(sh);
            orRslsSessionDestroy(s);
        }
        std::atomic<int> wrong{0}, rounds{0}, differ{0};
        auto work = [&](int seed) {
            for (int i = 0; i < 30; ++i) {
                OrRslsSessionDesc desc = rslstest::defaultDesc(nullptr);
                desc.seed = (uint64_t)(seed * 1000 + i);
                OrRslsSession *s = nullptr;
                if (orRslsSessionCreate(&desc, &s, nullptr) != OR_STATUS_OK) {
                    ++wrong;
                    continue;
                }
                const std::vector<uint8_t> fmts = formats();
                const uint8_t fmt = fmts[(size_t)(i + seed) % fmts.size()];
                OrRslsShader *sh = loadFile(s, probePath(g_shaders, "rsls_anchor", fmt), formatOf(fmt));
                if (sh == nullptr) {
                    ++wrong;
                }
                else {
                    const std::vector<float> got = surfaceRun(s, sh);
                    if (got.empty())
                        ++wrong;
                    else if (!sameBits(got, reference[fmt]))
                        ++differ;
                    orRslsShaderRelease(sh);
                }
                orRslsSessionDestroy(s);
                ++rounds;
            }
        };
        std::vector<std::thread> threads;
        for (int t = 0; t < 4; ++t)
            threads.emplace_back(work, t);
        for (std::thread &t : threads)
            t.join();
        printf("sessions churn: %d sessions created, used and destroyed on 4 threads, %d failures, %d differ from the per-format reference (coverage of 4 threads on this machine)\n", rounds.load(), wrong.load(), differ.load());
        EXPECT_MSG(wrong.load() == 0, wrong.load() << " sessions failed to create, load or evaluate");
        EXPECT_MSG(differ.load() == 0, differ.load() << " sessions gave a result that is not the reference of their format");
        EXPECT_MSG(rounds.load() == 120, "only " << rounds.load() << " of 120 sessions ran");
        // and the process is still usable
        for (uint8_t fmt : formats()) {
            OrRslsSession *s = makeSession();
            OrRslsShader *sh = loadFile(s, probePath(g_shaders, "rsls_anchor", fmt), formatOf(fmt));
            EXPECT(sameBits(surfaceRun(s, sh), reference[fmt]));
            orRslsShaderRelease(sh);
            orRslsSessionDestroy(s);
        }
    }

} // namespace

int main(int argc, char **argv) {
    initFailStream();
    if (argc < 2) {
        fprintf(failStream(), "usage: rslshade_test_sessions <solo A|B|compare|churn> --shaders=<dir> --probes=<dir> --shipped=<dir> [--out=<file>|--work=<dir>]\n");
        return 2;
    }
    const std::string mode = argv[1];
    g_shaders = argValue(argc, argv, "shaders");
    g_probes = argValue(argc, argv, "probes");
    g_shipped = argValue(argc, argv, "shipped");
    if (g_shaders.empty() || g_probes.empty() || g_shipped.empty()) {
        fprintf(failStream(), "a missing argument\n");
        return 2;
    }
    if (mode == "solo") {
        const char which = argc > 2 ? argv[2][0] : 'A';
        writePrints(argValue(argc, argv, "out"), corpusOf(which));
        return 0;
    }
    if (mode == "compare")
        compare(argv[0], argValue(argc, argv, "work"));
    else if (mode == "churn")
        churn();
    else {
        fprintf(failStream(), "unknown mode %s\n", mode.c_str());
        return 2;
    }
    return finish(mode.c_str());
}
