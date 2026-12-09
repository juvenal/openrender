/**
 * Project: openRender
 *
 * File: RSLCompile.hpp
 *
 * Description:
 *   The C++ wrapper of the shader compiler C API (spec 043, FR-008): header-only C++20 over RSLCompile.h. It adds no behaviour
 *   the C API lacks, lets no exception cross the C boundary and throws none itself (every outcome is a value), and passes no
 *   C++ type into the library, so a consumer may use another compiler and standard library than the one that built
 *   libRSLCompile. The contract text is specs/043-compiler-library/contracts/cpp-wrapper.md.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */

#ifndef OPENRENDER_RSLCOMPILE_HPP
#define OPENRENDER_RSLCOMPILE_HPP

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "RSLCompile.h"

namespace openrender::rslc {

    struct Diagnostic { // a copy of OrRslcDiagnostic (owning strings)
            OrRslcSeverity severity = OR_RSLC_SEVERITY_INFO;
            OrRslcCategory category = OR_RSLC_CATEGORY_IO;
            OrRslcStream stream = OR_RSLC_STREAM_STDERR;
            std::string sourceName;
            uint32_t line = 0, column = 0;
            std::string message, text;
    };

    struct Parameter { // an owning copy of OrRslcParameter
            std::string name;
            OrRslcVariableType type = OR_RSLC_TYPE_FLOAT;
            std::string typeName, storage;
            int32_t arraySize = 1;
            bool output = false;
            std::string space;
            std::vector<float> defaultFloats;
            std::vector<std::string> defaultStrings;
            bool hasTypedDefault = false;
            std::string defaultText;
    };

    struct ShaderMetadata { // an owning copy of OrRslcShaderMetadata
            std::string format, typeName, name, formatVersion, languageVersion;
            int32_t usedParameters = -1;
            bool hasJitEntry = false;
            std::vector<Parameter> parameters, locals;
    };

    struct Options { // converted to OrRslcOptions for the call
            std::vector<std::string> includeDirs, defines, shadeopDirs;
            OrRslcLanguage language = OR_RSLC_LANGUAGE_AUTO;
            OrRslcFormat format = OR_RSLC_FORMAT_RSLO;
            uint32_t flags = 0, maxStoredDiagnostics = 0;
    };

    namespace detail {

        // The C strings and arrays an Options value turns into; alive for the duration of one C call.
        struct COptions {
                std::vector<const char *> includeDirs, defines, shadeopDirs;
                OrRslcOptions c{};
                explicit COptions(const Options &o) {
                    for (const std::string &s : o.includeDirs)
                        includeDirs.push_back(s.c_str());
                    for (const std::string &s : o.defines)
                        defines.push_back(s.c_str());
                    for (const std::string &s : o.shadeopDirs)
                        shadeopDirs.push_back(s.c_str());
                    c.structSize = sizeof(OrRslcOptions);
                    c.includeDirs = includeDirs.data();
                    c.numIncludeDirs = includeDirs.size();
                    c.defines = defines.data();
                    c.numDefines = defines.size();
                    c.shadeopDirs = shadeopDirs.data();
                    c.numShadeopDirs = shadeopDirs.size();
                    c.language = o.language;
                    c.format = o.format;
                    c.flags = o.flags;
                    c.maxStoredDiagnostics = o.maxStoredDiagnostics;
                    c.reserved0 = nullptr;
                }
        };

        inline Diagnostic copyDiagnostic(const OrRslcDiagnostic &d) {
            Diagnostic r;
            r.severity = d.severity;
            r.category = d.category;
            r.stream = d.stream;
            r.sourceName = d.sourceName != nullptr ? d.sourceName : "";
            r.line = d.line;
            r.column = d.column;
            r.message = d.message != nullptr ? d.message : "";
            r.text = d.text != nullptr ? d.text : "";
            return r;
        }

