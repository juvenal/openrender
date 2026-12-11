// Spec 052 Phase 5: the tests of the shading runtime library's C API that need nothing but its first public surface (RSLShade.h): the
// version, the struct sizes, the capabilities and the environment half of "no hidden input". One source, two programs (CMakeLists.txt):
//
//   rslshade_test_api            links the SHARED library libRSLShade: what a consumer sees
//   rslshade_test_api_internal   links the static archive libRSLShade_internal and defines RSLS_TEST_INTERNAL: adds what only the library's
//                                own seam shows (api/testSeam.h: what a session kept of the structs it was given)
//
// One program, one mode per ctest entry:
//
//   version       Shade_ApiVersion      FR-006, SC-010: the library's version equals the header's history table's last row; a different
//                                       MAJOR is OR_STATUS_VERSION with a record naming both versions; a newer MINOR loads with one warning
//   structsize    Shade_ApiStructSize   FR-007 (internal program): a smaller structSize is read and written only up to it, 0 is refused,
//                                       every struct of the header has structSize first, and the layout of every struct is pinned
//   capabilities  Shade_Capabilities    FR-009, SC-011: formats, types, shapes, features and limits; .slo exactly when the build has the JIT
//   noenv         (Shade_NoEnvironment) prints a fingerprint of what the first public surface answers; check_no_environment.cmake runs it
//                                       with the environment and with none and compares the two texts
//
// Usage: rslshade_test_api <mode> [--header=<RSLShade.h>] [--have-llvm=0|1]
#include <regex>
#include <set>
#include <thread>

#include "rsls_test_support.h"

#ifdef RSLS_TEST_INTERNAL
#include "api/testSeam.h"
#include "common/algebra.h" // C_EPSILON, C_INFINITY: the defaults of the preview settings are the engine's own
#endif

using namespace rslstest;

namespace {

    std::string argValue(int argc, char **argv, const char *name) {
        const std::string prefix = std::string("--") + name + "=";
        for (int i = 2; i < argc; ++i)
            if (strncmp(argv[i], prefix.c_str(), prefix.size()) == 0)
                return argv[i] + prefix.size();
        return "";
    }

    // The header's text, comments kept
    std::string readHeader(const std::string &path) {
        const std::string text = readFile(path);
        EXPECT_MSG(!text.empty(), "the header " << path << " is unreadable or empty");
        return text;
    }

    // The last version row of the header's history table (a comment: "1.0.0  first version ..." or "| 1.0.0 | ..."), as MAJOR << 16 | MINOR << 8 | PATCH; 0 when none
    uint32_t lastHistoryRow(const std::string &header) {
        const size_t start = header.find("Version history");
        if (start == std::string::npos)
            return 0;
        const size_t end = header.find("*/", start);
        std::istringstream lines(header.substr(start, end == std::string::npos ? std::string::npos : end - start));
        std::string line;
        uint32_t last = 0;
        static const std::regex row(R"(^\s*\*?\s*\|?\s*([0-9]+)\.([0-9]+)\.([0-9]+)\b)");
        while (std::getline(lines, line)) {
            std::smatch m;
            if (std::regex_search(line, m, row))
                last = OR_ABI_VERSION(std::stoul(m[1]), std::stoul(m[2]), std::stoul(m[3]));
        }
        return last;
    }

    // ---- version ----------------------------------------------------------------------------------------------------------------

