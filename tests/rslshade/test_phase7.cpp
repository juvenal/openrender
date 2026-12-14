// Spec 052 (libRSLShade) Phase 7 scenarios of US1 (tasks T093): one program, one mode per ctest entry.
//
//   rerun         Shade_ParameterRerun   (scenario 2) a set parameter changes the next run with no reload: the shader handle and the instance are
//                                        the same, the first run equals the oracle's default run and the run after the sets equals its non-default run
//   editloop      Shade_EditLoop         (scenario 3, FR-016) the same logical name loaded with changed bytes runs the new code, in both formats, and
//                                        loading the first bytes again runs the first code again (nothing is cached by name)
//   displacement  Shade_Displacement     (scenario 4) the displaced P and N equal the oracle's, in both formats
//   compileerror  Shade_CompileErrorNoLoad (scenario 5) a source with an error gives records and no object, and the runtime library is never
//                                        called for it (the program counts its calls through a wrapper)
//
//   keyrule       Shade_InstanceKeyRule  the default instance key mix(seed, content hash, role, ordinal) (FR-022): two instances of one shader draw different
//                                        random() values; the same program run twice (two sessions, the same seed) draws the same ones; an explicit
//                                        key equal to the rule's reproduces them, and any other explicit key draws others, the same each time
//   wrapper       Shade_CxxWrapperRun    the C++ wrapper (RSLShade.hpp) end to end: load, instantiate, set, evaluate a batch given as spans, equal to
//                                        the closed form of rsls_anchor; a span shorter than the points read is refused before the C call; the
//                                        handles outlive their session object and move
//
// Usage: rslshade_test_phase7 <mode> --shaders=<dir[:dir]> --oracle=<file> --sources=<dir of rsls_edit_a.sl, rsls_edit_b.sl>
#include "RSLShade.hpp"
#include "common/sampling.h"
#include "compile_support.h"
#include "facade_support.h"

using namespace rslsface;
using namespace rslstest;

namespace {

    // The calls this program makes into the runtime library, through one wrapper
    int g_runtimeCalls = 0;

    OrRslsShader *countedLoad(OrRslsSession *s, const std::string &name, const std::vector<unsigned char> &bytes, OrRslsFormat f) {
        ++g_runtimeCalls;
        return loadMemory(s, name, bytes.data(), bytes.size(), f);
    }

    const SOracleEntry *findEntry(const std::vector<SOracleEntry> &entries, const std::string &name, uint8_t format, uint8_t shape, uint8_t paramSet) {
        for (const SOracleEntry &e : entries)
            if (recordName(e.record) == name && e.record.format == format && e.record.shape == shape && e.record.paramSet == paramSet)
                return &e;
        return nullptr;
    }

    std::vector<uint8_t> formatsOfBuild() {
        std::vector<uint8_t> f = {1};
        OrRslsCapabilities caps;
        caps.structSize = sizeof(caps);
        orRslsCapabilities(&caps);
        if (caps.hasJit)
            f.push_back(2);
        return f;
    }

