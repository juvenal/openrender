// Spec 052 (libRSLShade) Phase 7 tests: RSL source to object bytes through libRSLCompile's memory entry (the C++ wrapper), so a test needs no
// file. Header only.
#ifndef TESTS_RSLSHADE_COMPILE_SUPPORT_H
#define TESTS_RSLSHADE_COMPILE_SUPPORT_H

#include <cstring>
#include <fstream>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

#include "RSLCompile.hpp"

namespace rslsface {

    struct SCompiled {
            OrStatus status = OR_STATUS_ERROR;
            std::vector<unsigned char> bytes;
            std::string diagnostics; // every record's message, one per line
            size_t numDiagnostics = 0;
    };

    inline SCompiled compileSource(const std::string &source, const std::string &logicalName, OrRslcFormat format) {
        SCompiled out;
        openrender::rslc::Session session = openrender::rslc::Session::create();
        openrender::rslc::Options options;
        options.format = format;
        openrender::rslc::Result result = session.compileMemory(source, logicalName, &options);
        out.status = result.status();
        for (const auto &d : result.diagnostics()) {
            out.diagnostics += d.message + "\n";
            ++out.numDiagnostics;
        }
        if (out.status == OR_STATUS_OK) {
            const std::vector<std::byte> bytes = result.objectCopy();
            out.bytes.resize(bytes.size());
            if (!bytes.empty())
                std::memcpy(out.bytes.data(), bytes.data(), bytes.size());
        }
        return out;
    }

    struct SCompiledFile {
            SCompiled compiled;
            std::optional<openrender::rslc::ShaderMetadata> metadata;
    };

    // A source FILE with include directories (the shipped shaders include their headers): the object bytes and the compile-time metadata
    inline SCompiledFile compileFileWithMetadata(const std::string &path, const std::vector<std::string> &includeDirs, OrRslcFormat format) {
        SCompiledFile out;
        openrender::rslc::Session session = openrender::rslc::Session::create();
        openrender::rslc::Options options;
        options.format = format;
        options.includeDirs = includeDirs;
        openrender::rslc::Result result = session.compileFile(path, &options);
        out.compiled.status = result.status();
        for (const auto &d : result.diagnostics()) {
            out.compiled.diagnostics += d.message + "\n";
            ++out.compiled.numDiagnostics;
        }
        if (out.compiled.status == OR_STATUS_OK) {
            const std::vector<std::byte> bytes = result.objectCopy();
            out.compiled.bytes.resize(bytes.size());
            if (!bytes.empty())
                std::memcpy(out.compiled.bytes.data(), bytes.data(), bytes.size());
            out.metadata = result.metadata();
        }
        return out;
    }

    inline std::string readText(const std::string &path) {
        std::ifstream in(path, std::ios::binary);
        std::stringstream ss;
        ss << in.rdbuf();
        return ss.str();
    }

    inline bool hasSlo() {
        OrRslcCapabilities caps{};
        caps.structSize = sizeof(caps);
        orRslcCapabilities(&caps);
        return (caps.formats & (1u << OR_RSLC_FORMAT_SLO)) != 0;
    }

} // namespace rslsface

#endif
