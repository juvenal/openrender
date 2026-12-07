// Spec 043 Phase 3: the tests of the library against the public interface only (RSLCompile.h), linked against libRSLCompile. One program,
// one mode per ctest entry; every path comes in as --key=value (tests/rslcompile/CMakeLists.txt).
//
//   bytes137      Compiler_Bytes137         SC-001, FR-010, FR-020: 138 shaders and the two shadeop probes, every format the build offers,
//                                           four routes (path to memory, memory to memory, path to path, memory to path); each equals the
//                                           object the unchanged oshader built, the checked-in reference and the platform's sha256 line
//   samename      Compiler_SameBytesAnyName FR-021: one source under two logical names and in two directories: identical objects, no name in them
//   order         Compiler_OrderIndependence  SC-004: three orders in one session, a failing compile between two good ones: the fresh-process bytes
//   nopartial     Compiler_NoPartialOutput  FR-012: a failing path output leaves no file and no temporary; a memory output creates no file
//   noenv         Compiler_NoEnvironment    FR-013: hostile environment variables change neither the bytes nor the records; no built-in include dir
//   concurrency   Compiler_Concurrency      FR-020, O-17: 4 threads, 4 sessions: the serial bytes and records; a nested call is refused, not deadlocked
//   repeat        Compiler_RepeatMemory     SC-008: 1,000 compiles of one shader in one session: identical objects, bounded growth
//   repeatfailing Compiler_RepeatMemoryFailing  SC-008: 1,000 parse-error compiles and 1,000 #error compiles in one session, bounded growth
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>

#if defined(__APPLE__)
#include <mach/mach.h>
#endif

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#include "RSLCompile.h"

namespace {