    void rerun(const std::string &dirs, const std::string &oraclePath) {
        std::vector<SOracleEntry> entries;
        EXPECT(readOracleFile(oraclePath, entries));
        OrRslsSession *session = makeSession();
        if (session == nullptr)
            return;
        for (uint8_t fmt : formatsOfBuild()) {
            const std::string file = findShaderFile(dirs, "rsls_surface_params", fmt == 2 ? "slo" : "rslo");
            OrRslsShader *sh = loadFile(session, file, formatOf(fmt));
            EXPECT_MSG(sh != nullptr, file << " does not load");
            if (sh == nullptr)
                continue;
            OrRslsInstance *in = instantiate(sh, OR_RSLS_ROLE_SURFACE);
            EXPECT(in != nullptr);
            if (in == nullptr)
                continue;
            const SBatch batch = makeBatch(true);
            const SOracleEntry *def = findEntry(entries, "rsls_surface_params", fmt, 1, 0);
            const SOracleEntry *non = findEntry(entries, "rsls_surface_params", fmt, 1, 1);
            EXPECT_MSG(def != nullptr && non != nullptr, "the oracle file lacks rsls_surface_params in format " << (int)fmt);
            if (def == nullptr || non == nullptr)
                continue;
            const SRun first = evaluate(session, in, false, batch);
            EXPECT(first.status == OR_STATUS_OK && sameBits(first.data, def->data));
            // the same instance, new values, no reload
            applyParameters(in, sh, true);
            const SRun second = evaluate(session, in, false, batch);
            EXPECT(second.status == OR_STATUS_OK && sameBits(second.data, non->data));
            EXPECT_MSG(!sameBits(first.data, second.data), "the set values changed nothing");
            // a single float, then a second run: only that parameter moved
            applyParameters(in, sh, false, {{"Kd", 3.0f}});
            const SRun third = evaluate(session, in, false, batch);
            EXPECT(third.status == OR_STATUS_OK && !sameBits(third.data, second.data));
            // an unknown name, a wrong type, a wrong channel count and an output are refused and change nothing
            const float one = 1.0f;
            OrRslsResult *r = nullptr;
            EXPECT(orRslsInstanceSetFloats(in, "nosuch", OR_RSLS_VAR_FLOAT, 1, 0, &one, &r) == OR_STATUS_BAD_ARGUMENT);
            EXPECT(!takeRecords(r).empty());
            EXPECT(orRslsInstanceSetFloats(in, "Kd", OR_RSLS_VAR_COLOR, 3, 0, &one, &r) == OR_STATUS_BAD_ARGUMENT);
            orRslsResultRelease(r);
            EXPECT(orRslsInstanceSetFloats(in, "result", OR_RSLS_VAR_FLOAT, 1, 0, &one, &r) == OR_STATUS_BAD_ARGUMENT); // an output parameter
            orRslsResultRelease(r);
            const SRun fourth = evaluate(session, in, false, batch);
            EXPECT(fourth.status == OR_STATUS_OK && sameBits(fourth.data, third.data));
            orRslsInstanceRelease(in);
            orRslsShaderRelease(sh);
        }
        orRslsSessionDestroy(session);
    }

    // rsls_edit_a gives Ci (0.1, 0.2, 0.3), rsls_edit_b (0.4, 0.5, 0.6): constants the test knows, not the engine's answer
    void expectConstant(OrRslsSession *session, OrRslsShader *sh, const float want[3], const char *what) {
        OrRslsInstance *in = sh != nullptr ? instantiate(sh, OR_RSLS_ROLE_SURFACE) : nullptr;
        EXPECT_MSG(in != nullptr, what << ": no instance");
        if (in == nullptr)
            return;
        const SBatch batch = makeBatch(false);
        const SRun run = evaluate(session, in, false, batch);
        EXPECT_MSG(run.status == OR_STATUS_OK, what << ": " << recordsText(run.records));
        bool ok = run.status == OR_STATUS_OK;
        for (size_t i = 0; ok && i < batch.numPoints; ++i)
            ok = memcmp(&run.data[3 * i], want, 3 * sizeof(float)) == 0;
        EXPECT_MSG(ok, what << ": Ci is not (" << want[0] << ", " << want[1] << ", " << want[2] << ")");
        orRslsInstanceRelease(in);
    }