        inline Parameter copyParameter(const OrRslcParameter &p) {
            Parameter r;
            r.name = p.name != nullptr ? p.name : "";
            r.type = p.type;
            r.typeName = p.typeName != nullptr ? p.typeName : "";
            r.storage = p.storage != nullptr ? p.storage : "";
            r.arraySize = p.arraySize;
            r.output = p.output != 0;
            r.space = p.space != nullptr ? p.space : "";
            if (p.defaultFloats != nullptr)
                r.defaultFloats.assign(p.defaultFloats, p.defaultFloats + p.numDefaultFloats);
            for (size_t i = 0; p.defaultStrings != nullptr && i < p.numDefaultStrings; ++i)
                r.defaultStrings.emplace_back(p.defaultStrings[i] != nullptr ? p.defaultStrings[i] : "");
            r.hasTypedDefault = p.hasTypedDefault != 0;
            r.defaultText = p.defaultText != nullptr ? p.defaultText : "";
            return r;
        }

        // The session's callback adaptor: forwards to the std::function stored in the Session, and drops an exception the user's
        // callable throws (it must never unwind into the library).
        struct CallbackState {
                std::function<void(const Diagnostic &)> callback;
        };
        inline void callbackAdaptor(void *user, const OrRslcDiagnostic *d) {
            auto *state = static_cast<CallbackState *>(user);
            if (state == nullptr || !state->callback || d == nullptr)
                return;
            try {
                state->callback(copyDiagnostic(*d));
            }
            catch (...) {
            }
        }

    } // namespace detail

    class Result { // RAII over OrRslcResult*; move-only
        public:
            Result() = default;
            explicit Result(OrRslcResult *r, OrStatus fallback = OR_STATUS_ERROR) : result_(r), fallback_(fallback) {}
            Result(Result &&o) noexcept : result_(std::exchange(o.result_, nullptr)), fallback_(o.fallback_) {}
            Result &operator=(Result &&o) noexcept {
                if (this != &o) {
                    reset();
                    result_ = std::exchange(o.result_, nullptr);
                    fallback_ = o.fallback_;
                }
                return *this;
            }
            Result(const Result &) = delete;
            Result &operator=(const Result &) = delete;
            ~Result() { reset(); }

            OrStatus status() const { return result_ != nullptr ? orRslcResultStatus(result_) : fallback_; }
            OrRslcAbort aborted() const { return result_ != nullptr ? orRslcResultAborted(result_) : OR_RSLC_ABORT_NONE; }
            std::span<const std::byte> object() const {
                const void *data = nullptr;
                size_t size = 0;
                if (result_ == nullptr || orRslcResultObject(result_, &data, &size) != OR_STATUS_OK || data == nullptr)
                    return {};
                return {static_cast<const std::byte *>(data), size};
            }
            std::vector<std::byte> objectCopy() const {
                const std::span<const std::byte> s = object();
                return {s.begin(), s.end()};
            }
            std::string_view shaderName() const { return result_ != nullptr ? orRslcResultShaderName(result_) : ""; }
            OrRslcShaderType shaderType() const { return result_ != nullptr ? orRslcResultShaderType(result_) : OR_RSLC_SHADER_NONE; }
            OrRslcFormat format() const { return result_ != nullptr ? orRslcResultFormat(result_) : OR_RSLC_FORMAT_NONE; }
            OrRslcLanguage language() const { return result_ != nullptr ? orRslcResultLanguage(result_) : OR_RSLC_LANGUAGE_AUTO; }
            uint32_t errors() const { return counts(0); }
            uint32_t warnings() const { return counts(1); }
            uint32_t droppedDiagnostics() const { return counts(2); }
            uint32_t preprocessErrors() const { return result_ != nullptr ? orRslcResultPreprocessErrors(result_) : 0; }
            std::vector<Diagnostic> diagnostics() const {
                std::vector<Diagnostic> out;
                const size_t n = result_ != nullptr ? orRslcResultDiagnosticCount(result_) : 0;
                for (size_t i = 0; i < n; ++i) {
                    OrRslcDiagnostic d{};
                    d.structSize = sizeof(OrRslcDiagnostic);
                    if (orRslcResultDiagnostic(result_, i, &d) == OR_STATUS_OK)
                        out.push_back(detail::copyDiagnostic(d));
                }
                return out;
            }
            std::optional<ShaderMetadata> metadata() const {
                if (result_ == nullptr)
                    return std::nullopt;
                OrRslcShaderMetadata m{};
                m.structSize = sizeof(OrRslcShaderMetadata);
                if (orRslcResultMetadata(result_, &m) != OR_STATUS_OK || m.status != OR_RSLC_METADATA_FOUND)
                    return std::nullopt;
                ShaderMetadata r;
                r.format = m.format != nullptr ? m.format : "";
                r.typeName = m.typeName != nullptr ? m.typeName : "";
                r.name = m.name != nullptr ? m.name : "";
                r.formatVersion = m.formatVersion != nullptr ? m.formatVersion : "";
                r.languageVersion = m.languageVersion != nullptr ? m.languageVersion : "";
                r.usedParameters = m.usedParameters;
                r.hasJitEntry = m.hasJitEntry != 0;
                for (size_t i = 0; i < m.numParameters; ++i) {
                    OrRslcParameter p{};
                    p.structSize = sizeof(OrRslcParameter);
                    if (orRslcResultParameter(result_, i, &p) == OR_STATUS_OK)
                        r.parameters.push_back(detail::copyParameter(p));
                }
                for (size_t i = 0; i < m.numLocals; ++i) {
                    OrRslcParameter p{};
                    p.structSize = sizeof(OrRslcParameter);
                    if (orRslcResultLocal(result_, i, &p) == OR_STATUS_OK)
                        r.locals.push_back(detail::copyParameter(p));
                }
                return r;
            }
            explicit operator bool() const { return status() == OR_STATUS_OK; }

