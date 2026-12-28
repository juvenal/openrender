// Spec 052 (libRSLShade) Phase 10, failure as a value (US5; FR-024, FR-025; SC-005; tasks T133 and T134). One program, one mode per ctest entry:
//
//   corpus       Shade_BadInputs: at least 25 malformed inputs (a corpus of cases below, counted). For each: the status the contract gives it (a failure status, or OK
//                with a record where the contract answers a misbehaving host and goes on), at least one record (in the call's result or through the session's callback),
//                NOTHING on the process's stdout or stderr (both are redirected to files for the case and must be empty), and the next call correct: the session still
//                loads and evaluates the anchor shader and gets the bits it got before any case ran
//   unloadable   Shade_UnloadableShaders: a shader that cannot be loaded is an error and no crash, and the session goes on: every truncation of a valid .rslo and
//                .slo (every length of the first 64 bytes, then a sample of the rest), a wrong version stamp of every kind, byte flips and random bytes (seeded,
//                so a failure reproduces), an empty file: each loads to a failure with a record or (a flip that still parses) to a handle, never a crash, never
//                output on stdout or stderr; the session's anchor evaluates correctly afterwards
//   streams      Shade_NoStdStreams: the engine's own printing (a shader's printf(), debug() and the .slo's llvm::errs()) never reaches the process's stdout or stderr
//                (FR-024: "reaches stderr" is a failure of the rule). PROPOSED RULE (c-api.md, "Output"): the library writes NOTHING to stdout or stderr; where the
//                engine prints, the text is a record of category OR_RSLS_CAT_ENGINE, severity INFO, message = the printed text (a printf's one line per point, as the
//                engine prints it, a trailing newline included), delivered through the session's callback and the call's result like any other record. The documented
//                exceptions are the engine's DEVELOPER switches, which the library's own code never reads (OPENRENDER_DUMP_JIT_IR, ORENDER_INSTR_LEVEL: spec FR-024,
//                clarify O-6): this test sets none of them and says so
//
// Usage: rslshade_test_bad_inputs <corpus|unloadable|streams> --shaders=<dir of the compiled test shaders> --probes=<dir of the probes>
//        [--slo-patch=<rslshade_slo_patch, makes a .slo of a future format with the project's LLVM>] [--dso-shader=<a .rslo that calls a shadeop operand whose module the session never has>]
// A case whose helper is not given is NOT RUN, and says so on stdout.
#include <algorithm>
#include <condition_variable>
#include <fstream>
#include <functional>
#include <mutex>
#include <random>
#include <set>
#include <thread>

#include "p10_support.h"

using namespace rslsp10;

namespace {

    std::string g_shaders, g_probes, g_sloPatch, g_dsoShader;

    struct SEnv {
            rslstest::SLog log;
            OrRslsSession *session = nullptr;
            OrRslsShader *anchor = nullptr;
            std::vector<float> reference; // the anchor's Ci and Oi before any case ran
            std::vector<unsigned char> rslo, slo, displaceRslo, lightRslo;
    };

    struct SResult {
            OrStatus status = OR_STATUS_OK;
            size_t records = 0;
    };

    // Counts the records of a result and of the session's callback since `before`
    SResult done(SEnv &env, OrStatus status, OrRslsResult *result, size_t before) {
        SResult r;
        r.status = status;
        r.records = takeRecords(result).size();
        std::lock_guard<std::mutex> g(env.log.lock);
        r.records = std::max(r.records, env.log.records.size() - before);
        return r;
    }
    size_t logSize(SEnv &env) {
        std::lock_guard<std::mutex> g(env.log.lock);
        return env.log.records.size();
    }

    SResult loadMem(SEnv &env, const std::string &name, const void *bytes, size_t length, OrRslsFormat format, OrRslsShader **out = nullptr) {
        const size_t before = logSize(env);
        OrRslsShader *sh = nullptr;
        OrRslsResult *r = nullptr;
        const OrStatus st = orRslsShaderLoadMemory(env.session, name.c_str(), bytes, length, format, &sh, &r);
        EXPECT_MSG((st == OR_STATUS_OK) == (sh != nullptr), name << ": a handle with a failure status, or none with OK");
        if (out != nullptr)
            *out = sh;
        else
            orRslsShaderRelease(sh);
        return done(env, st, r, before);
    }

    std::vector<unsigned char> bytesOf(const std::string &text) {
        return std::vector<unsigned char>(text.begin(), text.end());
    }

    // The anchor, evaluated now: the "next call" of every case
    bool nextCallCorrect(SEnv &env) {
        OrStatus st = OR_STATUS_ERROR;
        const std::vector<float> now = surfaceRun(env.session, env.anchor, true, &st);
        return st == OR_STATUS_OK && sameBits(now, env.reference);
    }

    struct SCase {
            const char *name;
            std::vector<OrStatus> statuses; // the status(es) the contract gives it
            std::function<SResult(SEnv &)> run;
    };

    // ---- the corpus -----------------------------------------------------------------------------------------------------------------