    void editloop(const std::string &sources) {
        static const float kA[3] = {0.1f, 0.2f, 0.3f}, kB[3] = {0.4f, 0.5f, 0.6f};
        const std::string a = readText(sources + "/rsls_edit_a.sl"), b = readText(sources + "/rsls_edit_b.sl");
        EXPECT(!a.empty() && !b.empty());
        OrRslsSession *session = makeSession();
        if (session == nullptr)
            return;
        for (OrRslcFormat cf : {OR_RSLC_FORMAT_RSLO, OR_RSLC_FORMAT_SLO}) {
            if (cf == OR_RSLC_FORMAT_SLO && !hasSlo())
                continue;
            const OrRslsFormat f = cf == OR_RSLC_FORMAT_SLO ? OR_RSLS_FORMAT_SLO : OR_RSLS_FORMAT_RSLO;
            const SCompiled ca = compileSource(a, "rsls_edit", cf), cb = compileSource(b, "rsls_edit", cf);
            EXPECT(ca.status == OR_STATUS_OK && cb.status == OR_STATUS_OK && ca.bytes != cb.bytes);
            // the same logical name, three loads: a, b, a again; each one runs its own code, and the earlier handles keep theirs
            OrRslsShader *sa = loadMemory(session, "rsls_edit", ca.bytes.data(), ca.bytes.size(), f);
            expectConstant(session, sa, kA, "first load");
            OrRslsShader *sb = loadMemory(session, "rsls_edit", cb.bytes.data(), cb.bytes.size(), f);
            expectConstant(session, sb, kB, "second load, same name, changed bytes");
            OrRslsShader *sc = loadMemory(session, "rsls_edit", ca.bytes.data(), ca.bytes.size(), f);
            expectConstant(session, sc, kA, "third load, the first bytes again");
            expectConstant(session, sa, kA, "the first handle after the others");
            expectConstant(session, sb, kB, "the second handle after the third");
            EXPECT(sa != nullptr && sb != nullptr && sa != sb && sb != sc);
            EXPECT(orRslsShaderContentHash(sa) != orRslsShaderContentHash(sb) && orRslsShaderContentHash(sa) == orRslsShaderContentHash(sc));
            orRslsShaderRelease(sa);
            orRslsShaderRelease(sb);
            orRslsShaderRelease(sc);
        }
        orRslsSessionDestroy(session);
    }

    void displacement(const std::string &dirs, const std::string &oraclePath) {
        std::vector<SOracleEntry> entries;
        EXPECT(readOracleFile(oraclePath, entries));
        OrRslsSession *session = makeSession();
        if (session == nullptr)
            return;
        for (uint8_t fmt : formatsOfBuild()) {
            const std::string file = findShaderFile(dirs, "rsls_displace", fmt == 2 ? "slo" : "rslo");
            OrRslsShader *sh = loadFile(session, file, formatOf(fmt));
            EXPECT_MSG(sh != nullptr, file << " does not load");
            if (sh == nullptr)
                continue;
            EXPECT(orRslsShaderType(sh) == OR_RSLS_TYPE_DISPLACEMENT);
            for (uint8_t shape : {1, 2})
                for (uint8_t set : {0, 1}) {
                    const SOracleEntry *e = findEntry(entries, "rsls_displace", fmt, shape, set);
                    EXPECT(e != nullptr && e->record.status == kOracleOk && e->record.type == 2);
                    OrRslsInstance *in = instantiate(sh, OR_RSLS_ROLE_DISPLACEMENT);
                    if (e == nullptr || in == nullptr)
                        continue;
                    applyParameters(in, sh, set == 1);
                    const SBatch batch = makeBatch(shape == 1);
                    const SRun run = evaluate(session, in, true, batch);
                    EXPECT_MSG(run.status == OR_STATUS_OK, recordsText(run.records));
                    EXPECT_MSG(sameBits(run.data, e->data), "displaced P and N differ from the engine's (format " << (int)fmt << ", shape " << (int)shape << ", set " << (int)set << ")");
                    // the displacement moved the points: P is not the batch's P
                    EXPECT(memcmp(run.data.data(), batch.P.data(), 3 * batch.numPoints * sizeof(float)) != 0);
                    orRslsInstanceRelease(in);
                }
            orRslsShaderRelease(sh);
        }
        orRslsSessionDestroy(session);
    }