    void modeVersion(const std::string &headerPath) {
        EXPECT(orRslsApiVersion() == OR_ABI_VERSION(1, 0, 0));
        EXPECT(OR_RSLS_API_VERSION == OR_ABI_VERSION(1, 0, 0));
        EXPECT(OR_RSLS_API_VERSION_MAJOR == 1 && OR_RSLS_API_VERSION_MINOR == 0 && OR_RSLS_API_VERSION_PATCH == 0);
        // the single source: the last row of the header's own history table is the version the function returns (SC-010)
        const uint32_t table = lastHistoryRow(readHeader(headerPath));
        EXPECT_MSG(table != 0, "the header's version history has no row (it must start with the 1.0.0 row)");
        EXPECT_MSG(orRslsApiVersion() == table, "the function says " << orRslsApiVersion() << ", the table's last row " << table);
        // the one rule about the process as a whole is in the header's own words (c-api.md "Version")
        EXPECT(readHeader(headerPath).find("One process, one at a time: in a program that also renders with openRender, destroy every session before RiBegin.") !=
               std::string::npos);

        SLog log;
        OrRslsSessionDesc desc = defaultDesc(&log);
        OrRslsSession *s = nullptr;
        OrRslsResult *r = nullptr;

        desc.apiVersion = 0; // not a version
        EXPECT(orRslsSessionCreate(&desc, &s, &r) == OR_STATUS_BAD_ARGUMENT && s == nullptr);
        orRslsResultRelease(r);
        r = nullptr;

        // another MAJOR: refused, and the record names both versions (the callback and the result hold the same one record)
        for (uint32_t major : {2u, 0u}) {
            log.records.clear();
            desc.apiVersion = OR_ABI_VERSION(major, major == 0 ? 9 : 0, 0);
            EXPECT(orRslsSessionCreate(&desc, &s, &r) == OR_STATUS_VERSION && s == nullptr);
            EXPECT(log.records.size() == 1);
            EXPECT(r != nullptr && orRslsResultDiagnosticCount(r) == 1);
            const std::string theirs = major == 0 ? "0.9.0" : "2.0.0";
            for (const std::vector<SRecord> &records : {log.records, storedRecords(r)}) {
                if (records.empty())
                    continue;
                EXPECT(records[0].severity == OR_RSLS_ERROR && records[0].category == OR_RSLS_CAT_VERSION);
                EXPECT(records[0].message.find(theirs) != std::string::npos);
                EXPECT(records[0].message.find("1.0.0") != std::string::npos);
            }
            orRslsResultRelease(r);
            r = nullptr;
        }

        // a newer MINOR: accepted, with one warning record
        log.records.clear();
        desc.apiVersion = OR_ABI_VERSION(1, 1, 0);
        EXPECT(orRslsSessionCreate(&desc, &s, &r) == OR_STATUS_OK && s != nullptr);
        EXPECT(log.records.size() == 1);
        EXPECT(r != nullptr && orRslsResultDiagnosticCount(r) == 1);
        for (const std::vector<SRecord> &records : {log.records, storedRecords(r)}) {
            if (records.empty())
                continue;
            EXPECT(records[0].severity == OR_RSLS_WARNING && records[0].category == OR_RSLS_CAT_VERSION);
            EXPECT(records[0].message.find("1.1.0") != std::string::npos);
        }
        orRslsResultRelease(r);
        r = nullptr;
        orRslsSessionDestroy(s);
        s = nullptr;

        // the library's own version: accepted, silently, with an empty result
        log.records.clear();
        desc.apiVersion = OR_RSLS_API_VERSION;
        EXPECT(orRslsSessionCreate(&desc, &s, &r) == OR_STATUS_OK && s != nullptr);
        EXPECT(log.records.empty());
        EXPECT(r != nullptr && orRslsResultDiagnosticCount(r) == 0 && orRslsResultDroppedCount(r) == 0);
        orRslsResultRelease(r);
        orRslsSessionDestroy(s);

        // no result wanted: the same, and nothing to release
        EXPECT(orRslsSessionCreate(&desc, &s, nullptr) == OR_STATUS_OK && s != nullptr);
        orRslsSessionDestroy(s);

        EXPECT(orRslsSessionCreate(nullptr, &s, nullptr) == OR_STATUS_BAD_ARGUMENT);
        EXPECT(orRslsSessionCreate(&desc, nullptr, nullptr) == OR_STATUS_BAD_ARGUMENT);
        orRslsSessionDestroy(nullptr); // a no-op
        orRslsResultRelease(nullptr);  // a no-op
    }

    // ---- capabilities -----------------------------------------------------------------------------------------------------------

    void modeCapabilities(bool expectLlvm) {
        OrRslsCapabilities c{};
        c.structSize = sizeof(c);
        EXPECT(orRslsCapabilities(&c) == OR_STATUS_OK);
        EXPECT(c.structSize == sizeof(c)); // the library leaves the caller's structSize alone
        EXPECT(c.apiVersion == OR_RSLS_API_VERSION);
        // formats: the .rslo interpreter always, the .slo JIT exactly when the build has LLVM (never silently the other one)
        EXPECT_MSG(c.formats == (OR_RSLS_FORMAT_RSLO | (expectLlvm ? (uint32_t)OR_RSLS_FORMAT_SLO : 0u)), "formats " << c.formats);
        EXPECT(c.hasJit == (expectLlvm ? 1 : 0));
        EXPECT((c.formats & OR_RSLS_FORMAT_SLO) != 0 ? c.hasJit == 1 : c.hasJit == 0);
        EXPECT_MSG(c.shaderTypes == (OR_RSLS_TYPE_SURFACE | OR_RSLS_TYPE_DISPLACEMENT | OR_RSLS_TYPE_LIGHT), "shaderTypes " << c.shaderTypes);
        EXPECT_MSG(c.batchShapes == (OR_RSLS_SHAPE_GRID | OR_RSLS_SHAPE_POINTS), "batchShapes " << c.batchShapes);
        // 1.0 offers none of the reserved features; each reserved bit has the value the contract gives it
        EXPECT(c.features == 0);
        EXPECT(OR_RSLS_FEATURE_NETWORKS == (1u << 0) && OR_RSLS_FEATURE_CLOSURES == (1u << 1) && OR_RSLS_FEATURE_RAYS == (1u << 2));
        EXPECT(OR_RSLS_FEATURE_VOLUME == (1u << 3) && OR_RSLS_FEATURE_AREALIGHTS == (1u << 4) && OR_RSLS_FEATURE_ENV_MEMORY == (1u << 5));
        EXPECT(c.maxGridSizeLimit == 100000);
        EXPECT(c.defaultMaxGridSize == 256);
        // the format values are the contract's: AUTO 0, RSLO 1, SLO 2; the type and shape values are single bits
        EXPECT(OR_RSLS_FORMAT_AUTO == 0 && OR_RSLS_FORMAT_RSLO == 1 && OR_RSLS_FORMAT_SLO == 2);
        EXPECT(OR_RSLS_TYPE_SURFACE == 1 && OR_RSLS_TYPE_DISPLACEMENT == 2 && OR_RSLS_TYPE_LIGHT == 4);
        EXPECT(OR_RSLS_SHAPE_GRID == 1 && OR_RSLS_SHAPE_POINTS == 2);

        // the answer does not change from call to call or with a session open
        OrRslsCapabilities again{};
        again.structSize = sizeof(again);
        EXPECT(orRslsCapabilities(&again) == OR_STATUS_OK && memcmp(&c, &again, sizeof(c)) == 0);
        OrRslsSessionDesc desc = defaultDesc(nullptr);
        OrRslsSession *s = nullptr;
        EXPECT(orRslsSessionCreate(&desc, &s, nullptr) == OR_STATUS_OK && s != nullptr);
        again = OrRslsCapabilities{};
        again.structSize = sizeof(again);
        EXPECT(orRslsCapabilities(&again) == OR_STATUS_OK && memcmp(&c, &again, sizeof(c)) == 0);
        orRslsSessionDestroy(s);

        EXPECT(orRslsCapabilities(nullptr) == OR_STATUS_BAD_ARGUMENT);
        // the reserved features asked for at bind are refused with a record naming the feature: orRslsInstanceCreate does not exist in
        // this phase, so that half is registered with Phase 7's instance tests (T093).
    }