    std::vector<SCase> corpus() {
        std::vector<SCase> c;
        const OrStatus BAD = OR_STATUS_BAD_ARGUMENT, ERR = OR_STATUS_ERROR, UNS = OR_STATUS_UNSUPPORTED, OK = OR_STATUS_OK;

        // -- loading --
        c.push_back({"an empty buffer", {BAD}, [](SEnv &e) {
                         unsigned char none = 0;
                         return loadMem(e, "empty", &none, 0, OR_RSLS_FORMAT_AUTO);
                     }});
        c.push_back({"a null buffer with a length", {BAD}, [](SEnv &e) { return loadMem(e, "null", nullptr, 100, OR_RSLS_FORMAT_AUTO); }});
        c.push_back({"garbage bytes, format not stated", {BAD}, [](SEnv &e) {
                         std::mt19937 rng(7);
                         std::vector<unsigned char> b(512);
                         for (unsigned char &x : b)
                             x = (unsigned char)rng();
                         return loadMem(e, "garbage", b.data(), b.size(), OR_RSLS_FORMAT_AUTO);
                     }});
        c.push_back({"garbage bytes stated as .rslo", {BAD}, [](SEnv &e) {
                         std::vector<unsigned char> b(300, 0x41);
                         return loadMem(e, "garbageRslo", b.data(), b.size(), OR_RSLS_FORMAT_RSLO);
                     }});
        c.push_back({"a truncated .rslo", {ERR, BAD}, [](SEnv &e) { return loadMem(e, "truncated", e.rslo.data(), e.rslo.size() / 2, OR_RSLS_FORMAT_RSLO); }});
        c.push_back({"an .rslo cut after its stamp line", {ERR, BAD}, [](SEnv &e) {
                         size_t n = 0;
                         while (n < e.rslo.size() && e.rslo[n] != '\n')
                             ++n;
                         return loadMem(e, "stampOnly", e.rslo.data(), n + 1, OR_RSLS_FORMAT_RSLO);
                     }});
        c.push_back({"an .rslo with no stamp", {BAD}, [](SEnv &e) {
                         size_t n = 0;
                         while (n < e.rslo.size() && e.rslo[n] != '\n')
                             ++n;
                         return loadMem(e, "noStamp", e.rslo.data() + n + 1, e.rslo.size() - n - 1, OR_RSLS_FORMAT_RSLO);
                     }});
        c.push_back({"an .rslo of a future MAJOR", {UNS}, [](SEnv &e) {
                         const std::vector<unsigned char> b = bytesOf("#!version 99.0.0\n" + std::string(200, 'x'));
                         return loadMem(e, "futureMajor", b.data(), b.size(), OR_RSLS_FORMAT_RSLO);
                     }});
        // a greater MINOR of the same MAJOR is read (with one warning, spec 044), so the junk after the stamp is what fails: a parse error
        c.push_back({"an .rslo of a future MINOR", {ERR}, [](SEnv &e) {
                         const std::vector<unsigned char> b = bytesOf("#!version 2.999.0\n" + std::string(200, 'x'));
                         return loadMem(e, "futureMinor", b.data(), b.size(), OR_RSLS_FORMAT_RSLO);
                     }});
        c.push_back({"an .rslo stamp that is not a version", {BAD}, [](SEnv &e) {
                         const std::vector<unsigned char> b = bytesOf("#!version two\n" + std::string(200, 'x'));
                         return loadMem(e, "badStamp", b.data(), b.size(), OR_RSLS_FORMAT_RSLO);
                     }});
        c.push_back({"bytes that are an .rslo stated as .slo", {BAD}, [](SEnv &e) { return loadMem(e, "wrongStated", e.rslo.data(), e.rslo.size(), OR_RSLS_FORMAT_SLO); }});
        c.push_back({"a format that is not a format", {BAD}, [](SEnv &e) { return loadMem(e, "badFormat", e.rslo.data(), e.rslo.size(), static_cast<OrRslsFormat>(99)); }});
        c.push_back({"a file that does not exist", {BAD, ERR}, [](SEnv &e) {
                         const size_t before = logSize(e);
                         OrRslsShader *sh = nullptr;
                         OrRslsResult *r = nullptr;
                         const OrStatus st = orRslsShaderLoadFile(e.session, "/nonexistent/rsls_no_such_file.rslo", OR_RSLS_FORMAT_AUTO, &sh, &r);
                         orRslsShaderRelease(sh);
                         return done(e, st, r, before);
                     }});
        c.push_back({"an empty path", {BAD}, [](SEnv &e) {
                         const size_t before = logSize(e);
                         OrRslsShader *sh = nullptr;
                         OrRslsResult *r = nullptr;
                         const OrStatus st = orRslsShaderLoadFile(e.session, "", OR_RSLS_FORMAT_AUTO, &sh, &r);
                         return done(e, st, r, before);
                     }});
        c.push_back({"a .slo with the bitcode magic and nothing else", {BAD, ERR, UNS}, [](SEnv &e) {
                         const unsigned char b[8] = {'B', 'C', 0xC0, 0xDE, 0, 0, 0, 0};
                         return loadMem(e, "magicOnly", b, sizeof(b), OR_RSLS_FORMAT_SLO);
                     }});
        c.push_back({"a truncated .slo", {BAD, ERR, UNS}, [](SEnv &e) {
                         const size_t n = e.slo.size() / 3;
                         return loadMem(e, "truncatedSlo", e.slo.data(), n, OR_RSLS_FORMAT_SLO);
                     }});
        c.push_back({"a .slo of garbage after its magic", {BAD, ERR, UNS}, [](SEnv &e) {
                         std::mt19937 rng(11);
                         std::vector<unsigned char> b(2048);
                         for (unsigned char &x : b)
                             x = (unsigned char)rng();
                         b[0] = 'B';
                         b[1] = 'C';
                         b[2] = 0xC0;
                         b[3] = 0xDE;
                         return loadMem(e, "garbageSlo", b.data(), b.size(), OR_RSLS_FORMAT_AUTO);
                     }});

        // -- a .slo of a future format, made at test time from a good one by the project's own LLVM (no crafted binary) --
        auto futureSlo = [](const char *what, int major, int minor) {
            return SCase{what, {UNS, BAD, ERR}, [major, minor](SEnv &e) {
                             ScopedTempDir dir("rslshade_future"); // the patched module lives in a temporary directory, not the working directory
                             const std::string out = dir.path() + "/future_" + std::to_string(major) + "_" + std::to_string(minor) + ".slo";
                             const std::string cmd = "\"" + g_sloPatch + "\" \"" + probePath(g_shaders, "rsls_anchor", 2) + "\" \"" + out + "\" " + std::to_string(major) + " " + std::to_string(minor) + " 0";
                             if (std::system(cmd.c_str()) != 0) {
                                 EXPECT_MSG(false, "the .slo patch helper failed: " << cmd);
                                 return SResult{};
                             }
                             const std::vector<unsigned char> b = readBytes(out);
                             return loadMem(e, "futureSlo", b.data(), b.size(), OR_RSLS_FORMAT_SLO);
                         }};
        };
        if (!g_sloPatch.empty() && std::find(formats().begin(), formats().end(), (uint8_t)2) != formats().end()) {
            c.push_back(futureSlo("a .slo of a future MAJOR", 99, 0));
            c.push_back(futureSlo("a .slo of a future MINOR", 2, 999));
        }
        else
            printf("NOT RUN: a .slo of a future format (no JIT in this build, or no --slo-patch)\n");

        // -- a shader that calls a shadeop operand whose module this session never has --
        if (!g_dsoShader.empty() && std::ifstream(g_dsoShader).good()) {
            c.push_back({"a shader whose shadeop module is missing", {BAD, ERR, UNS}, [](SEnv &e) {
                             // at the load, the bind or the run: the first stage that fails gives the status; one that never fails is a failure of the case (OK is not in the list)
                             SResult res;
                             const size_t before = logSize(e);
                             OrRslsShader *sh = nullptr;
                             OrRslsResult *r = nullptr;
                             res.status = orRslsShaderLoadFile(e.session, g_dsoShader.c_str(), OR_RSLS_FORMAT_RSLO, &sh, &r);
                             if (res.status == OR_STATUS_OK) {
                                 const SResult loaded = done(e, res.status, r, before);
                                 OrRslsInstance *in = nullptr;
                                 OrRslsResult *ir = nullptr;
                                 res.status = orRslsInstanceCreate(sh, OR_RSLS_ROLE_SURFACE, nullptr, &in, &ir);
                                 res = done(e, res.status, ir, before);
                                 res.records = std::max(res.records, loaded.records);
                                 if (res.status == OR_STATUS_OK) {
                                     const SOut out = evaluateBoth(e.session, in, nullptr, makeBatch(true));
                                     res.status = out.status;
                                     res.records = std::max(res.records, out.records.size());
                                 }
                                 orRslsInstanceRelease(in);
                             }
                             else
                                 res = done(e, res.status, r, before);
                             orRslsShaderRelease(sh);
                             return res;
                         }});
        }
        else
            printf("NOT RUN: a shader whose shadeop module is missing (no --dso-shader, or the file is not built)\n");

        // -- binding and parameters --
        c.push_back({"a displacement shader bound as a surface", {BAD}, [](SEnv &e) {
                         OrRslsShader *sh = nullptr;
                         loadMem(e, "disp", e.displaceRslo.data(), e.displaceRslo.size(), OR_RSLS_FORMAT_RSLO, &sh);
                         const size_t before = logSize(e);
                         OrRslsInstance *in = nullptr;
                         OrRslsResult *r = nullptr;
                         const OrStatus st = orRslsInstanceCreate(sh, OR_RSLS_ROLE_SURFACE, nullptr, &in, &r);
                         orRslsInstanceRelease(in);
                         orRslsShaderRelease(sh);
                         return done(e, st, r, before);
                     }});
        c.push_back({"a surface shader bound as a light", {BAD}, [](SEnv &e) {
                         const size_t before = logSize(e);
                         OrRslsInstance *in = nullptr;
                         OrRslsResult *r = nullptr;
                         const OrStatus st = orRslsInstanceCreate(e.anchor, OR_RSLS_ROLE_LIGHT, nullptr, &in, &r);
                         orRslsInstanceRelease(in);
                         return done(e, st, r, before);
                     }});
        c.push_back({"a role that is not a role", {BAD}, [](SEnv &e) {
                         const size_t before = logSize(e);
                         OrRslsInstance *in = nullptr;
                         OrRslsResult *r = nullptr;
                         const OrStatus st = orRslsInstanceCreate(e.anchor, static_cast<OrRslsRole>(77), nullptr, &in, &r);
                         orRslsInstanceRelease(in);
                         return done(e, st, r, before);
                     }});
        auto setCase = [](const char *what, std::function<OrStatus(OrRslsInstance *, OrRslsResult **)> call) {
            return SCase{what, {BAD}, [call](SEnv &e) {
                             OrRslsShader *params = loadFile(e.session, probePath(g_shaders, "rsls_surface_params", 1), OR_RSLS_FORMAT_RSLO);
                             OrRslsInstance *in = nullptr;
                             OrRslsResult *ir = nullptr;
                             orRslsInstanceCreate(params, OR_RSLS_ROLE_SURFACE, nullptr, &in, &ir);
                             orRslsResultRelease(ir);
                             const size_t before = logSize(e);
                             OrRslsResult *r = nullptr;
                             const OrStatus st = call(in, &r);
                             orRslsInstanceRelease(in);
                             orRslsShaderRelease(params);
                             return done(e, st, r, before);
                         }};
        };
        c.push_back(setCase("an unknown parameter name", [](OrRslsInstance *in, OrRslsResult **r) {
            const float v = 1;
            return orRslsInstanceSetFloats(in, "NoSuchParameter", OR_RSLS_VAR_FLOAT, 1, 0, &v, r);
        }));
        c.push_back(setCase("a parameter set with the wrong type", [](OrRslsInstance *in, OrRslsResult **r) {
            const char *s = "text";
            return orRslsInstanceSetStrings(in, "Kd", 0, &s, r);
        }));
        c.push_back(setCase("a parameter set with the wrong array length", [](OrRslsInstance *in, OrRslsResult **r) {
            const float v[2] = {1, 2};
            return orRslsInstanceSetFloats(in, "gains", OR_RSLS_VAR_FLOAT, 1, 2, v, r);
        }));
        c.push_back(setCase("an output parameter set", [](OrRslsInstance *in, OrRslsResult **r) {
            const float v = 1;
            return orRslsInstanceSetFloats(in, "result", OR_RSLS_VAR_FLOAT, 1, 0, &v, r);
        }));
        c.push_back(setCase("a parameter set with NULL values", [](OrRslsInstance *in, OrRslsResult **r) { return orRslsInstanceSetFloats(in, "Kd", OR_RSLS_VAR_FLOAT, 1, 0, nullptr, r); }));
        c.push_back(setCase("a transform that is singular", [](OrRslsInstance *in, OrRslsResult **r) {
            float m[16] = {0};
            m[0] = 1; // a rank-one matrix
            return orRslsInstanceSetTransform(in, m, nullptr, r);
        }));

        // -- evaluating --
        auto evalCase = [](const char *what, OrStatus expect, std::function<OrStatus(SEnv &, OrRslsInstance *, OrRslsResult **)> call) {
            return SCase{what, {expect}, [call](SEnv &e) {
                             OrRslsInstance *in = nullptr;
                             OrRslsResult *ir = nullptr;
                             orRslsInstanceCreate(e.anchor, OR_RSLS_ROLE_SURFACE, nullptr, &in, &ir);
                             orRslsResultRelease(ir);
                             const size_t before = logSize(e);
                             OrRslsResult *r = nullptr;
                             const OrStatus st = call(e, in, &r);
                             orRslsInstanceRelease(in);
                             return done(e, st, r, before);
                         }};
        };
        // a call with a batch the case edits, outputs of the right size
        auto run = [](SEnv &e, OrRslsInstance *in, const std::function<void(OrRslsBatch &, SBatch &)> &edit, OrRslsResult **r) {
            SBatch b = makeBatch(true);
            OrRslsBatch cb = toBatch(b);
            std::vector<float> ci(3 * 4096), oi(3 * 4096);
            OrRslsOutputs out;
            std::memset(&out, 0, sizeof(out));
            out.structSize = sizeof(out);
            out.Ci = ci.data();
            out.Oi = oi.data();
            OrRslsEvaluation w;
            std::memset(&w, 0, sizeof(w));
            w.structSize = sizeof(w);
            w.surface = in;
            edit(cb, b);
            return orRslsEvaluate(e.session, &w, &cb, &out, r);
        };
        c.push_back(evalCase("a zero-point batch", BAD, [run](SEnv &e, OrRslsInstance *in, OrRslsResult **r) { return run(e, in, [](OrRslsBatch &b, SBatch &) { b.numPoints = 0; }, r); }));
        c.push_back(evalCase("an oversized batch", BAD, [run](SEnv &e, OrRslsInstance *in, OrRslsResult **r) {
            return run(e, in, [](OrRslsBatch &b, SBatch &) { b.numPoints = 1000000; b.gridU = 1000; b.gridV = 1000; }, r);
        }));
        c.push_back(evalCase("a grid whose gridU x gridV is not numPoints", BAD, [run](SEnv &e, OrRslsInstance *in, OrRslsResult **r) {
            return run(e, in, [](OrRslsBatch &b, SBatch &) { b.gridU = 3; b.gridV = 5; }, r);
        }));
        c.push_back(evalCase("a batch with no P", BAD, [run](SEnv &e, OrRslsInstance *in, OrRslsResult **r) {
            return run(e, in, [](OrRslsBatch &b, SBatch &) { b.P.data = nullptr; }, r);
        }));
        c.push_back(evalCase("a field whose stride is shorter than its width", BAD, [run](SEnv &e, OrRslsInstance *in, OrRslsResult **r) {
            return run(e, in, [](OrRslsBatch &b, SBatch &) { b.P.stride = 2; }, r);
        }));
        c.push_back(evalCase("a stride with no data", BAD, [run](SEnv &e, OrRslsInstance *in, OrRslsResult **r) {
            return run(e, in, [](OrRslsBatch &b, SBatch &) { b.N.data = nullptr; b.N.stride = 3; }, r);
        }));
        c.push_back(evalCase("a null batch", BAD, [](SEnv &e, OrRslsInstance *in, OrRslsResult **r) {
            std::vector<float> ci(3 * 256), oi(3 * 256);
            OrRslsOutputs out;
            std::memset(&out, 0, sizeof(out));
            out.structSize = sizeof(out);
            out.Ci = ci.data();
            out.Oi = oi.data();
            OrRslsEvaluation w;
            std::memset(&w, 0, sizeof(w));
            w.structSize = sizeof(w);
            w.surface = in;
            return orRslsEvaluate(e.session, &w, nullptr, &out, r);
        }));
        c.push_back(evalCase("no output asked for", BAD, [](SEnv &e, OrRslsInstance *in, OrRslsResult **r) {
            const SBatch b = makeBatch(true);
            const OrRslsBatch cb = toBatch(b);
            OrRslsOutputs out;
            std::memset(&out, 0, sizeof(out));
            out.structSize = sizeof(out);
            OrRslsEvaluation w;
            std::memset(&w, 0, sizeof(w));
            w.structSize = sizeof(w);
            w.surface = in;
            return orRslsEvaluate(e.session, &w, &cb, &out, r);
        }));
        c.push_back(evalCase("a light instance evaluated as a surface", BAD, [](SEnv &e, OrRslsInstance *, OrRslsResult **r) {
            OrRslsShader *lightShader = loadFile(e.session, probePath(g_probes, "rsls_light_point", 1), OR_RSLS_FORMAT_RSLO);
            OrRslsInstance *light = nullptr;
            orRslsInstanceCreate(lightShader, OR_RSLS_ROLE_LIGHT, nullptr, &light, nullptr);
            const SBatch b = makeBatch(true);
            const OrRslsBatch cb = toBatch(b);
            std::vector<float> ci(3 * 256), oi(3 * 256);
            OrRslsOutputs out;
            std::memset(&out, 0, sizeof(out));
            out.structSize = sizeof(out);
            out.Ci = ci.data();
            out.Oi = oi.data();
            OrRslsEvaluation w;
            std::memset(&w, 0, sizeof(w));
            w.structSize = sizeof(w);
            w.surface = light;
            const OrStatus st = orRslsEvaluate(e.session, &w, &cb, &out, r);
            orRslsInstanceRelease(light);
            orRslsShaderRelease(lightShader);
            return st;
        }));

        // -- an instance already in use: an evaluation held inside the host's callback, a second one on the same instance --
        c.push_back({"an instance already in use by an evaluation", {BAD}, [](SEnv &) {
                         rslstest::SLog log;
                         rslshost::CHost host;
                         host.setFloats(OR_RSLS_SCOPE_ATTRIBUTE, "f", {1.0f}, OR_RSLS_VALUE_FLOAT);
                         std::mutex m;
                         std::condition_variable cv;
                         bool inside = false, go = false;
                         host.inCallback = [&](const std::string &member) {
                             if (member != "attribute")
                                 return;
                             std::unique_lock<std::mutex> g(m);
                             inside = true;
                             cv.notify_all();
                             cv.wait_for(g, std::chrono::seconds(10), [&] { return go; });
                         };
                         OrRslsSession *session = hostSession(&host, &log, 2);
                         SResult res;
                         OrRslsShader *sh = loadFile(session, probePath(g_probes, "rsls_probe_attr_tex", 1), OR_RSLS_FORMAT_RSLO);
                         OrRslsInstance *in = nullptr;
                         orRslsInstanceCreate(sh, OR_RSLS_ROLE_SURFACE, nullptr, &in, nullptr);
                         std::thread t([&] { evaluateBoth(session, in, nullptr, makeBatch(true)); });
                         {
                             std::unique_lock<std::mutex> g(m);
                             cv.wait_for(g, std::chrono::seconds(10), [&] { return inside; });
                         }
                         const SOut second = evaluateBoth(session, in, nullptr, makeBatch(true));
                         res.status = second.status;
                         res.records = second.records.size();
                         {
                             std::lock_guard<std::mutex> g(m);
                             go = true;
                         }
                         cv.notify_all();
                         t.join();
                         orRslsInstanceRelease(in);
                         orRslsShaderRelease(sh);
                         orRslsSessionDestroy(session);
                         return res;
                     }});

        // -- the host's answers --
        c.push_back({"a host answering a type and a count that are out of range", {OK}, [](SEnv &) {
                         rslstest::SLog log;
                         OrRslsHostServices table;
                         std::memset(&table, 0, sizeof(table));
                         table.structSize = sizeof(table);
                         table.getAttribute = [](void *, OrRslsScope, const char *, OrRslsValueType, OrRslsValue *out) {
                             static float one = 1.0f;
                             out->status = OR_RSLS_FOUND;
                             out->type = static_cast<OrRslsValueType>(99);
                             out->count = 0xFFFFFFFFu;
                             out->floats = &one;
                         };
                         OrRslsSessionDesc desc = rslstest::defaultDesc(&log);
                         desc.host = &table;
                         OrRslsSession *session = nullptr;
                         orRslsSessionCreate(&desc, &session, nullptr);
                         OrRslsShader *sh = loadFile(session, probePath(g_probes, "rsls_probe_attribute", 1), OR_RSLS_FORMAT_RSLO);
                         OrRslsInstance *in = nullptr;
                         orRslsInstanceCreate(sh, OR_RSLS_ROLE_SURFACE, nullptr, &in, nullptr);
                         setString(in, "name", "anything");
                         const SOut out = evaluateBoth(session, in, nullptr, makeBatch(false));
                         SResult res;
                         res.status = out.status;
                         res.records = std::max(out.records.size(), log.records.size());
                         orRslsInstanceRelease(in);
                         orRslsShaderRelease(sh);
                         orRslsSessionDestroy(session);
                         return res;
                     }});
        c.push_back({"a host callback that throws (the C++ wrapper's std::function)", {OK}, [](SEnv &) {
                         rslstest::SLog log;
                         rslshost::CHost host;
                         host.setFloats(OR_RSLS_SCOPE_ATTRIBUTE, "f", {1.0f}, OR_RSLS_VALUE_FLOAT);
                         host.throwIn.insert("attribute");
                         OrRslsSession *session = hostSession(&host, &log);
                         OrRslsShader *sh = loadFile(session, probePath(g_probes, "rsls_probe_attribute", 1), OR_RSLS_FORMAT_RSLO);
                         OrRslsInstance *in = nullptr;
                         orRslsInstanceCreate(sh, OR_RSLS_ROLE_SURFACE, nullptr, &in, nullptr);
                         setString(in, "name", "f");
                         const SOut out = evaluateBoth(session, in, nullptr, makeBatch(false));
                         SResult res;
                         res.status = out.status;
                         res.records = std::max(out.records.size(), log.records.size());
                         orRslsInstanceRelease(in);
                         orRslsShaderRelease(sh);
                         orRslsSessionDestroy(session);
                         return res;
                     }});
        c.push_back({"a texture nobody has", {OK}, [](SEnv &) {
                         rslstest::SLog log;
                         OrRslsSession *session = hostSession(nullptr, &log);
                         OrRslsShader *sh = loadFile(session, probePath(g_probes, "rsls_probe_texture", 1), OR_RSLS_FORMAT_RSLO);
                         OrRslsInstance *in = nullptr;
                         orRslsInstanceCreate(sh, OR_RSLS_ROLE_SURFACE, nullptr, &in, nullptr);
                         setString(in, "name", "rsls_no_such_texture.png");
                         const SOut out = evaluateBoth(session, in, nullptr, makeBatch(true));
                         SResult res;
                         res.status = out.status;
                         res.records = std::max(out.records.size(), log.records.size());
                         orRslsInstanceRelease(in);
                         orRslsShaderRelease(sh);
                         orRslsSessionDestroy(session);
                         return res;
                     }});
        c.push_back({"a host callback that calls the library", {OK}, [](SEnv &) {
                         rslstest::SLog log;
                         rslshost::CHost host;
                         host.setFloats(OR_RSLS_SCOPE_ATTRIBUTE, "f", {1.0f}, OR_RSLS_VALUE_FLOAT);
                         OrRslsSession *session = hostSession(&host, &log);
                         OrRslsShader *sh = loadFile(session, probePath(g_probes, "rsls_probe_attribute", 1), OR_RSLS_FORMAT_RSLO);
                         OrRslsInstance *in = nullptr;
                         orRslsInstanceCreate(sh, OR_RSLS_ROLE_SURFACE, nullptr, &in, nullptr);
                         setString(in, "name", "f");
                         OrStatus inner = OR_STATUS_OK;
                         host.inCallback = [&](const std::string &) {
                             const float v = 1;
                             inner = orRslsInstanceSetFloats(in, "kind", OR_RSLS_VAR_FLOAT, 1, 0, &v, nullptr);
                         };
                         const SOut out = evaluateBoth(session, in, nullptr, makeBatch(false));
                         SResult res;
                         res.status = inner == OR_STATUS_ERROR ? out.status : OR_STATUS_ERROR; // the inner call must have been refused, the outer one OK
                         res.records = std::max(out.records.size(), log.records.size());
                         orRslsInstanceRelease(in);
                         orRslsShaderRelease(sh);
                         orRslsSessionDestroy(session);
                         return res;
                     }});

        // -- handles --
        c.push_back({"an instance of a destroyed session", {BAD}, [](SEnv &) {
                         rslstest::SLog log;
                         OrRslsSession *session = hostSession(nullptr, &log);
                         OrRslsShader *sh = loadFile(session, probePath(g_probes, "rsls_probe_attr_tex", 1), OR_RSLS_FORMAT_RSLO);
                         OrRslsInstance *in = nullptr;
                         orRslsInstanceCreate(sh, OR_RSLS_ROLE_SURFACE, nullptr, &in, nullptr);
                         orRslsSessionDestroy(session);
                         const float v = 1;
                         OrRslsResult *r = nullptr;
                         SResult res;
                         res.status = orRslsInstanceSetFloats(in, "x", OR_RSLS_VAR_FLOAT, 1, 0, &v, &r);
                         res.records = takeRecords(r).size();
                         if (res.records == 0)
                             res.records = log.records.size();
                         orRslsInstanceRelease(in);
                         orRslsShaderRelease(sh);
                         return res;
                     }});
        c.push_back({"a shader of a destroyed session", {BAD}, [](SEnv &) {
                         rslstest::SLog log;
                         OrRslsSession *session = hostSession(nullptr, &log);
                         OrRslsShader *sh = loadFile(session, probePath(g_probes, "rsls_probe_attr_tex", 1), OR_RSLS_FORMAT_RSLO);
                         orRslsSessionDestroy(session);
                         OrRslsInstance *in = nullptr;
                         OrRslsResult *r = nullptr;
                         SResult res;
                         res.status = orRslsInstanceCreate(sh, OR_RSLS_ROLE_SURFACE, nullptr, &in, &r);
                         res.records = takeRecords(r).size();
                         if (res.records == 0)
                             res.records = log.records.size();
                         orRslsInstanceRelease(in);
                         orRslsShaderRelease(sh);
                         return res;
                     }});
        c.push_back({"a scene of a destroyed session", {BAD}, [](SEnv &) {
                         rslstest::SLog log;
                         OrRslsSession *session = hostSession(nullptr, &log);
                         OrRslsScene *scene = nullptr;
                         orRslsSceneCreate(session, &scene);
                         OrRslsShader *sh = loadFile(session, probePath(g_probes, "rsls_light_point", 1), OR_RSLS_FORMAT_RSLO);
                         OrRslsInstance *light = nullptr;
                         orRslsInstanceCreate(sh, OR_RSLS_ROLE_LIGHT, nullptr, &light, nullptr);
                         orRslsSessionDestroy(session);
                         SResult res;
                         res.status = orRslsSceneAddLight(scene, light);
                         res.records = log.records.size();
                         orRslsInstanceRelease(light);
                         orRslsShaderRelease(sh);
                         orRslsSceneRelease(scene);
                         return res;
                     }});
        c.push_back({"an instance released and used again", {BAD}, [](SEnv &e) {
                         OrRslsInstance *in = nullptr;
                         orRslsInstanceCreate(e.anchor, OR_RSLS_ROLE_SURFACE, nullptr, &in, nullptr);
                         orRslsInstanceRelease(in);
                         const size_t before = logSize(e);
                         const float v = 1;
                         OrRslsResult *r = nullptr;
                         const OrStatus st = orRslsInstanceSetFloats(in, "x", OR_RSLS_VAR_FLOAT, 1, 0, &v, &r); // a stale handle: refused, never used
                         return done(e, st, r, before);
                     }});
        c.push_back({"a null instance", {BAD}, [](SEnv &e) {
                         const size_t before = logSize(e);
                         const float v = 1;
                         OrRslsResult *r = nullptr;
                         const OrStatus st = orRslsInstanceSetFloats(nullptr, "x", OR_RSLS_VAR_FLOAT, 1, 0, &v, &r);
                         return done(e, st, r, before);
                     }});
        return c;
    }