    void compileerror() {
        const std::string broken = "surface rsls_broken()\n{\n    Ci = undefined_symbol;\n    Oi = color(1, 1, 1);\n}\n";
        OrRslsSession *session = makeSession();
        if (session == nullptr)
            return;
        for (OrRslcFormat cf : {OR_RSLC_FORMAT_RSLO, OR_RSLC_FORMAT_SLO}) {
            if (cf == OR_RSLC_FORMAT_SLO && !hasSlo())
                continue;
            const SCompiled c = compileSource(broken, "rsls_broken", cf);
            EXPECT_MSG(c.status == OR_STATUS_ERROR, "status " << (int)c.status);
            EXPECT(c.numDiagnostics > 0);
            EXPECT_MSG(c.diagnostics.find("undefined_symbol") != std::string::npos, "the records do not name the symbol: " << c.diagnostics);
            EXPECT(c.bytes.empty()); // no object
            // a caller that checks the status never calls the runtime library for it
            if (c.status == OR_STATUS_OK && !c.bytes.empty())
                countedLoad(session, "rsls_broken", c.bytes, cf == OR_RSLC_FORMAT_SLO ? OR_RSLS_FORMAT_SLO : OR_RSLS_FORMAT_RSLO);
        }
        EXPECT_MSG(g_runtimeCalls == 0, "the runtime library was called " << g_runtimeCalls << " times for a compile error");
        // a good source right after the failures still loads and runs (the compiler and the runtime are both unharmed)
        const SCompiled good = compileSource("surface rsls_good()\n{\n    Ci = color(0.25, 0.5, 0.75);\n    Oi = color(1, 1, 1);\n}\n", "rsls_good", OR_RSLC_FORMAT_RSLO);
        EXPECT(good.status == OR_STATUS_OK);
        OrRslsShader *sh = countedLoad(session, "rsls_good", good.bytes, OR_RSLS_FORMAT_RSLO);
        EXPECT(sh != nullptr && g_runtimeCalls == 1);
        static const float kGood[3] = {0.25f, 0.5f, 0.75f};
        expectConstant(session, sh, kGood, "the good source");
        orRslsShaderRelease(sh);
        orRslsSessionDestroy(session);
    }

    // The default key rule: random() in rsls_presence (which = 13) is drawn from the point's key and the instance's key
    std::vector<float> drawRandom(OrRslsSession *session, OrRslsInstance *in, OrRslsShader *sh) {
        applyParameters(in, sh, false, {{"which", 13.0f}});
        SBatch batch = makeBatch(false);
        batch.sampleKey.clear(); // the engine's own mix(seed, batchId, index)
        const SRun run = evaluate(session, in, false, batch);
        EXPECT_MSG(run.status == OR_STATUS_OK, recordsText(run.records));
        return run.data;
    }

    struct SKeyRun {
            std::vector<float> first, second, explicitFirst, explicitSecond, other, otherAgain;
            uint64_t hash = 0;
    };

    // One whole program run: a fresh session with a seed, the shader loaded, two default instances, then explicit keys
    SKeyRun keyRun(const std::string &file, OrRslsFormat format) {
        SKeyRun r;
        OrRslsSessionDesc desc = defaultDesc(nullptr);
        desc.seed = 77;
        OrRslsSession *session = nullptr;
        EXPECT(orRslsSessionCreate(&desc, &session, nullptr) == OR_STATUS_OK);
        OrRslsShader *sh = loadFile(session, file, format);
        EXPECT(sh != nullptr);
        if (sh == nullptr)
            return r;
        r.hash = orRslsShaderContentHash(sh);
        OrRslsInstance *a = instantiate(sh, OR_RSLS_ROLE_SURFACE, nullptr, 0); // ordinal 0
        OrRslsInstance *b = instantiate(sh, OR_RSLS_ROLE_SURFACE, nullptr, 0); // ordinal 1
        r.first = drawRandom(session, a, sh);
        r.second = drawRandom(session, b, sh);
        // the rule's own keys, given explicitly
        using openrender::sampling::detail::mix;
        OrRslsInstance *ea = instantiate(sh, OR_RSLS_ROLE_SURFACE, nullptr, mix(77, r.hash, (uint64_t)OR_RSLS_ROLE_SURFACE, 0));
        OrRslsInstance *eb = instantiate(sh, OR_RSLS_ROLE_SURFACE, nullptr, mix(77, r.hash, (uint64_t)OR_RSLS_ROLE_SURFACE, 1));
        r.explicitFirst = drawRandom(session, ea, sh);
        r.explicitSecond = drawRandom(session, eb, sh);
        // another explicit key, twice
        OrRslsInstance *o1 = instantiate(sh, OR_RSLS_ROLE_SURFACE, nullptr, 0x123456789ABCDEFull);
        OrRslsInstance *o2 = instantiate(sh, OR_RSLS_ROLE_SURFACE, nullptr, 0x123456789ABCDEFull);
        r.other = drawRandom(session, o1, sh);
        r.otherAgain = drawRandom(session, o2, sh);
        for (OrRslsInstance *i : {a, b, ea, eb, o1, o2})
            orRslsInstanceRelease(i);
        orRslsShaderRelease(sh);
        orRslsSessionDestroy(session);
        return r;
    }