    // ---- no environment -----------------------------------------------------------------------------------------------------------

    // What the first public surface answers, as text: check_no_environment.cmake runs this program with the environment and with none
    void modeNoEnv() {
        OrRslsCapabilities c{};
        c.structSize = sizeof(c);
        const OrStatus caps = orRslsCapabilities(&c);
        printf("capabilities status=%d version=%u formats=%u types=%u shapes=%u features=%u jit=%d max=%u default=%u\n", (int)caps, c.apiVersion, c.formats,
               c.shaderTypes, c.batchShapes, c.features, c.hasJit, c.maxGridSizeLimit, c.defaultMaxGridSize);
        printf("version %u\n", orRslsApiVersion());
        SLog log;
        for (uint32_t version : {OR_RSLS_API_VERSION, OR_ABI_VERSION(1, 1, 0), OR_ABI_VERSION(2, 0, 0), 0u}) {
            OrRslsSessionDesc desc = defaultDesc(&log);
            desc.apiVersion = version;
            OrRslsSession *s = nullptr;
            OrRslsResult *r = nullptr;
            log.records.clear();
            const OrStatus st = orRslsSessionCreate(&desc, &s, &r);
            printf("session version=%u status=%d records=%zu stored=%zu\n", version, (int)st, log.records.size(), r != nullptr ? orRslsResultDiagnosticCount(r) : 0);
            for (const SRecord &rec : log.records)
                printf("  record severity=%d category=%d engine=%d object=[%s] message=[%s]\n", (int)rec.severity, (int)rec.category, rec.engineCode,
                       rec.object.c_str(), rec.message.c_str());
            orRslsResultRelease(r);
            orRslsSessionDestroy(s);
        }
    }

    // ---- struct sizes -------------------------------------------------------------------------------------------------------------

    // Every struct of the header, and what its first member must be. OrRslsField and OrRslsOutput are element types of arrays the caller
    // lays out (a batch's sixteen fields, the list of extra outputs): they have no structSize and never grow within a MAJOR.
    void checkHeaderStructs(const std::string &headerPath) {
        std::string text = readHeader(headerPath);
        // drop comments, so that a member's comment cannot be taken for a member
        for (size_t a; (a = text.find("/*")) != std::string::npos;) {
            const size_t b = text.find("*/", a + 2);
            text.erase(a, b == std::string::npos ? std::string::npos : b + 2 - a);
        }
        static const std::regex structRe(R"(typedef\s+struct\s+(\w+)\s*\{([^}]*)\}\s*(\w+)\s*;)");
        const std::set<std::string> noStructSize = {"OrRslsField", "OrRslsOutput"};
        const std::set<std::string> expected = {"OrRslsCapabilities", "OrRslsDiagnostic", "OrRslsValue", "OrRslsMatrixAnswer", "OrRslsImageInfo",
                                                "OrRslsHostServices", "OrRslsPreviewSettings", "OrRslsSessionDesc", "OrRslsParameter", "OrRslsBindOptions",
                                                "OrRslsField", "OrRslsBatch", "OrRslsOutput", "OrRslsOutputs", "OrRslsEvaluation"};
        std::set<std::string> found;
        for (std::sregex_iterator it(text.begin(), text.end(), structRe), end; it != end; ++it) {
            const std::string tag = (*it)[1], name = (*it)[3], body = (*it)[2];
            found.insert(name);
            EXPECT_MSG(tag == name, "struct " << tag << " is typedef'd as " << name);
            std::string first = body.substr(0, body.find(';'));
            first.erase(0, first.find_first_not_of(" \t\r\n"));
            first.erase(first.find_last_not_of(" \t\r\n") + 1);
            first = std::regex_replace(first, std::regex(R"(\s+)"), " ");
            if (noStructSize.count(name) != 0)
                EXPECT_MSG(first != "uint32_t structSize", name << " is an element type and has no structSize");
            else
                EXPECT_MSG(first == "uint32_t structSize", name << " starts with `" << first << "`, not `uint32_t structSize`");
        }
        EXPECT_MSG(found == expected, "the header's struct list differs from the contract's (" << found.size() << " found, " << expected.size() << " expected)");
    }

#ifdef RSLS_TEST_INTERNAL
    using openrender::rsls::internal::sessionSettings;