    bool setUp(SEnv &env) {
        env.session = makeSession(0, 0, &env.log);
        if (env.session == nullptr)
            return false;
        env.rslo = readBytes(probePath(g_shaders, "rsls_anchor", 1));
        env.slo = readBytes(probePath(g_shaders, "rsls_anchor", 2));
        env.displaceRslo = readBytes(probePath(g_shaders, "rsls_displace", 1));
        env.lightRslo = readBytes(probePath(g_probes, "rsls_light_point", 1));
        env.anchor = loadFile(env.session, probePath(g_shaders, "rsls_anchor", 1), OR_RSLS_FORMAT_RSLO);
        EXPECT_MSG(env.anchor != nullptr && !env.rslo.empty() && !env.displaceRslo.empty(), "the anchor shaders are not compiled in " << g_shaders);
        if (env.anchor == nullptr)
            return false;
        env.reference = surfaceRun(env.session, env.anchor);
        EXPECT_MSG(!env.reference.empty(), "the anchor does not evaluate");
        return !env.reference.empty();
    }

    void tearDown(SEnv &env) {
        orRslsShaderRelease(env.anchor);
        orRslsSessionDestroy(env.session);
    }

    void runCorpus() {
        SEnv env;
        if (!setUp(env))
            return;
        const std::vector<SCase> cases = corpus();
        EXPECT_MSG(cases.size() >= 25, "the corpus has " << cases.size() << " cases: at least 25 are required");
        size_t counted = 0;
        for (const SCase &c : cases) {
            SResult res;
            std::string out, err;
            {
                rslstest::CStreamCapture capture; // nothing of the call may reach the process's stdout or stderr
                res = c.run(env);
                capture.finish(out, err);
            }
            ++counted;
            bool statusOk = false;
            for (OrStatus s : c.statuses)
                statusOk = statusOk || s == res.status;
            EXPECT_MSG(statusOk, "case '" << c.name << "': status " << (int)res.status << " is not the contract's");
            // A scene call has no result parameter and reports through the session's callback (c-api.md, Diagnostics): a scene whose session is destroyed has no
            // place to put a record, so that one case needs none (its status must still be BAD_ARGUMENT). Every other case, a stale or null handle included, passes
            // a result pointer, which the contract says is filled "also when the call failed".
            const bool needRecord = std::string(c.name) != "a scene of a destroyed session";
            EXPECT_MSG(!needRecord || res.records >= 1, "case '" << c.name << "': no record (status " << (int)res.status << ")");
            EXPECT_MSG(out.empty(), "case '" << c.name << "': " << out.size() << " bytes on stdout: " << out.substr(0, 120));
            EXPECT_MSG(err.empty(), "case '" << c.name << "': " << err.size() << " bytes on stderr: " << err.substr(0, 120));
            EXPECT_MSG(threadSinkClean(), "case '" << c.name << "': a diagnostic sink was left installed on the thread");
            EXPECT_MSG(nextCallCorrect(env), "case '" << c.name << "': the next call is not the anchor's answer");
        }
        printf("bad-input corpus: %zu cases\n", counted);
        EXPECT_MSG(counted >= 25, "only " << counted << " cases ran");
        tearDown(env);
    }