    void keyrule(const std::string &dirs) {
        for (uint8_t fmt : formatsOfBuild()) {
            const std::string file = findShaderFile(dirs, "rsls_presence", fmt == 2 ? "slo" : "rslo");
            const std::string at = fmt == 2 ? "slo" : "rslo";
            const SKeyRun one = keyRun(file, formatOf(fmt));
            const SKeyRun two = keyRun(file, formatOf(fmt)); // the same program again: a new session, the same seed
            EXPECT_MSG(!one.first.empty() && !one.second.empty(), at << ": no draws");
            EXPECT_MSG(!sameBits(one.first, one.second), at << ": two instances of one shader drew the same random() values");
            EXPECT_MSG(sameBits(one.first, two.first) && sameBits(one.second, two.second), at << ": the same program run twice drew different values");
            EXPECT_MSG(one.hash == two.hash && one.hash != 0, at << ": the content hash is not stable");
            EXPECT_MSG(sameBits(one.first, one.explicitFirst) && sameBits(one.second, one.explicitSecond), at << ": the rule's key given explicitly does not reproduce the draws");
            EXPECT_MSG(!sameBits(one.other, one.first) && !sameBits(one.other, one.second), at << ": another explicit key drew the rule's values");
            EXPECT_MSG(sameBits(one.other, one.otherAgain) && sameBits(one.other, two.other), at << ": an explicit key does not draw the same values each time");
        }
    }