    int failures = 0;

#define EXPECT(cond)                                                        \
    do {                                                                    \
        if (!(cond)) {                                                      \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
            ++failures;                                                     \
        }                                                                   \
    } while (0)
#define EXPECT_MSG(cond, ...)                                               \
    do {                                                                    \
        if (!(cond)) {                                                      \
            fprintf(stderr, "FAIL %s:%d: %s: ", __FILE__, __LINE__, #cond); \
            fprintf(stderr, __VA_ARGS__);                                   \
            fprintf(stderr, "\n");                                          \
            ++failures;                                                     \
        }                                                                   \
    } while (0)

    std::map<std::string, std::string> args;
    std::string arg(const char *key) {
        auto it = args.find(key);
        if (it == args.end()) {
            fprintf(stderr, "test_phase3: --%s is required\n", key);
            exit(2);
        }
        return it->second;
    }

    // ---- small helpers ------------------------------------------------------------------------------------------------------------

    bool fileExists(const std::string &p) {
        struct stat st{};
        return stat(p.c_str(), &st) == 0;
    }

    std::string readFile(const std::string &p, bool *ok = nullptr) {
        std::ifstream f(p, std::ios::binary);
        std::stringstream ss;
        ss << f.rdbuf();
        if (ok != nullptr)
            *ok = (bool)f;
        return ss.str();
    }

    void writeFile(const std::string &p, const std::string &bytes) {
        std::ofstream f(p, std::ios::binary);
        f.write(bytes.data(), (std::streamsize)bytes.size());
    }

    std::vector<std::string> listDir(const std::string &dir) {
        std::vector<std::string> names;
        if (DIR *d = opendir(dir.c_str())) {
            while (dirent *e = readdir(d))
                if (strcmp(e->d_name, ".") != 0 && strcmp(e->d_name, "..") != 0)
                    names.push_back(e->d_name);
            closedir(d);
        }
        std::sort(names.begin(), names.end());
        return names;
    }

    std::string baseName(const std::string &p) {
        const size_t s = p.rfind('/');
        return s == std::string::npos ? p : p.substr(s + 1);
    }

    // SHA-256 (FIPS 180-4), for the platform's shaders.sha256
    std::string sha256(const std::string &data) {
        static const uint32_t K[64] = {0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01, 0x243185be,
                                       0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174, 0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa,
                                       0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967, 0x27b70a85,
                                       0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, 0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3,
                                       0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070, 0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f,
                                       0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};
        uint32_t h[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
        std::string msg = data;
        const uint64_t bits = (uint64_t)data.size() * 8;
        msg += (char)0x80;
        while (msg.size() % 64 != 56)
            msg += (char)0;
        for (int i = 7; i >= 0; --i)
            msg += (char)((bits >> (i * 8)) & 0xFF);
        auto rotr = [](uint32_t x, int n) { return (x >> n) | (x << (32 - n)); };
        for (size_t off = 0; off < msg.size(); off += 64) {
            uint32_t w[64];
            for (int i = 0; i < 16; ++i)
                w[i] = ((uint32_t)(uint8_t)msg[off + i * 4] << 24) | ((uint32_t)(uint8_t)msg[off + i * 4 + 1] << 16) | ((uint32_t)(uint8_t)msg[off + i * 4 + 2] << 8) | (uint32_t)(uint8_t)msg[off + i * 4 + 3];
            for (int i = 16; i < 64; ++i) {
                const uint32_t s0 = rotr(w[i - 15], 7) ^ rotr(w[i - 15], 18) ^ (w[i - 15] >> 3), s1 = rotr(w[i - 2], 17) ^ rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
                w[i] = w[i - 16] + s0 + w[i - 7] + s1;
            }
            uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4], f = h[5], g = h[6], hh = h[7];
            for (int i = 0; i < 64; ++i) {
                const uint32_t S1 = rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25), ch = (e & f) ^ (~e & g), t1 = hh + S1 + ch + K[i] + w[i];
                const uint32_t S0 = rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22), mj = (a & b) ^ (a & c) ^ (b & c), t2 = S0 + mj;
                hh = g, g = f, f = e, e = d + t1, d = c, c = b, b = a, a = t1 + t2;
            }
            h[0] += a, h[1] += b, h[2] += c, h[3] += d, h[4] += e, h[5] += f, h[6] += g, h[7] += hh;
        }
        char out[65];
        for (int i = 0; i < 8; ++i)
            snprintf(out + i * 8, 9, "%08x", h[i]);
        return out;
    }

    size_t residentKB() {
#if defined(__APPLE__)
        mach_task_basic_info_data_t info;
        mach_msg_type_number_t count = MACH_TASK_BASIC_INFO_COUNT;
        if (task_info(mach_task_self(), MACH_TASK_BASIC_INFO, (task_info_t)&info, &count) != KERN_SUCCESS)
            return 0;
        return (size_t)(info.resident_size / 1024);
#else
        long total = 0, resident = 0;
        FILE *f = fopen("/proc/self/statm", "r");
        if (f == nullptr)
            return 0;
        if (fscanf(f, "%ld %ld", &total, &resident) != 2)
            resident = 0;
        fclose(f);
        return (size_t)resident * (size_t)(sysconf(_SC_PAGESIZE) / 1024);
#endif
    }

    // ---- the library through its C API --------------------------------------------------------------------------------------------

    struct SLog {
            std::vector<std::string> texts;
    };
    void callback(void *user, const OrRslcDiagnostic *d) {
        static_cast<SLog *>(user)->texts.push_back(d->text);
    }

    OrRslcSession *makeSession(SLog *log) {
        OrRslcSessionDesc desc{};
        desc.structSize = sizeof(desc);
        desc.apiVersion = OR_RSLC_API_VERSION;
        desc.callback = log != nullptr ? callback : nullptr;
        desc.callbackUser = log;
        OrRslcSession *s = nullptr;
        if (orRslcSessionCreate(&desc, &s) != OR_STATUS_OK)
            return nullptr;
        return s;
    }

    struct SRun {
            OrStatus status = OR_STATUS_ERROR;
            std::string object, shaderName;
            uint32_t errors = 0, preprocessErrors = 0;
            bool hasObject = false;
    };

    struct SOpts {
            std::vector<std::string> includes, shadeops, defines;
            OrRslcFormat format = OR_RSLC_FORMAT_RSLO;
    };

    // One compile. inputPath/outputPath empty = memory (input then comes from `source` and `logical`).
    SRun compileOne(OrRslcSession *session, const SOpts &o, const std::string &inputPath, const std::string &source, const std::string &logical, const std::string &outputPath) {
        std::vector<const char *> inc, shade, def;
        for (const std::string &s : o.includes)
            inc.push_back(s.c_str());
        for (const std::string &s : o.shadeops)
            shade.push_back(s.c_str());
        for (const std::string &s : o.defines)
            def.push_back(s.c_str());
        OrRslcOptions opt{};
        opt.structSize = sizeof(opt);
        opt.includeDirs = inc.data();
        opt.numIncludeDirs = inc.size();
        opt.shadeopDirs = shade.data();
        opt.numShadeopDirs = shade.size();
        opt.defines = def.data();
        opt.numDefines = def.size();
        opt.format = o.format;
        OrRslcInput in{};
        in.structSize = sizeof(in);
        if (!inputPath.empty()) {
            in.kind = OR_RSLC_INPUT_PATH;
            in.path = inputPath.c_str();
        }
        else {
            in.kind = OR_RSLC_INPUT_MEMORY;
            in.data = source.data();
            in.size = source.size();
            in.name = logical.empty() ? nullptr : logical.c_str();
        }
        OrRslcOutput out{};
        out.structSize = sizeof(out);
        out.kind = outputPath.empty() ? OR_RSLC_OUTPUT_MEMORY : OR_RSLC_OUTPUT_PATH;
        out.path = outputPath.empty() ? nullptr : outputPath.c_str();
        OrRslcResult *r = nullptr;
        SRun run;
        run.status = orRslcCompile(session, &opt, &in, outputPath.empty() ? nullptr : &out, &r);
        if (r != nullptr) {
            uint32_t w = 0, d = 0;
            orRslcResultCounts(r, &run.errors, &w, &d);
            run.preprocessErrors = orRslcResultPreprocessErrors(r);
            run.shaderName = orRslcResultShaderName(r);
            if (outputPath.empty()) {
                const void *data = nullptr;
                size_t size = 0;
                if (orRslcResultObject(r, &data, &size) == OR_STATUS_OK && data != nullptr) {
                    run.object.assign((const char *)data, size);
                    run.hasObject = true;
                }
            }
            else if (run.status == OR_STATUS_OK) {
                run.object = readFile(outputPath, &run.hasObject);
            }
            orRslcResultRelease(r);
        }
        return run;
    }

    bool offersSlo() {
        OrRslcCapabilities c{};
        c.structSize = sizeof(c);
        return orRslcCapabilities(&c) == OR_STATUS_OK && (c.formats & (1u << OR_RSLC_FORMAT_SLO)) != 0;
    }

    // The 138 shaders: the shipped library (--shaders, --objects) and the test-only shaders moved out of it by GitHub #290
    // (--test-shaders, --test-objects; optional). A name is in one of the two directories.
    bool isTestShader(const std::string &n) {
        if (args.find("test-shaders") == args.end())
            return false;
        std::ifstream f(arg("test-shaders") + "/" + n + ".sl");
        return f.good();
    }
    std::string sourceOf(const std::string &n) { return (isTestShader(n) ? arg("test-shaders") : arg("shaders")) + "/" + n + ".sl"; }
    std::string objectDirOf(const std::string &n) { return isTestShader(n) ? arg("test-objects") : arg("objects"); }

    std::vector<std::string> shaderNames() {
        std::vector<std::string> names;
        std::vector<std::string> dirs = {arg("shaders")};
        if (args.find("test-shaders") != args.end())
            dirs.push_back(arg("test-shaders"));
        for (const std::string &d : dirs)
            for (const std::string &f : listDir(d))
                if (f.size() > 3 && f.compare(f.size() - 3, 3, ".sl") == 0)
                    names.push_back(f.substr(0, f.size() - 3));
        std::sort(names.begin(), names.end());
        return names;
    }

    const char *extOf(OrRslcFormat f) { return f == OR_RSLC_FORMAT_SLO ? "slo" : "rslo"; }

    std::map<std::string, std::string> loadHashes() {
        std::map<std::string, std::string> m;
        std::istringstream in(readFile(arg("hashes")));
        std::string hash, name;
        while (in >> hash >> name)
            m[name] = hash;
        return m;
    }

    // The include list of a shipped shader: its own directory (a quoted include such as "includes/displacement.slh" is relative to it; a memory input has no
    // directory of its own, so the caller names it, and every route compiles with the same list) and shaders/includes.
    SOpts shaderOptions(OrRslcFormat f) {
        SOpts o;
        o.includes = {arg("includes"), arg("shaders")};
        o.format = f;
        return o;
    }

    // ---- bytes137 -----------------------------------------------------------------------------------------------------------------

    void modeBytes() {
        const auto hashes = loadHashes();
        EXPECT(hashes.size() > 200);
        SLog log;
        OrRslcSession *s = makeSession(&log);
        EXPECT(s != nullptr);
        std::vector<OrRslcFormat> formats = {OR_RSLC_FORMAT_RSLO};
        if (offersSlo())
            formats.push_back(OR_RSLC_FORMAT_SLO);
        const auto names = shaderNames();
        EXPECT_MSG(names.size() == 138, "%zu shaders", names.size());
        size_t compared = 0;
        const std::string work = "bytes-work";
        mkdir(work.c_str(), 0777);

        // item: a source, its options, the oshader object, and where the reference and the hash lines are
        struct SItem {
                std::string label, source, objectName, oshaderObject, reference;
                SOpts opts;
        };
        for (OrRslcFormat f : formats) {
            std::vector<SItem> items;
            for (const std::string &n : names) {
                SItem it;
                it.label = n;
                it.source = sourceOf(n);
                it.objectName = n + "." + extOf(f);
                it.oshaderObject = objectDirOf(n) + "/" + it.objectName;
                if (f == OR_RSLC_FORMAT_RSLO)
                    it.reference = std::string(arg("references")) + "/" + n + ".rslo";
                it.opts = shaderOptions(f);
                items.push_back(it);
            }
            if (f == OR_RSLC_FORMAT_RSLO) { // the two shadeop probes (.rslo only: the manifest has no .slo of them)
                SItem a;
                a.label = "probe";
                a.source = arg("probe");
                a.objectName = "probe.rslo";
                a.oshaderObject = std::string(arg("probe-objects")) + "/probe.rslo";
                a.opts.includes = {arg("shadeop-a"), arg("shadeop-b")};
                a.opts.shadeops = {arg("shadeop-b"), arg("shadeop-a")}; // oshader's -I order: the last -I first
                items.push_back(a);
                SItem b;
                b.label = "probe_two";
                b.source = arg("probe-two");
                b.objectName = "probe_two.rslo";
                b.oshaderObject = std::string(arg("probe-objects")) + "/probe_two.rslo";
                b.opts.includes = {arg("shadeop-legacy")};
                b.opts.shadeops = {arg("shadeop-legacy")};
                items.push_back(b);
            }
            size_t good = 0;
            for (const SItem &it : items) {
                bool ok = false;
                const std::string source = readFile(it.source, &ok);
                EXPECT_MSG(ok && !source.empty(), "%s: no source", it.source.c_str());
                const std::string expected = readFile(it.oshaderObject, &ok);
                EXPECT_MSG(ok && !expected.empty(), "%s: oshader's object is missing: build the tree first", it.oshaderObject.c_str());
                if (!it.reference.empty()) {
                    bool rok = false;
                    EXPECT_MSG(readFile(it.reference, &rok) == expected && rok, "%s differs from its reference", it.objectName.c_str());
                }
                auto h = hashes.find(it.objectName);
                EXPECT_MSG(h != hashes.end() && h->second == sha256(expected), "%s: oshader's object does not match the sha256 line", it.objectName.c_str());
                const std::string outPath = work + "/" + it.objectName;
                struct {
                        const char *name;
                        bool memoryIn, memoryOut;
                } routes[] = {{"path-to-memory", false, true}, {"memory-to-memory", true, true}, {"path-to-path", false, false}, {"memory-to-path", true, false}};
                for (const auto &r : routes) {
                    remove(outPath.c_str());
                    SRun run = compileOne(s, it.opts, r.memoryIn ? "" : it.source, source, baseName(it.source), r.memoryOut ? "" : outPath);
                    ++compared;
                    EXPECT_MSG(run.status == OR_STATUS_OK && run.hasObject && run.object == expected, "%s (%s): status %d, %zu bytes, expected %zu", it.objectName.c_str(), r.name, (int)run.status, run.object.size(),
                               expected.size());
                    if (run.object == expected)
                        ++good;
                }
            }
            printf("Compiler_Bytes137 %s: %zu items (%zu shaders), %zu of %zu routes equal\n", extOf(f), items.size(), names.size(), good, items.size() * 4);
        }
        orRslcSessionDestroy(s);
        EXPECT(compared > 500 * formats.size());
    }

    // ---- samename -----------------------------------------------------------------------------------------------------------------

    void modeSameName() {
        const std::string src = "surface samename(float Kd = 0.5) { Ci = Kd * Cs; Oi = Os; }\n";
        mkdir("dirA", 0777);
        mkdir("dirB-with-a-longer-name", 0777);
        writeFile("dirA/first-name.sl", src);
        writeFile("dirB-with-a-longer-name/second.sl", src);
        std::vector<OrRslcFormat> formats = {OR_RSLC_FORMAT_RSLO};
        if (offersSlo())
            formats.push_back(OR_RSLC_FORMAT_SLO);
        for (OrRslcFormat f : formats) {
            SLog log;
            OrRslcSession *s = makeSession(&log);
            SOpts o;
            o.format = f;
            SRun a = compileOne(s, o, "", src, "dirA/first-name.sl", "");
            SRun b = compileOne(s, o, "", src, "completely/other/logical-name.sl", "");
            SRun c = compileOne(s, o, "", src, "", ""); // the default name, "<memory>"
            SRun d = compileOne(s, o, "dirA/first-name.sl", "", "", "");
            SRun e = compileOne(s, o, "dirB-with-a-longer-name/second.sl", "", "", "");
            SRun g = compileOne(s, o, "dirA/first-name.sl", "", "", std::string("out-1.") + extOf(f));
            SRun h = compileOne(s, o, "dirB-with-a-longer-name/second.sl", "", "", std::string("out-longer-temporary-candidate-2.") + extOf(f));
            for (const SRun *r : {&a, &b, &c, &d, &e, &g, &h})
                EXPECT_MSG(r->status == OR_STATUS_OK && r->hasObject, "%s: status %d", extOf(f), (int)r->status);
            EXPECT_MSG(a.object == b.object && a.object == c.object && a.object == d.object && a.object == e.object && a.object == g.object && a.object == h.object, "%s: the objects differ with the name or directory", extOf(f));
            for (const char *needle : {"first-name", "second", "logical-name", "dirA", "dirB", "<memory>", ".tmp-", "rslc-tmp", "out-1", "candidate"})
                EXPECT_MSG(a.object.find(needle) == std::string::npos, "%s: the object contains '%s'", extOf(f), needle);
            orRslcSessionDestroy(s);
        }
    }

    // ---- order --------------------------------------------------------------------------------------------------------------------

    void modeOrder() {
        const auto names = shaderNames();
        std::vector<OrRslcFormat> formats = {OR_RSLC_FORMAT_RSLO};
        if (offersSlo())
            formats.push_back(OR_RSLC_FORMAT_SLO);
        for (OrRslcFormat f : formats) {
            std::map<std::string, std::string> fresh, sources;
            for (const std::string &n : names) {
                bool ok = false;
                fresh[n] = readFile(objectDirOf(n) + "/" + n + "." + extOf(f), &ok);
                EXPECT(ok);
                sources[n] = readFile(sourceOf(n));
            }
            std::vector<std::vector<std::string>> orders(3, names);
            std::reverse(orders[1].begin(), orders[1].end());
            std::rotate(orders[2].begin(), orders[2].begin() + orders[2].size() / 3, orders[2].end());
            for (size_t i = 0; i + 1 < orders[2].size(); i += 2)
                std::swap(orders[2][i], orders[2][i + 1]);
            SLog log;
            OrRslcSession *s = makeSession(&log); // one session for all three orders
            const SOpts o = shaderOptions(f);
            size_t good = 0, runs = 0;
            for (size_t k = 0; k < orders.size(); ++k) {
                for (size_t i = 0; i < orders[k].size(); ++i) {
                    const std::string &n = orders[k][i];
                    SRun r = compileOne(s, o, "", sources[n], n + ".sl", "");
                    ++runs;
                    EXPECT_MSG(r.status == OR_STATUS_OK && r.object == fresh[n], "%s order %zu position %zu: not the fresh-process bytes (status %d)", n.c_str(), k, i, (int)r.status);
                    if (r.object == fresh[n])
                        ++good;
                    if (i % 7 == 3) { // a failing compile between two good ones
                        SRun bad = compileOne(s, o, "", "surface broken( { Ci = ; }\n", "broken.sl", "");
                        EXPECT(bad.status == OR_STATUS_ERROR && !bad.hasObject);
                    }
                }
            }
            printf("Compiler_OrderIndependence %s: %zu of %zu equal the fresh-process bytes\n", extOf(f), good, runs);
            orRslcSessionDestroy(s);
        }
    }

    // ---- nopartial ----------------------------------------------------------------------------------------------------------------

    void modeNoPartial() {
        mkdir("scratch", 0777);
        writeFile("scratch/parse-error.sl", "surface broken( { Ci = ; }\n");
        writeFile("scratch/hash-error.sl", "#error stop here\nsurface s() { Ci = 1; Oi = 1; }\n");
        writeFile("scratch/good.sl", "surface good() { Ci = 1; Oi = 1; }\n");
        std::vector<OrRslcFormat> formats = {OR_RSLC_FORMAT_RSLO};
        if (offersSlo())
            formats.push_back(OR_RSLC_FORMAT_SLO);
        for (OrRslcFormat f : formats) {
            SLog log;
            OrRslcSession *s = makeSession(&log);
            SOpts o;
            o.format = f;
            const auto before = listDir("scratch");
            for (const char *bad : {"scratch/parse-error.sl", "scratch/hash-error.sl"}) {
                SRun r = compileOne(s, o, bad, "", "", std::string("scratch/out-bad.") + extOf(f));
                EXPECT_MSG(r.status == OR_STATUS_ERROR, "%s: status %d", bad, (int)r.status);
                EXPECT_MSG(listDir("scratch") == before, "%s: the directory changed (a file or a temporary was left)", bad);
                r = compileOne(s, o, "", readFile(bad), "bad.sl", "");
                EXPECT_MSG(r.status == OR_STATUS_ERROR && !r.hasObject, "%s: memory", bad);
                EXPECT_MSG(listDir("scratch") == before, "%s: a memory compile touched the directory", bad);
            }
            // an existing output is not replaced by a failing compile
            writeFile(std::string("scratch/keep.") + extOf(f), "previous object");
            const auto withKeep = listDir("scratch");
            SRun k = compileOne(s, o, "scratch/parse-error.sl", "", "", std::string("scratch/keep.") + extOf(f));
            EXPECT(k.status == OR_STATUS_ERROR);
            EXPECT(readFile(std::string("scratch/keep.") + extOf(f)) == "previous object");
            EXPECT(listDir("scratch") == withKeep);
            // a memory output creates no file; a good path output leaves only the target
            SRun m = compileOne(s, o, "scratch/good.sl", "", "", "");
            EXPECT(m.status == OR_STATUS_OK && m.hasObject);
            EXPECT(listDir("scratch") == withKeep);
            SRun g = compileOne(s, o, "scratch/good.sl", "", "", std::string("scratch/good-out.") + extOf(f));
            EXPECT(g.status == OR_STATUS_OK && g.object == m.object);
            auto after = listDir("scratch");
            auto expect = withKeep;
            expect.push_back(std::string("good-out.") + extOf(f));
            std::sort(expect.begin(), expect.end());
            EXPECT_MSG(after == expect, "a successful path output left %zu entries, expected %zu", after.size(), expect.size());
            // an output in a directory that does not exist: an error, and nothing created
            SRun nd = compileOne(s, o, "scratch/good.sl", "", "", "scratch/no-such-dir/out.rslo");
            EXPECT(nd.status != OR_STATUS_OK);
            EXPECT(!fileExists("scratch/no-such-dir"));
            orRslcSessionDestroy(s);
            for (const std::string &n : listDir("scratch"))
                remove(("scratch/" + n).c_str());
            writeFile("scratch/parse-error.sl", "surface broken( { Ci = ; }\n");
            writeFile("scratch/hash-error.sl", "#error stop here\nsurface s() { Ci = 1; Oi = 1; }\n");
            writeFile("scratch/good.sl", "surface good() { Ci = 1; Oi = 1; }\n");
        }
    }

    // ---- noenv --------------------------------------------------------------------------------------------------------------------

    struct SSnap {
            OrStatus status;
            std::string object;
            std::vector<std::string> texts;
            uint32_t errors, ppErrors;
    };

    // One compile in a fresh session. The sources live in files of the working directory and the route is path to path, which every phase
    // of the library supports: the environment test does not depend on the memory route.
    SSnap snapshot(const SOpts &o, const std::string &path, const std::string &, const std::string &) {
        SLog log;
        OrRslcSession *s = makeSession(&log);
        const std::string out = std::string("noenv-out.") + (o.format == OR_RSLC_FORMAT_SLO ? "slo" : "rslo");
        remove(out.c_str());
        SRun r = compileOne(s, o, path, "", "", out);
        orRslcSessionDestroy(s);
        remove(out.c_str());
        return {r.status, r.object, log.texts, r.errors, r.preprocessErrors};
    }

    void modeNoEnv() {
        const char *vars[] = {"OPENRENDER_DUMP_IR", "PPINC", "SHADERS_INCLUDE", "ORENDER_INSTR_LEVEL"};
        for (const char *v : vars)
            unsetenv(v);
        std::vector<OrRslcFormat> formats = {OR_RSLC_FORMAT_RSLO};
        if (offersSlo())
            formats.push_back(OR_RSLC_FORMAT_SLO);
        const std::string incSource = "#include \"rsl_hidden_include_probe.h\"\nsurface s() { Ci = HIDDEN_COLOR; Oi = 1; }\n";
        mkdir("hidden", 0777);
        writeFile("hidden/rsl_hidden_include_probe.h", "#define HIDDEN_COLOR color(1,0,0)\n");
        const std::string plastic = std::string(arg("shaders")) + "/plastic.sl";
        writeFile("noenv-inc.sl", incSource);
        writeFile("noenv-sys.sl", "#include <limits.h>\nsurface s() { Ci = 1; Oi = 1; }\n");
        for (OrRslcFormat f : formats) {
            SOpts withInc = shaderOptions(f), none;
            none.format = f;
            // baseline with the variables unset
            SSnap b1 = snapshot(withInc, plastic, "", "");
            SSnap b2 = snapshot(none, "noenv-inc.sl", "", "");
            EXPECT(b1.status == OR_STATUS_OK);
            // the header is found only by an include directory the caller passes; the environment and /usr/include never supply it
            EXPECT_MSG(b2.status == OR_STATUS_ERROR && b2.ppErrors > 0, "no include directory: status %d, %u preprocessor errors", (int)b2.status, b2.ppErrors);
            SSnap b3 = snapshot(none, "noenv-sys.sl", "", "");
            EXPECT_MSG(b3.status == OR_STATUS_ERROR && b3.ppErrors > 0, "a system header: the library has no built-in include directory (status %d)", (int)b3.status);
            // hostile values
            setenv("OPENRENDER_DUMP_IR", "1", 1);
            setenv("PPINC", (std::string(arg("includes")) + ";" + std::string(getcwd(nullptr, 0)) + "/hidden;/usr/include").c_str(), 1);
            setenv("SHADERS_INCLUDE", (std::string(getcwd(nullptr, 0)) + "/hidden").c_str(), 1);
            setenv("ORENDER_INSTR_LEVEL", "999999", 1);
            SSnap h1 = snapshot(withInc, plastic, "", "");
            SSnap h2 = snapshot(none, "noenv-inc.sl", "", "");
            SSnap h3 = snapshot(none, "noenv-sys.sl", "", "");
            for (const char *v : vars)
                unsetenv(v);
            EXPECT_MSG(h1.status == b1.status && h1.object == b1.object && h1.texts == b1.texts, "%s: the environment changed a good compile", extOf(f));
            EXPECT_MSG(h2.status == b2.status && h2.object == b2.object && h2.texts == b2.texts, "%s: PPINC or SHADERS_INCLUDE changed an include search (status %d, %zu records)", extOf(f), (int)h2.status, h2.texts.size());
            EXPECT_MSG(h3.status == b3.status && h3.texts == b3.texts, "%s: PPINC changed a system include", extOf(f));
        }
    }

    // The route the concurrency test compiles through: memory to memory, or (RSLC_TEST_ROUTE=path in the environment, the red evidence of the unlocked interim pipeline) path to path.
    SRun compileShaderRoute(OrRslcSession *s, const SOpts &o, const std::string &name, const std::string &source, const std::string &tag) {
        if (getenv("RSLC_TEST_ROUTE") == nullptr || strcmp(getenv("RSLC_TEST_ROUTE"), "path") != 0)
            return compileOne(s, o, "", source, name + ".sl", "");
        const std::string out = "conc-" + tag + "-" + name + "." + extOf(o.format);
        SRun r = compileOne(s, o, sourceOf(name), "", "", out);
        remove(out.c_str());
        return r;
    }

    // ---- concurrency --------------------------------------------------------------------------------------------------------------

    thread_local int nestedStatusSeen = -1, nestedDetectSeen = -1;
    OrRslcSession *otherSession = nullptr;

    void nestingCallback(void *user, const OrRslcDiagnostic *) {
        static_cast<SLog *>(user)->texts.push_back("record");
        OrRslcInput in{};
        in.structSize = sizeof(in);
        in.kind = OR_RSLC_INPUT_MEMORY;
        const char *src = "surface s() { Ci = 1; Oi = 1; }\n";
        in.data = src;
        in.size = strlen(src);
        OrRslcResult *r = nullptr;
        nestedStatusSeen = (int)orRslcCompile(otherSession, nullptr, &in, nullptr, &r); // another session: a global lock would deadlock
        orRslcResultRelease(r);
        OrRslcLanguage level;
        r = nullptr;
        nestedDetectSeen = (int)orRslcDetectLanguage(otherSession, nullptr, &in, &level, &r);
        orRslcResultRelease(r);
    }

    void modeConcurrency() {
        const auto names = shaderNames();
        std::vector<OrRslcFormat> formats = {OR_RSLC_FORMAT_RSLO};
        if (offersSlo())
            formats.push_back(OR_RSLC_FORMAT_SLO);
        std::map<std::string, std::string> sources;
        for (const std::string &n : names)
            sources[n] = readFile(sourceOf(n));
        for (OrRslcFormat f : formats) {
            // serial run: bytes and records per shader
            std::map<std::string, std::string> serial;
            std::map<std::string, std::vector<std::string>> serialRecords;
            {
                SLog log;
                OrRslcSession *s = makeSession(&log);
                for (const std::string &n : names) {
                    log.texts.clear();
                    SRun r = compileShaderRoute(s, shaderOptions(f), n, sources[n], "serial");
                    EXPECT(r.status == OR_STATUS_OK);
                    serial[n] = r.object;
                    serialRecords[n] = log.texts;
                }
                orRslcSessionDestroy(s);
            }
            std::atomic<int> bad{0};
            std::vector<std::thread> threads;
            for (int t = 0; t < 4; ++t)
                threads.emplace_back([&, t] {
                    SLog log;
                    OrRslcSession *s = makeSession(&log);
                    for (size_t i = 0; i < names.size(); ++i) {
                        const std::string &n = names[(i + (size_t)t * 31) % names.size()];
                        log.texts.clear();
                        SRun r = compileShaderRoute(s, shaderOptions(f), n, sources[n], std::to_string(t));
                        if (r.status != OR_STATUS_OK || r.object != serial[n] || log.texts != serialRecords[n])
                            ++bad;
                    }
                    orRslcSessionDestroy(s);
                });
            for (std::thread &th : threads)
                th.join();
            EXPECT_MSG(bad == 0, "%s: %d of %zu concurrent compiles differ from the serial run", extOf(f), bad.load(), names.size() * 4);
        }
        // a call from inside the callback returns BAD_ARGUMENT, never a deadlock (another session too, and detect)
        {
            SLog outer, inner;
            OrRslcSessionDesc desc{};
            desc.structSize = sizeof(desc);
            desc.apiVersion = OR_RSLC_API_VERSION;
            desc.callback = nestingCallback;
            desc.callbackUser = &outer;
            OrRslcSession *s = nullptr;
            EXPECT(orRslcSessionCreate(&desc, &s) == OR_STATUS_OK);
            otherSession = makeSession(&inner);
            SRun r = compileOne(s, SOpts(), "", "surface s() { Ci = undefinedname; Oi = 1; }\n", "nest.sl", "");
            EXPECT(r.status == OR_STATUS_ERROR);
            EXPECT_MSG(nestedStatusSeen == (int)OR_STATUS_BAD_ARGUMENT, "a compile from inside the callback returned %d", nestedStatusSeen);
            EXPECT_MSG(nestedDetectSeen == (int)OR_STATUS_BAD_ARGUMENT, "a detect from inside the callback returned %d", nestedDetectSeen);
            orRslcSessionDestroy(otherSession);
            orRslcSessionDestroy(s);
        }
    }

    // ---- repeat -------------------------------------------------------------------------------------------------------------------

    void modeRepeat(bool failing) {
        const size_t limitKB = (size_t)atol(arg("growth-kb").c_str());
        EXPECT(limitKB > 0);
        const std::string plastic = readFile(std::string(arg("shaders")) + "/plastic.sl");
        const struct {
                const char *label;
                std::string source;
        } cases[] = {{"parse-error", "surface broken( { Ci = ; }\n"}, {"#error", "#error repeated\nsurface s() { Ci = 1; Oi = 1; }\n"}};
        const size_t n = failing ? 2 : 1;
        for (size_t c = 0; c < n; ++c) {
            SLog log;
            OrRslcSession *s = makeSession(nullptr);
            const std::string &source = failing ? cases[c].source : plastic;
            const SOpts o = shaderOptions(OR_RSLC_FORMAT_RSLO);
            std::string first;
            size_t at100 = 0, at1000 = 0;
            bool identical = true;
            for (int i = 1; i <= 1000; ++i) {
                SRun r = compileOne(s, o, "", source, "repeat.sl", "");
                if (failing) {
                    EXPECT_MSG(r.status == OR_STATUS_ERROR && !r.hasObject, "compile %d of %s: status %d", i, cases[c].label, (int)r.status);
                }
                else {
                    if (i == 1)
                        first = r.object;
                    if (r.status != OR_STATUS_OK || r.object != first)
                        identical = false;
                }
                if (i == 100)
                    at100 = residentKB();
                if (i == 1000)
                    at1000 = residentKB();
            }
            orRslcSessionDestroy(s);
            const long growth = (long)at1000 - (long)at100;
            printf("%s%s: resident %zu KB at compile 100, %zu KB at 1000: growth %ld KB (limit %zu KB)\n", failing ? "Compiler_RepeatMemoryFailing " : "Compiler_RepeatMemory ", failing ? cases[c].label : "plastic.sl", at100, at1000, growth, limitKB);
            EXPECT_MSG(growth < (long)limitKB, "growth %ld KB reaches the limit %zu KB", growth, limitKB);
            if (!failing)
                EXPECT_MSG(identical && !first.empty(), "the 1,000 objects are not identical");
        }
    }

} // namespace