    // ---- unloadable shaders ------------------------------------------------------------------------------------------------------------

    void runUnloadable() {
        SEnv env;
        if (!setUp(env))
            return;
        std::vector<std::pair<std::string, std::vector<unsigned char>>> buffers;
        const std::vector<unsigned char> slo = env.slo;
        auto add = [&](const std::string &name, std::vector<unsigned char> b) { buffers.emplace_back(name, std::move(b)); };
        add("empty", {});
        // every truncation of the first 64 bytes and a spread of the rest, of each format
        for (int format = 0; format < 2; ++format) {
            const std::vector<unsigned char> &whole = format == 0 ? env.rslo : slo;
            if (whole.empty())
                continue;
            const std::string tag = format == 0 ? "rslo" : "slo";
            for (size_t n = 1; n <= 64 && n < whole.size(); ++n)
                add(tag + " cut at " + std::to_string(n), std::vector<unsigned char>(whole.begin(), whole.begin() + n));
            for (size_t n = 96; n < whole.size(); n += std::max<size_t>(1, whole.size() / 40))
                add(tag + " cut at " + std::to_string(n), std::vector<unsigned char>(whole.begin(), whole.begin() + n));
            std::mt19937 rng(0x5eed + format);
            for (int k = 0; k < 40; ++k) {
                std::vector<unsigned char> b = whole;
                const int flips = 1 + (int)(rng() % 8);
                for (int f = 0; f < flips; ++f)
                    b[rng() % std::min<size_t>(b.size(), 256)] ^= (unsigned char)(1u << (rng() % 8));
                add(tag + " with flipped bytes #" + std::to_string(k), std::move(b));
            }
        }
        // a stamp of every wrong kind
        for (const char *stamp : {"#!version 0.0.0\n", "#!version 1.0.0\n", "#!version 3.0.0\n", "#!version 2.255.255\n", "#!version -1.0.0\n", "#!version 2.0\n", "#!version\n", "#!version 2.0.0", "#!version 99999999999.0.0\n", "#!VERSION 2.0.0\n"})
            add(std::string("stamp ") + stamp, bytesOf(std::string(stamp) + std::string(64, 'x')));
        // random bytes, seeded
        std::mt19937 rng(20260101);
        for (int k = 0; k < 64; ++k) {
            std::vector<unsigned char> b(1 + rng() % 4096);
            for (unsigned char &x : b)
                x = (unsigned char)rng();
            add("random #" + std::to_string(k), std::move(b));
        }
        for (int k = 0; k < 16; ++k) { // random bytes behind the bitcode magic
            std::vector<unsigned char> b(8 + rng() % 4096);
            for (unsigned char &x : b)
                x = (unsigned char)rng();
            b[0] = 'B';
            b[1] = 'C';
            b[2] = 0xC0;
            b[3] = 0xDE;
            add("bitcode magic then random #" + std::to_string(k), std::move(b));
        }
        size_t failed = 0, loaded = 0;
        for (const auto &item : buffers) {
            const std::string &name = item.first;
            const std::vector<unsigned char> &b = item.second;
            SResult res;
            OrRslsShader *sh = nullptr;
            std::string out, err;
            {
                rslstest::CStreamCapture capture;
                res = loadMem(env, name, b.empty() ? static_cast<const void *>("") : static_cast<const void *>(b.data()), b.size(), OR_RSLS_FORMAT_AUTO, &sh);
                capture.finish(out, err);
            }
            if (res.status == OR_STATUS_OK) {
                ++loaded; // a mutation that still parses: not evaluated (garbage bytecode is not the library's to defend against); released
                orRslsShaderRelease(sh);
            }
            else {
                ++failed;
                EXPECT_MSG(res.records >= 1, name << ": status " << (int)res.status << " and no record");
                EXPECT_MSG(sh == nullptr, name << ": a handle with a failure status");
            }
            EXPECT_MSG(out.empty() && err.empty(), name << ": output on stdout (" << out.size() << ") or stderr (" << err.size() << "): " << (out + err).substr(0, 100));
            if (!nextCallCorrect(env)) {
                EXPECT_MSG(false, name << ": the session no longer evaluates the anchor");
                break;
            }
        }
        printf("unloadable corpus: %zu buffers, %zu failed to load, %zu still parsed\n", buffers.size(), failed, loaded);
        EXPECT_MSG(buffers.size() >= 200, "only " << buffers.size() << " buffers");
        EXPECT_MSG(failed >= buffers.size() / 2, "fewer than half of the damaged buffers failed to load (" << failed << " of " << buffers.size() << ")");
        tearDown(env);
    }