    // The wrapper over the same library: the batch as spans, the closed form of rsls_anchor (Ci = Cs * scale + (0.25, 0.5, 0.125), Oi = Os * 0.5)
    void wrapper(const std::string &dirs) {
        namespace rsls = openrender::rsls;
        rsls::Shader shader;
        rsls::Instance instance;
        {
            rsls::SessionDesc desc;
            auto session = rsls::Session::create(desc);
            EXPECT(session.ok());
            if (!session.ok())
                return;
            auto loaded = session->loadFile(findShaderFile(dirs, "rsls_anchor", "rslo"));
            EXPECT_MSG(loaded.ok(), "the wrapper could not load rsls_anchor");
            if (!loaded.ok())
                return;
            shader = std::move(loaded.value());
            EXPECT(shader.name() == "rsls_anchor" && shader.type() == rsls::ShaderType::Surface && shader.format() == rsls::Format::Rslo);
            const std::vector<rsls::Parameter> parameters = shader.parameters();
            EXPECT(parameters.size() == 1 && parameters[0].name == "scale" && parameters[0].defaults.size() == 1 && parameters[0].defaults[0] == 2.0f);
            auto made = shader.instantiate(rsls::Role::Surface, rsls::BindOptions{});
            EXPECT_MSG(made.ok(), "the wrapper could not instantiate");
            if (!made.ok())
                return;
            instance = std::move(made.value());
            const float three = 3.0f;
            EXPECT(instance.set("scale", rsls::VarType::Float, 1, std::span<const float>(&three, 1)).ok());
            EXPECT(!instance.set("nosuch", rsls::VarType::Float, 1, std::span<const float>(&three, 1)).ok());
            // the session object goes here: the shader and the instance keep working
        }
        const uint32_t n = 6;
        std::vector<float> P(3 * n, 1.0f), Cs(3 * n), Os(3 * n, 1.0f), Ci(3 * n), Oi(3 * n);
        for (uint32_t i = 0; i < n; ++i) {
            Cs[3 * i] = 0.1f * (float)i;
            Cs[3 * i + 1] = 0.2f;
            Cs[3 * i + 2] = 0.3f;
        }
        rsls::Batch batch;
        batch.shape = rsls::Shape::Points;
        batch.numPoints = n;
        batch.P = {P, 3};
        batch.Cs = {Cs, 3};
        batch.Os = {Os, 3};
        rsls::Outputs outputs;
        outputs.Ci = Ci;
        outputs.Oi = Oi;
        rsls::Evaluation what;
        what.surface = &instance;
        // the evaluate method needs a session: the handles outlive the object, so a second one runs it
        auto again = rsls::Session::create(rsls::SessionDesc{});
        EXPECT(again.ok());
        if (!again.ok())
            return;
        auto reloaded = again->loadFile(findShaderFile(dirs, "rsls_anchor", "rslo"));
        auto second = reloaded.ok() ? reloaded->instantiate(rsls::Role::Surface) : rsls::Expected<rsls::Instance>(rsls::Status(OR_STATUS_ERROR));
        EXPECT(second.ok());
        if (!second.ok())
            return;
        rsls::Evaluation two;
        two.surface = &second.value();
        rsls::Status st = again->evaluate(two, batch, outputs);
        EXPECT_MSG(st.ok(), "the wrapper evaluation failed");
        bool same = st.ok();
        for (uint32_t i = 0; same && i < n; ++i)
            same = Ci[3 * i] == Cs[3 * i] * 2.0f + 0.25f && Ci[3 * i + 1] == Cs[3 * i + 1] * 2.0f + 0.5f && Ci[3 * i + 2] == Cs[3 * i + 2] * 2.0f + 0.125f && Oi[3 * i + 2] == 0.5f;
        EXPECT_MSG(same, "the wrapper's Ci or Oi is not the closed form");
        // a span shorter than the points read is refused before the C call, naming the member
        std::vector<float> shortP(3 * n - 1, 1.0f);
        rsls::Batch bad = batch;
        bad.P = {shortP, 3};
        st = again->evaluate(two, bad, outputs);
        EXPECT(!st.ok() && st.code() == OR_STATUS_BAD_ARGUMENT && !st.diagnostics().empty() && st.diagnostics()[0].message.find("Batch.P") != std::string::npos);
        std::vector<float> shortCi(3 * n - 1);
        rsls::Outputs badOut = outputs;
        badOut.Ci = shortCi;
        st = again->evaluate(two, batch, badOut);
        EXPECT(!st.ok() && st.code() == OR_STATUS_BAD_ARGUMENT);
        // a moved-from handle is empty; release is once
        rsls::Instance moved = std::move(instance);
        EXPECT(!instance && moved);
    }

} // namespace

int main(int argc, char **argv) {
    initFailStream();
    if (argc < 2) {
        fprintf(failStream(), "usage: rslshade_test_phase7 <rerun|editloop|displacement|compileerror|wrapper|keyrule> --shaders=<dirs> --oracle=<file> --sources=<dir>\n");
        return 2;
    }
    const std::string mode = argv[1];
    const std::string shaders = argValue(argc, argv, "shaders"), oracle = argValue(argc, argv, "oracle"), sources = argValue(argc, argv, "sources");
    if (mode == "rerun")
        rerun(shaders, oracle);
    else if (mode == "editloop")
        editloop(sources);
    else if (mode == "displacement")
        displacement(shaders, oracle);
    else if (mode == "compileerror")
        compileerror();
    else if (mode == "wrapper")
        wrapper(shaders);
    else if (mode == "keyrule")
        keyrule(shaders);
    else {
        fprintf(failStream(), "unknown mode %s\n", mode.c_str());
        return 2;
    }
    return finish(mode.c_str());
}
