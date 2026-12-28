// Spec 044, Phase 3: see compile_support.h
#include "compile_support.h"

#include <cstdio>

#include "api/frontObserver.h"
#include "rslo.h"

namespace rsl2c {

    namespace {

        // Sets layer1Used when the compiler's context is ready (a white-box stand-in for a layer-1 construct)
        class CForceLayer1 : public rslcapi::IFrontObserver {
            public:
                void onContextReady(CScriptContext &ctx) override { ctx.layer1Used = true; }
        };

        struct SObserverScope {
                rslcapi::IFrontObserver *previous;
                explicit SObserverScope(rslcapi::IFrontObserver *o) : previous(rslcapi::frontObserverSlot()) { rslcapi::frontObserverSlot() = o; }
                ~SObserverScope() { rslcapi::frontObserverSlot() = previous; }
        };

    } // namespace

    bool jitAvailable() {
        OrRslcCapabilities caps{};
        caps.structSize = sizeof(caps);
        return orRslcCapabilities(&caps) == OR_STATUS_OK && (caps.formats & (1u << OR_RSLC_FORMAT_SLO)) != 0;
    }

    SOutcome compileSource(const std::string &source, OrRslcLanguage language, OrRslcFormat format, const char *name, bool forceLayer1) {
        SOutcome out;
        OrRslcSessionDesc desc{};
        desc.structSize = sizeof(desc);
        desc.apiVersion = orRslcApiVersion();
        OrRslcSession *session = nullptr;
        if (orRslcSessionCreate(&desc, &session) != OR_STATUS_OK) {
            fprintf(stderr, "FAIL: orRslcSessionCreate\n");
            return out;
        }
        OrRslcOptions options{};
        options.structSize = sizeof(options);
        options.language = language;
        options.format = format;
        OrRslcInput in{};
        in.structSize = sizeof(in);
        in.kind = OR_RSLC_INPUT_MEMORY;
        in.data = source.data();
        in.size = source.size();
        in.name = name;
        OrRslcResult *result = nullptr;
        CForceLayer1 forcer;
        {
            SObserverScope scope(forceLayer1 ? &forcer : nullptr);
            out.status = orRslcCompile(session, &options, &in, nullptr, &result);
        }
        if (result != nullptr) {
            const size_t n = orRslcResultDiagnosticCount(result);
            for (size_t i = 0; i < n; ++i) {
                OrRslcDiagnostic d{};
                d.structSize = sizeof(d);
                if (orRslcResultDiagnostic(result, i, &d) == OR_STATUS_OK)
                    out.records.push_back({d.severity, d.category, d.sourceName != nullptr ? d.sourceName : "", d.line, d.message != nullptr ? d.message : "", d.text != nullptr ? d.text : ""});
            }
            const void *data = nullptr;
            size_t size = 0;
            if (orRslcResultObject(result, &data, &size) == OR_STATUS_OK && data != nullptr) {
                out.object.assign((const char *)data, size);
                out.haveObject = true;
            }
            OrRslcShaderMetadata md{};
            md.structSize = sizeof(md);
            if (orRslcResultMetadata(result, &md) == OR_STATUS_OK && md.status == OR_RSLC_METADATA_FOUND) {
                out.haveMetadata = true;
                out.metaFormat = md.format != nullptr ? md.format : "";
                out.metaFormatVersion = md.formatVersion != nullptr ? md.formatVersion : "";
                out.metaLanguageVersion = md.languageVersion != nullptr ? md.languageVersion : "";
                out.metaName = md.name != nullptr ? md.name : "";
            }
            orRslcResultRelease(result);
        }
        orRslcSessionDestroy(session);
        return out;
    }

} // namespace rsl2c