    // ---- the engine's own printing ---------------------------------------------------------------------------------------------------

    void runStreams() {
        for (uint8_t fmt : formats()) {
            const std::string f = fmt == 2 ? " .slo" : " .rslo";
            rslstest::SLog log;
            OrRslsSession *session = hostSession(nullptr, &log);
            if (session == nullptr)
                return;
            SProbe p(session, probePath(g_probes, "rsls_probe_print", fmt), formatOf(fmt), OR_RSLS_ROLE_SURFACE);
            if (p.instance != nullptr) {
                std::string out, err;
                SOut run;
                {
                    rslstest::CStreamCapture capture;
                    run = evaluateBoth(session, p.instance, nullptr, makeBatch(false));
                    capture.finish(out, err);
                }
                EXPECT_MSG(run.status == OR_STATUS_OK, "evaluating the printing probe" << f << ": " << recordsText(run.records));
                EXPECT_MSG(out.empty(), "a shader's printf() wrote " << out.size() << " bytes to stdout" << f << ": " << out.substr(0, 80));
                EXPECT_MSG(err.empty(), "a shader's debug() wrote " << err.size() << " bytes to stderr" << f << ": " << err.substr(0, 80));
                // the proposed rule: the text is a record of category ENGINE, severity INFO
                size_t printed = 0, debugged = 0;
                std::vector<rslstest::SRecord> all = run.records;
                {
                    std::lock_guard<std::mutex> g(log.lock);
                    all.insert(all.end(), log.records.begin(), log.records.end());
                }
                for (const rslstest::SRecord &r : all) {
                    if (r.category == OR_RSLS_CAT_ENGINE && r.severity == OR_RSLS_INFO && r.message.find("rsls-print:") != std::string::npos)
                        ++printed;
                    if (r.category == OR_RSLS_CAT_ENGINE && r.message.find("Debug") != std::string::npos)
                        ++debugged;
                }
                EXPECT_MSG(printed >= 1, "a shader's printf() text is not a record (category ENGINE, severity INFO)" << f);
                EXPECT_MSG(debugged >= 1, "a shader's debug() is not a record" << f);
            }
            orRslsSessionDestroy(session);
        }
        // the .slo's llvm::errs(): a module the JIT cannot take, loaded and bound, prints nothing
        {
            SEnv env;
            if (!setUp(env))
                return;
            std::vector<unsigned char> bad = env.slo;
            if (bad.size() > 400) {
                for (size_t i = 64; i < 400; ++i)
                    bad[i] ^= 0x5a;
                std::string out, err;
                {
                    rslstest::CStreamCapture capture;
                    OrRslsShader *sh = nullptr;
                    loadMem(env, "damaged slo", bad.data(), bad.size(), OR_RSLS_FORMAT_SLO, &sh);
                    if (sh != nullptr) {
                        OrRslsInstance *in = nullptr;
                        if (orRslsInstanceCreate(sh, OR_RSLS_ROLE_SURFACE, nullptr, &in, nullptr) == OR_STATUS_OK)
                            orRslsInstanceRelease(in);
                    }
                    orRslsShaderRelease(sh);
                    capture.finish(out, err);
                }
                EXPECT_MSG(out.empty() && err.empty(), "a damaged .slo wrote to stdout or stderr: " << (out + err).substr(0, 100));
            }
            tearDown(env);
        }
    }

} // namespace

int main(int argc, char **argv) {
    initFailStream();
    if (argc < 2) {
        fprintf(failStream(), "usage: rslshade_test_bad_inputs <corpus|unloadable|streams> --shaders=<dir> --probes=<dir>\n");
        return 2;
    }
    const std::string mode = argv[1];
    g_shaders = argValue(argc, argv, "shaders");
    g_probes = argValue(argc, argv, "probes");
    g_sloPatch = argValue(argc, argv, "slo-patch");
    g_dsoShader = argValue(argc, argv, "dso-shader");
    if (g_shaders.empty() || g_probes.empty()) {
        fprintf(failStream(), "a missing argument\n");
        return 2;
    }
    if (mode == "corpus")
        runCorpus();
    else if (mode == "unloadable")
        runUnloadable();
    else if (mode == "streams")
        runStreams();
    else {
        fprintf(failStream(), "unknown mode %s\n", mode.c_str());
        return 2;
    }
    return finish(mode.c_str());
}