        private:
            uint32_t counts(int which) const {
                uint32_t e = 0, w = 0, d = 0;
                if (result_ != nullptr)
                    orRslcResultCounts(result_, &e, &w, &d);
                return which == 0 ? e : (which == 1 ? w : d);
            }
            void reset() {
                if (result_ != nullptr)
                    orRslcResultRelease(result_);
                result_ = nullptr;
            }
            OrRslcResult *result_ = nullptr;
            OrStatus fallback_ = OR_STATUS_ERROR; // the status of a call that produced no result
    };

    class Session { // RAII over OrRslcSession*; move-only
        public:
            Session() = default;
            Session(Session &&o) noexcept : session_(std::exchange(o.session_, nullptr)), state_(std::move(o.state_)), status_(o.status_) {}
            Session &operator=(Session &&o) noexcept {
                if (this != &o) {
                    reset();
                    session_ = std::exchange(o.session_, nullptr);
                    state_ = std::move(o.state_);
                    status_ = o.status_;
                }
                return *this;
            }
            Session(const Session &) = delete;
            Session &operator=(const Session &) = delete;
            ~Session() { reset(); }

            // Fails (status() != OK) on a version mismatch: the header's OR_RSLC_API_VERSION is passed for the caller.
            static Session create(const Options &defaults = {}, std::function<void(const Diagnostic &)> callback = {}) {
                Session s;
                s.state_ = std::make_unique<detail::CallbackState>();
                s.state_->callback = std::move(callback);
                const detail::COptions c(defaults);
                OrRslcSessionDesc desc{};
                desc.structSize = sizeof(OrRslcSessionDesc);
                desc.apiVersion = OR_RSLC_API_VERSION;
                desc.defaults = &c.c;
                desc.callback = &detail::callbackAdaptor;
                desc.callbackUser = s.state_.get();
                s.status_ = orRslcSessionCreate(&desc, &s.session_);
                if (s.status_ != OR_STATUS_OK) {
                    orRslcSessionDestroy(s.session_);
                    s.session_ = nullptr;
                }
                return s;
            }
            OrStatus status() const { return status_; }

