// Spec 044, Phase 3: the compile-from-memory helper of the white-box format tests (test_stamp.cpp, test_formats_info.cpp, test_detect.cpp). The public
// API of RSLCompile.h, plus the front end's observer seam (api/frontObserver.h, Phase 2), which is how a test makes the compiler believe a layer-1
// construct was used while no layer-1 construct compiles yet: the observer sets CScriptContext::layer1Used from onContextReady.
//
// The definitions are in compile_support.cpp (a small static library, rsl2_compile_support): they need the compiler's rslo.h, and a program that reads
// objects with the inspection parser (libRSLInfo, test_formats_info.cpp) includes the runtime directory's rslo.h of the same name.
#ifndef TESTS_RSL2_COMPILE_SUPPORT_H
#define TESTS_RSL2_COMPILE_SUPPORT_H

#include <cstdint>
#include <string>
#include <vector>

#include "RSLCompile.h"

namespace rsl2c {

    struct SRecord {
            OrRslcSeverity severity;
            OrRslcCategory category;
            std::string sourceName;
            uint32_t line;
            std::string message;
            std::string text;
    };

    struct SOutcome {
            OrStatus status = OR_STATUS_ERROR;
            std::vector<SRecord> records;
            std::string object;
            bool haveObject = false;
            bool haveMetadata = false;
            std::string metaFormat, metaFormatVersion, metaLanguageVersion, metaName;
    };

    bool jitAvailable();

    // One compile of `source` from memory. With `forceLayer1` the front end's observer sets layer1Used when the context is ready.
    SOutcome compileSource(const std::string &source, OrRslcLanguage language, OrRslcFormat format, const char *name = "probe.sl2", bool forceLayer1 = false);

} // namespace rsl2c

#endif