    // The layout of every struct, LP64 (macOS arm64 and Linux x86_64 give the same numbers): a change is an ABI change and needs a MAJOR step
    // (or an appended field with the structSize rule) and an edit of this table. Enums are plain C enums of 4 bytes.
    void checkLayout() {
        EXPECT(sizeof(OrRslsSeverity) == 4 && sizeof(OrRslsCategory) == 4 && sizeof(OrRslsQueryStatus) == 4 && sizeof(OrRslsValueType) == 4);
        EXPECT(sizeof(OrRslsScope) == 4 && sizeof(OrRslsSampleType) == 4 && sizeof(OrRslsFormat) == 4 && sizeof(OrRslsShaderType) == 4);
        EXPECT(sizeof(OrRslsVarType) == 4 && sizeof(OrRslsRole) == 4 && sizeof(OrRslsShape) == 4 && sizeof(OrRslsFeature) == 4);
        EXPECT(sizeof(void *) == 8);
        EXPECT(sizeof(OrRslsCapabilities) == 36);
        EXPECT(sizeof(OrRslsDiagnostic) == 32 && offsetof(OrRslsDiagnostic, object) == 16);
        EXPECT(sizeof(OrRslsValue) == 32);
        EXPECT(sizeof(OrRslsMatrixAnswer) == 268);
        EXPECT(sizeof(OrRslsImageInfo) == 20);
        EXPECT(sizeof(OrRslsHostServices) == 88 && offsetof(OrRslsHostServices, user) == 8 && offsetof(OrRslsHostServices, getAttribute) == 16);
        EXPECT(offsetof(OrRslsHostServices, getMatrix) == 24 && offsetof(OrRslsHostServices, resolveTexture) == 32);
        EXPECT(offsetof(OrRslsHostServices, describeImage) == 40 && offsetof(OrRslsHostServices, readImage) == 48 && offsetof(OrRslsHostServices, reservedRays) == 56);
        EXPECT(sizeof(OrRslsPreviewSettings) == 56 && offsetof(OrRslsPreviewSettings, shutterClose) == 8 && offsetof(OrRslsPreviewSettings, perspective) == 12);
        EXPECT(offsetof(OrRslsPreviewSettings, imagePlane) == 16 && offsetof(OrRslsPreviewSettings, worldBmin) == 32 && offsetof(OrRslsPreviewSettings, worldBmax) == 44);
        EXPECT(sizeof(OrRslsSessionDesc) == 88 && offsetof(OrRslsSessionDesc, host) == 8 && offsetof(OrRslsSessionDesc, maxGridSize) == 40);
        EXPECT(offsetof(OrRslsSessionDesc, textureMemory) == 48 && offsetof(OrRslsSessionDesc, diagnostic) == 64 && offsetof(OrRslsSessionDesc, maxStoredDiagnostics) == 80);
        EXPECT(sizeof(OrRslsParameter) == 72);
        EXPECT(sizeof(OrRslsBindOptions) == 96);
        EXPECT(sizeof(OrRslsField) == 16);
        EXPECT(sizeof(OrRslsBatch) == 448);
        EXPECT(sizeof(OrRslsOutput) == 24);
        EXPECT(sizeof(OrRslsOutputs) == 80);
        EXPECT(sizeof(OrRslsEvaluation) == 40);
    }

    // Marker host functions: their addresses are what the session's copy is compared with
    void hostGetAttribute(void *, OrRslsScope, const char *, OrRslsValueType, OrRslsValue *) {}
    void hostGetMatrix(void *, const char *, OrRslsMatrixAnswer *) {}
    int32_t hostResolveTexture(void *, const char *, char *, size_t) { return 0; }
    int32_t hostDescribeImage(void *, const char *, OrRslsImageInfo *) { return 0; }
    int32_t hostReadImage(void *, const char *, void *, size_t) { return 0; }