            Result compileMemory(std::string_view source, std::string_view logicalName, const Options *options = nullptr) {
                return run(memoryInput(source, logicalName), std::nullopt, options);
            }
            Result compileFile(const std::string &path, const Options *options = nullptr) { // output to memory
                return run(pathInput(path), std::nullopt, options);
            }
            Result compileFileToFile(const std::string &path, const std::string &outPath, const Options *options = nullptr) {
                return run(pathInput(path), pathOutput(outPath), options);
            }
            Result compileMemoryToFile(std::string_view source, std::string_view logicalName, const std::string &outPath, const Options *options = nullptr) {
                return run(memoryInput(source, logicalName), pathOutput(outPath), options);
            }
            std::pair<OrRslcLanguage, Result> detect(std::string_view source, std::string_view logicalName, const Options *options = nullptr) {
                OrRslcLanguage level = OR_RSLC_LANGUAGE_AUTO;
                if (session_ == nullptr)
                    return {level, Result(nullptr, status_)};
                const std::string name(logicalName);
                const OrRslcInput in = memoryInputC(source, name);
                std::optional<detail::COptions> c;
                if (options != nullptr)
                    c.emplace(*options);
                OrRslcResult *r = nullptr;
                const OrStatus st = orRslcDetectLanguage(session_, c ? &c->c : nullptr, &in, &level, &r);
                return {level, Result(r, st)};
            }

        private:
            struct Input {
                    OrRslcInput c{};
                    std::string path, name;
            };
            struct Output {
                    OrRslcOutput c{};
                    std::string path;
            };
            static OrRslcInput memoryInputC(std::string_view source, const std::string &name) {
                OrRslcInput in{};
                in.structSize = sizeof(OrRslcInput);
                in.kind = OR_RSLC_INPUT_MEMORY;
                in.data = source.data();
                in.size = source.size();
                in.name = name.c_str();
                return in;
            }
            static Input memoryInput(std::string_view source, std::string_view logicalName) {
                Input i;
                i.name = std::string(logicalName);
                i.c = memoryInputC(source, i.name);
                return i;
            }
            static Input pathInput(const std::string &path) {
                Input i;
                i.path = path;
                i.c.structSize = sizeof(OrRslcInput);
                i.c.kind = OR_RSLC_INPUT_PATH;
                i.c.path = i.path.c_str();
                return i;
            }
            static Output pathOutput(const std::string &path) {
                Output o;
                o.path = path;
                o.c.structSize = sizeof(OrRslcOutput);
                o.c.kind = OR_RSLC_OUTPUT_PATH;
                o.c.path = o.path.c_str();
                return o;
            }
            Result run(Input in, std::optional<Output> out, const Options *options) {
                if (session_ == nullptr)
                    return Result(nullptr, status_);
                // the strings the C structs point at live in `in`, `out` and `c` until the call returns; `in` and `out` were
                // moved into this frame, so their c_str() pointers are re-taken here
                if (in.c.kind == OR_RSLC_INPUT_PATH)
                    in.c.path = in.path.c_str();
                else
                    in.c.name = in.name.c_str();
                if (out)
                    out->c.path = out->path.c_str();
                std::optional<detail::COptions> c;
                if (options != nullptr)
                    c.emplace(*options);
                OrRslcResult *r = nullptr;
                const OrStatus st = orRslcCompile(session_, c ? &c->c : nullptr, &in.c, out ? &out->c : nullptr, &r);
                return Result(r, st);
            }
            void reset() {
                if (session_ != nullptr)
                    orRslcSessionDestroy(session_);
                session_ = nullptr;
            }
            OrRslcSession *session_ = nullptr;
            std::unique_ptr<detail::CallbackState> state_;
            OrStatus status_ = OR_STATUS_ERROR;
    };

    inline OrRslcCapabilities capabilities() {
        OrRslcCapabilities c{};
        c.structSize = sizeof(OrRslcCapabilities);
        orRslcCapabilities(&c);
        return c;
    }

    inline uint32_t apiVersion() { // the library's (orRslcApiVersion), to compare with OR_RSLC_API_VERSION
        return orRslcApiVersion();
    }

} // namespace openrender::rslc

#endif /* OPENRENDER_RSLCOMPILE_HPP */