int main(int argc, char **argv) {
    if (argc < 2) {
        fprintf(stderr, "usage: test_phase3 <mode> [--key=value ...]\n");
        return 2;
    }
    const std::string mode = argv[1];
    for (int i = 2; i < argc; ++i)
        if (!strncmp(argv[i], "--", 2)) {
            const char *eq = strchr(argv[i], '=');
            if (eq != nullptr)
                args[std::string(argv[i] + 2, (size_t)(eq - argv[i] - 2))] = eq + 1;
        }
    if (mode == "bytes137")
        modeBytes();
    else if (mode == "samename")
        modeSameName();
    else if (mode == "order")
        modeOrder();
    else if (mode == "nopartial")
        modeNoPartial();
    else if (mode == "noenv")
        modeNoEnv();
    else if (mode == "concurrency")
        modeConcurrency();
    else if (mode == "repeat")
        modeRepeat(false);
    else if (mode == "repeatfailing")
        modeRepeat(true);
    else {
        fprintf(stderr, "test_phase3: unknown mode '%s'\n", mode.c_str());
        return 2;
    }
    if (failures != 0) {
        fprintf(stderr, "test_phase3 %s: %d failure(s)\n", mode.c_str(), failures);
        return 1;
    }
    printf("test_phase3 %s: ok\n", mode.c_str());
    return 0;
}