    void fullHost(OrRslsHostServices &h, void *user) {
        h = OrRslsHostServices{};
        h.structSize = sizeof(h);
        h.user = user;
        h.getAttribute = hostGetAttribute;
        h.getMatrix = hostGetMatrix;
        h.resolveTexture = hostResolveTexture;
        h.describeImage = hostDescribeImage;
        h.readImage = hostReadImage;
    }

    // What a session kept of the host table and the preview settings: nothing past the structSize the caller gave, the documented value
    // for what the caller's struct did not reach
    void checkNestedStructs() {
        int marker = 0;
        // HostServices cut before resolveTexture: getAttribute and getMatrix (and user) are honoured, the three members after the cut are
        // absent although the caller's memory holds non-null pointers there
        {
            OrRslsHostServices host;
            fullHost(host, &marker);
            host.structSize = (uint32_t)offsetof(OrRslsHostServices, resolveTexture);
            OrRslsSessionDesc desc = defaultDesc(nullptr);
            desc.host = &host;
            OrRslsSession *s = nullptr;
            EXPECT(orRslsSessionCreate(&desc, &s, nullptr) == OR_STATUS_OK && s != nullptr);
            if (s != nullptr) {
                const auto &kept = sessionSettings(s).host;
                EXPECT(kept.user == &marker && kept.getAttribute == hostGetAttribute && kept.getMatrix == hostGetMatrix);
                EXPECT(kept.resolveTexture == nullptr && kept.describeImage == nullptr && kept.readImage == nullptr);
                EXPECT(kept.structSize == offsetof(OrRslsHostServices, resolveTexture)); // the size that was read
                orRslsSessionDestroy(s);
            }
        }
        // a full table is kept whole; the copy outlives the caller's struct (it is a copy)
        {
            OrRslsSession *s = nullptr;
            {
                OrRslsHostServices host;
                fullHost(host, &marker);
                OrRslsSessionDesc desc = defaultDesc(nullptr);
                desc.host = &host;
                EXPECT(orRslsSessionCreate(&desc, &s, nullptr) == OR_STATUS_OK && s != nullptr);
                host = OrRslsHostServices{}; // the caller's table is gone
            }
            if (s != nullptr) {
                const auto &kept = sessionSettings(s).host;
                EXPECT(kept.structSize == sizeof(OrRslsHostServices) && kept.readImage == hostReadImage && kept.describeImage == hostDescribeImage);
                EXPECT(kept.resolveTexture == hostResolveTexture && kept.user == &marker);
                orRslsSessionDestroy(s);
            }
        }
        // a host table that is only its structSize: accepted, empty, and nothing past the guard page is read
        {
            SGuarded g(4);
            auto *host = reinterpret_cast<OrRslsHostServices *>(g.at);
            host->structSize = 4;
            OrRslsSessionDesc desc = defaultDesc(nullptr);
            desc.host = host;
            OrRslsSession *s = nullptr;
            EXPECT(orRslsSessionCreate(&desc, &s, nullptr) == OR_STATUS_OK && s != nullptr);
            if (s != nullptr) {
                const auto &kept = sessionSettings(s).host;
                EXPECT(kept.user == nullptr && kept.getAttribute == nullptr && kept.readImage == nullptr);
                orRslsSessionDestroy(s);
            }
        }
        // a host table of structSize 0 is refused, with a record naming the table
        {
            OrRslsHostServices host;
            fullHost(host, &marker);
            host.structSize = 0;
            SLog log;
            OrRslsSessionDesc desc = defaultDesc(&log);
            desc.host = &host;
            OrRslsSession *s = nullptr;
            EXPECT(orRslsSessionCreate(&desc, &s, nullptr) == OR_STATUS_BAD_ARGUMENT && s == nullptr);
            EXPECT(!log.records.empty() && log.records[0].message.find("host") != std::string::npos);
        }
        // a structSize that ends INSIDE a member: the member counts only when it is wholly covered, so the half pointer a naive copy would leave is
        // never followed. The caller's memory past the cut is garbage on purpose (0xA5).
        {
            // a session desc of 12 bytes: `host` (8..16) is cut in half, so it is absent; the apiVersion (4..8) is whole
            std::vector<unsigned char> buf(sizeof(OrRslsSessionDesc), 0xA5);
            auto *d = reinterpret_cast<OrRslsSessionDesc *>(buf.data());
            d->structSize = 12;
            d->apiVersion = OR_RSLS_API_VERSION;
            OrRslsSession *s = nullptr;
            EXPECT(orRslsSessionCreate(d, &s, nullptr) == OR_STATUS_OK && s != nullptr);
            if (s != nullptr) {
                EXPECT(sessionSettings(s).host.structSize == 0 && sessionSettings(s).host.getAttribute == nullptr && sessionSettings(s).host.user == nullptr);
                EXPECT(sessionSettings(s).maxGridSize == 256 && sessionSettings(s).shadeopDirs.empty());
                EXPECT(sessionSettings(s).preview.clipFar == (float)C_INFINITY); // `preview` (16..24) is beyond the cut too
                orRslsSessionDestroy(s);
            }
            // 20 bytes: host (8..16) is whole, preview (16..24) is cut: the host table is read, the preview settings are the defaults
            OrRslsHostServices host;
            fullHost(host, &marker);
            OrRslsPreviewSettings garbage;
            std::memset(&garbage, 0xA5, sizeof(garbage));
            d->host = &host;
            d->preview = &garbage;
            d->structSize = 20;
            EXPECT(orRslsSessionCreate(d, &s, nullptr) == OR_STATUS_OK && s != nullptr);
            if (s != nullptr) {
                EXPECT(sessionSettings(s).host.getAttribute == hostGetAttribute);
                EXPECT(sessionSettings(s).preview.shutterClose == 1.0f && sessionSettings(s).preview.perspective == 1);
                orRslsSessionDestroy(s);
            }
        }
        {
            // a host table of 20 bytes: `user` (8..16) is whole, `getAttribute` (16..24) is cut in half, so it is absent
            std::vector<unsigned char> buf(sizeof(OrRslsHostServices), 0xA5);
            auto *host = reinterpret_cast<OrRslsHostServices *>(buf.data());
            host->structSize = 20;
            host->user = &marker;
            OrRslsSessionDesc desc = defaultDesc(nullptr);
            desc.host = host;
            OrRslsSession *s = nullptr;
            EXPECT(orRslsSessionCreate(&desc, &s, nullptr) == OR_STATUS_OK && s != nullptr);
            if (s != nullptr) {
                const auto &kept = sessionSettings(s).host;
                EXPECT(kept.user == &marker && kept.getAttribute == nullptr && kept.getMatrix == nullptr && kept.reservedRays[0] == nullptr);
                EXPECT(kept.structSize == 16); // the size that was read: rounded down to the last whole member
                orRslsSessionDestroy(s);
            }
        }
        {
            // preview settings of 10 bytes: shutterOpen (4..8) is whole, shutterClose (8..12) is cut, so it has its default
            OrRslsPreviewSettings p;
            std::memset(&p, 0xA5, sizeof(p));
            p.structSize = 10;
            p.shutterOpen = 0.25f;
            OrRslsSessionDesc desc = defaultDesc(nullptr);
            desc.preview = &p;
            OrRslsSession *s = nullptr;
            EXPECT(orRslsSessionCreate(&desc, &s, nullptr) == OR_STATUS_OK && s != nullptr);
            if (s != nullptr) {
                const auto &kept = sessionSettings(s).preview;
                EXPECT(kept.shutterOpen == 0.25f && kept.shutterClose == 1.0f && kept.perspective == 1 && kept.imagePlane == 1.0f);
                orRslsSessionDestroy(s);
            }
        }
        // a non-NULL reserved ray member is refused at session creation, BAD_ARGUMENT with a USAGE record naming "reservedRays"; a member past the
        // structSize the caller gave is not read, so the same non-NULL pointer there is no refusal
        {
            for (size_t slot = 0; slot < 4; ++slot) {
                OrRslsHostServices host;
                fullHost(host, &marker);
                host.reservedRays[slot] = &marker;
                SLog log;
                OrRslsSessionDesc desc = defaultDesc(&log);
                desc.host = &host;
                OrRslsSession *s = nullptr;
                OrRslsResult *r = nullptr;
                EXPECT_MSG(orRslsSessionCreate(&desc, &s, &r) == OR_STATUS_BAD_ARGUMENT && s == nullptr, "reservedRays[" << slot << "]");
                EXPECT(log.records.size() == 1);
                const std::vector<SRecord> stored = storedRecords(r);
                EXPECT(stored.size() == 1);
                for (const std::vector<SRecord> *records : {static_cast<const std::vector<SRecord> *>(&log.records), &stored}) {
                    if (records->empty())
                        continue;
                    EXPECT((*records)[0].severity == OR_RSLS_ERROR && (*records)[0].category == OR_RSLS_CAT_USAGE);
                    EXPECT((*records)[0].message.find("reservedRays") != std::string::npos);
                }
                orRslsResultRelease(r);

                // cut just before the slot: the caller's memory holds the pointer, the library does not read it
                host.structSize = (uint32_t)(offsetof(OrRslsHostServices, reservedRays) + slot * sizeof(void *));
                SLog quiet;
                desc = defaultDesc(&quiet);
                desc.host = &host;
                EXPECT_MSG(orRslsSessionCreate(&desc, &s, nullptr) == OR_STATUS_OK && s != nullptr, "reservedRays[" << slot << "] past the structSize");
                EXPECT(quiet.records.empty());
                orRslsSessionDestroy(s);
            }
        }
        // PreviewSettings cut before `perspective`: shutterOpen and shutterClose are honoured, everything after the cut has its default
        {
            OrRslsPreviewSettings p{};
            p.structSize = (uint32_t)offsetof(OrRslsPreviewSettings, perspective);
            p.shutterOpen = 0.25f;
            p.shutterClose = 0.75f;
            p.perspective = 0;
            p.imagePlane = 2;
            p.dxdPixel = 3;
            p.clipNear = 4;
            p.clipFar = 5;
            for (int i = 0; i < 3; ++i) {
                p.worldBmin[i] = -2;
                p.worldBmax[i] = 2;
            }
            OrRslsSessionDesc desc = defaultDesc(nullptr);
            desc.preview = &p;
            OrRslsSession *s = nullptr;
            EXPECT(orRslsSessionCreate(&desc, &s, nullptr) == OR_STATUS_OK && s != nullptr);
            if (s != nullptr) {
                const auto &kept = sessionSettings(s).preview;
                EXPECT(kept.shutterOpen == 0.25f && kept.shutterClose == 0.75f);
                EXPECT(kept.perspective == 1 && kept.imagePlane == 1.0f && kept.dxdPixel == 1.0f / 256.0f);
                EXPECT(kept.clipNear == (float)C_EPSILON && kept.clipFar == (float)C_INFINITY);
                for (int i = 0; i < 3; ++i)
                    EXPECT(kept.worldBmin[i] == -1.0f && kept.worldBmax[i] == 1.0f);
                orRslsSessionDestroy(s);
            }
        }
        // no preview settings at all: the documented defaults; a full struct: kept whole
        {
            OrRslsSessionDesc desc = defaultDesc(nullptr);
            OrRslsSession *s = nullptr;
            EXPECT(orRslsSessionCreate(&desc, &s, nullptr) == OR_STATUS_OK && s != nullptr);
            if (s != nullptr) {
                const auto &kept = sessionSettings(s).preview;
                EXPECT(kept.shutterOpen == 0.0f && kept.shutterClose == 1.0f && kept.perspective == 1 && kept.imagePlane == 1.0f);
                EXPECT(kept.dxdPixel == 1.0f / 256.0f && kept.clipNear == (float)C_EPSILON && kept.clipFar == (float)C_INFINITY);
                orRslsSessionDestroy(s);
            }
            OrRslsPreviewSettings p{};
            p.structSize = sizeof(p);
            p.shutterOpen = 0.5f;
            p.shutterClose = 0.5f;
            p.perspective = 0;
            p.imagePlane = 3;
            p.dxdPixel = 0.01f;
            p.clipNear = 0.1f;
            p.clipFar = 100;
            p.worldBmin[0] = p.worldBmin[1] = p.worldBmin[2] = -10;
            p.worldBmax[0] = p.worldBmax[1] = p.worldBmax[2] = 10;
            desc.preview = &p;
            EXPECT(orRslsSessionCreate(&desc, &s, nullptr) == OR_STATUS_OK && s != nullptr);
            if (s != nullptr) {
                const auto &kept = sessionSettings(s).preview;
                EXPECT(kept.shutterOpen == 0.5f && kept.perspective == 0 && kept.imagePlane == 3.0f && kept.clipFar == 100.0f);
                EXPECT(kept.worldBmin[1] == -10.0f && kept.worldBmax[2] == 10.0f);
                orRslsSessionDestroy(s);
            }
        }
        // a preview struct of structSize 0 is refused too
        {
            OrRslsPreviewSettings p{};
            SLog log;
            OrRslsSessionDesc desc = defaultDesc(&log);
            desc.preview = &p;
            OrRslsSession *s = nullptr;
            EXPECT(orRslsSessionCreate(&desc, &s, nullptr) == OR_STATUS_BAD_ARGUMENT && s == nullptr);
            EXPECT(!log.records.empty() && log.records[0].message.find("preview") != std::string::npos);
        }
    }
#endif

    void modeStructSize(const std::string &headerPath) {
        checkHeaderStructs(headerPath);
#ifdef RSLS_TEST_INTERNAL
        checkLayout();
        checkNestedStructs();
#endif
        // a session desc of 8 bytes (structSize and apiVersion only): accepted, nothing after it is read (a guard page)
        {
            SGuarded g(8);
            auto *d = reinterpret_cast<OrRslsSessionDesc *>(g.at);
            d->structSize = 8;
            d->apiVersion = OR_RSLS_API_VERSION;
            OrRslsSession *s = nullptr;
            EXPECT(orRslsSessionCreate(d, &s, nullptr) == OR_STATUS_OK && s != nullptr);
            orRslsSessionDestroy(s);
        }
        // a larger structSize than the library knows: accepted (a newer caller)
        {
            std::vector<unsigned char> big(sizeof(OrRslsSessionDesc) + 64, 0);
            auto *d = reinterpret_cast<OrRslsSessionDesc *>(big.data());
            d->structSize = (uint32_t)big.size();
            d->apiVersion = OR_RSLS_API_VERSION;
            OrRslsSession *s = nullptr;
            EXPECT(orRslsSessionCreate(d, &s, nullptr) == OR_STATUS_OK && s != nullptr);
            orRslsSessionDestroy(s);
        }
        // structSize 0 is refused everywhere, and so is one that cannot even hold the apiVersion that the check needs
        {
            OrRslsSessionDesc d{};
            d.apiVersion = OR_RSLS_API_VERSION;
            OrRslsSession *s = nullptr;
            EXPECT(orRslsSessionCreate(&d, &s, nullptr) == OR_STATUS_BAD_ARGUMENT && s == nullptr);
            d.structSize = 4;
            EXPECT(orRslsSessionCreate(&d, &s, nullptr) == OR_STATUS_BAD_ARGUMENT && s == nullptr);
            OrRslsCapabilities c{};
            EXPECT(orRslsCapabilities(&c) == OR_STATUS_BAD_ARGUMENT);
        }
        // capabilities: the library fills min(structSize, sizeof) bytes and no more, and leaves the caller's structSize alone
        {
            SGuarded g(8);
            auto *c = reinterpret_cast<OrRslsCapabilities *>(g.at);
            c->structSize = 8;
            EXPECT(orRslsCapabilities(c) == OR_STATUS_OK);
            EXPECT(c->structSize == 8 && c->apiVersion == OR_RSLS_API_VERSION);
        }
        {
            // cut after `formats`: apiVersion and formats are written, the bytes after the cut keep the caller's canary
            std::vector<unsigned char> buf(sizeof(OrRslsCapabilities), 0xA5);
            auto *c = reinterpret_cast<OrRslsCapabilities *>(buf.data());
            c->structSize = (uint32_t)offsetof(OrRslsCapabilities, shaderTypes);
            EXPECT(orRslsCapabilities(c) == OR_STATUS_OK);
            EXPECT(c->apiVersion == OR_RSLS_API_VERSION && c->formats != 0xA5A5A5A5u);
            for (size_t i = offsetof(OrRslsCapabilities, shaderTypes); i < buf.size(); ++i)
                EXPECT_MSG(buf[i] == 0xA5, "byte " << i << " was written past structSize");
        }
        {
            // a larger struct: the known part is filled, the rest is not touched
            std::vector<unsigned char> buf(sizeof(OrRslsCapabilities) + 32, 0xA5);
            auto *c = reinterpret_cast<OrRslsCapabilities *>(buf.data());
            c->structSize = (uint32_t)buf.size();
            EXPECT(orRslsCapabilities(c) == OR_STATUS_OK && c->maxGridSizeLimit == 100000);
            for (size_t i = sizeof(OrRslsCapabilities); i < buf.size(); ++i)
                EXPECT_MSG(buf[i] == 0xA5, "byte " << i << " was written past the known struct");
        }
        // a diagnostic is filled up to the caller's structSize as well (a library-filled struct: orRslsResultDiagnostic)
        {
            SLog log;
            OrRslsSessionDesc desc = defaultDesc(&log);
            desc.apiVersion = OR_ABI_VERSION(1, 1, 0); // one warning record
            OrRslsSession *s = nullptr;
            OrRslsResult *r = nullptr;
            EXPECT(orRslsSessionCreate(&desc, &s, &r) == OR_STATUS_OK && r != nullptr && orRslsResultDiagnosticCount(r) == 1);
            {
                SGuarded g(8);
                auto *out = reinterpret_cast<OrRslsDiagnostic *>(g.at);
                out->structSize = 8; // structSize and severity only
                EXPECT(orRslsResultDiagnostic(r, 0, out) == OR_STATUS_OK && out->severity == OR_RSLS_WARNING);
            }
            {
                OrRslsDiagnostic out{};
                EXPECT(orRslsResultDiagnostic(r, 0, &out) == OR_STATUS_BAD_ARGUMENT); // structSize 0
                out.structSize = sizeof(out);
                EXPECT(orRslsResultDiagnostic(r, 0, &out) == OR_STATUS_OK && out.message != nullptr && out.object != nullptr);
                EXPECT(orRslsResultDiagnostic(r, 1, &out) == OR_STATUS_BAD_ARGUMENT); // no such record
                EXPECT(orRslsResultDiagnostic(r, 0, nullptr) == OR_STATUS_BAD_ARGUMENT);
                EXPECT(orRslsResultDiagnostic(nullptr, 0, &out) == OR_STATUS_BAD_ARGUMENT);
            }
            orRslsResultRelease(r);
            orRslsSessionDestroy(s);
        }
    }

} // namespace

int main(int argc, char **argv) {
    initFailStream();
    if (argc < 2) {
        fprintf(failStream(), "usage: rslshade_test_api <mode> [--header=<RSLShade.h>] [--have-llvm=0|1]\n");
        return 2;
    }
    const std::string mode = argv[1];
    const std::string header = argValue(argc, argv, "header");
    if (mode == "version")
        modeVersion(header);
    else if (mode == "structsize")
        modeStructSize(header);
    else if (mode == "capabilities")
        modeCapabilities(argValue(argc, argv, "have-llvm") == "1");
    else if (mode == "noenv") {
        modeNoEnv();
        return failures() == 0 ? 0 : 1;
    }
    else {
        fprintf(failStream(), "unknown mode %s\n", mode.c_str());
        return 2;
    }
    return finish(mode.c_str());
}
