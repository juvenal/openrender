/**
 * Project: openRender
 *
 * File: RSLShade.hpp
 *
 * Description:
 *   The C++20 wrapper of RSLShade.h (spec 052, contracts/cpp-wrapper.md): header only, namespace openrender::rsls. It adds no behaviour of
 *   its own: every member calls the C functions, owns every handle it creates and releases it exactly once, and throws nothing (failures are
 *   Status values). It includes RSLShade.h and the standard library, and nothing else. This version of the wrapper has the version, the
 *   capabilities, the diagnostics, the host table and the session; later phases of the spec append the shader, instance, scene and
 *   evaluation types.
 *
 *   One process, one at a time: in a program that also renders with openRender, every Session must be gone before RiBegin; none of them may
 *   be a global or a static.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */

#ifndef OPENRENDER_RSLSHADE_HPP
#define OPENRENDER_RSLSHADE_HPP

#include <cstdint>
#include <exception>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "RSLShade.h"

namespace openrender::rsls {

    enum class Severity { Error = OR_RSLS_ERROR,
                          Warning = OR_RSLS_WARNING,
                          Info = OR_RSLS_INFO };
    enum class Category {
        Load = OR_RSLS_CAT_LOAD,
        Bind = OR_RSLS_CAT_BIND,
        Parameter = OR_RSLS_CAT_PARAMETER,
        Evaluate = OR_RSLS_CAT_EVALUATE,
        Service = OR_RSLS_CAT_SERVICE,
        Texture = OR_RSLS_CAT_TEXTURE,
        Version = OR_RSLS_CAT_VERSION,
        Usage = OR_RSLS_CAT_USAGE,
        Internal = OR_RSLS_CAT_INTERNAL,
        Engine = OR_RSLS_CAT_ENGINE
    };

    /// One record: a value, whatever the C record's strings were valid for.
    struct Diagnostic {
            Severity severity = Severity::Info;
            Category category = Category::Internal;
            int engineCode = 0;
            std::string object;
            std::string message;
    };

    /// The outcome of a call: the C status and the records the call stored (at most the session's cap; `dropped` counts the rest).
    class Status {
        public:
            Status() = default;
            explicit Status(OrStatus code) : code_(code) {}
            Status(OrStatus code, std::vector<Diagnostic> diagnostics, size_t dropped) : code_(code), diagnostics_(std::move(diagnostics)), dropped_(dropped) {}
            bool ok() const { return code_ == OR_STATUS_OK; }
            explicit operator bool() const { return ok(); }
            OrStatus code() const { return code_; }
            const std::vector<Diagnostic> &diagnostics() const { return diagnostics_; }
            size_t dropped() const { return dropped_; }

        private:
            OrStatus code_ = OR_STATUS_OK;
            std::vector<Diagnostic> diagnostics_;
            size_t dropped_ = 0;
    };

    /// A value or the Status that says why there is none.
    template <typename T>
    class Expected {
        public:
            Expected(T value) : value_(std::move(value)) {}
            Expected(Status status) : status_(std::move(status)) {}
            bool ok() const { return value_.has_value(); }
            explicit operator bool() const { return ok(); }
            const Status &status() const { return status_; }
            T &value() { return *value_; }
            const T &value() const { return *value_; }
            T *operator->() { return &*value_; }
            T &operator*() { return *value_; }

        private:
            std::optional<T> value_;
            Status status_;
    };

    struct Capabilities {
            uint32_t apiVersion = 0;
            uint32_t formats = 0;
            uint32_t shaderTypes = 0;
            uint32_t batchShapes = 0;
            uint32_t features = 0;
            bool hasJit = false;
            uint32_t maxGridSizeLimit = 0;
            uint32_t defaultMaxGridSize = 0;
    };

    inline uint32_t apiVersion() { return orRslsApiVersion(); }

    inline Capabilities capabilities() {
        OrRslsCapabilities c{};
        c.structSize = sizeof(c);
        Capabilities out;
        if (orRslsCapabilities(&c) != OR_STATUS_OK)
            return out;
        out.apiVersion = c.apiVersion;
        out.formats = c.formats;
        out.shaderTypes = c.shaderTypes;
        out.batchShapes = c.batchShapes;
        out.features = c.features;
        out.hasJit = c.hasJit != 0;
        out.maxGridSizeLimit = c.maxGridSizeLimit;
        out.defaultMaxGridSize = c.defaultMaxGridSize;
        return out;
    }

    /// The host's answers. Every member is optional. The wrapper owns one heap object that holds these functions (it is the C `user`
    /// pointer) for as long as the session lives. A function that throws is answered UNAVAILABLE (or, for a texture read, as a failed
    /// read) and the wrapper reports one Service error to the session's diagnostic function.
    struct HostServices {
            std::function<void(OrRslsScope, const std::string &name, OrRslsValueType expected, OrRslsValue &out)> getAttribute;
            std::function<void(const std::string &name, OrRslsMatrixAnswer &out)> getMatrix;
            std::function<bool(const std::string &name, std::string &path)> resolveTexture;
            std::function<bool(const std::string &name, OrRslsImageInfo &out)> describeImage;
            std::function<bool(const std::string &name, void *dest, size_t rowStride)> readImage;
    };

    struct PreviewSettings {
            float shutterOpen = 0.0f, shutterClose = 1.0f;
            bool perspective = true;
            float imagePlane = 1.0f, dxdPixel = 1.0f / 256.0f;
            float clipNear = 1e-6f, clipFar = 1e30f;
            float worldBmin[3] = {-1, -1, -1}, worldBmax[3] = {1, 1, 1};
    };

    struct SessionDesc {
            HostServices host;
            std::optional<PreviewSettings> preview;
            std::vector<std::string> shadeopDirs;
            uint32_t maxGridSize = 0;              // 0 = 256
            uint32_t maxConcurrentEvaluations = 0; // 0 = 8
            uint64_t textureMemory = 0;
            uint64_t seed = 0;
            uint32_t maxStoredDiagnostics = 0; // 0 = 1000
            std::function<void(const Diagnostic &)> onDiagnostic;
    };

    namespace detail {

        inline Diagnostic toDiagnostic(const OrRslsDiagnostic &d) {
            Diagnostic out;
            out.severity = static_cast<Severity>(d.severity);
            out.category = static_cast<Category>(d.category);
            out.engineCode = d.engineCode;
            out.object = d.object != nullptr ? d.object : "";
            out.message = d.message != nullptr ? d.message : "";
            return out;
        }

        /// The result of a call as a Status, released here.
        inline Status takeResult(OrStatus code, OrRslsResult *result) {
            std::vector<Diagnostic> records;
            size_t dropped = 0;
            if (result != nullptr) {
                const size_t n = orRslsResultDiagnosticCount(result);
                for (size_t i = 0; i < n; ++i) {
                    OrRslsDiagnostic d{};
                    d.structSize = sizeof(d);
                    if (orRslsResultDiagnostic(result, i, &d) == OR_STATUS_OK)
                        records.push_back(toDiagnostic(d));
                }
                dropped = orRslsResultDroppedCount(result);
                orRslsResultRelease(result);
            }
            return Status(code, std::move(records), dropped);
        }

        /// What the C `user` pointers of a session point at: the host's functions and the diagnostic function.
        struct SessionState {
                HostServices host;
                std::function<void(const Diagnostic &)> onDiagnostic;

                void serviceError(const char *what) noexcept {
                    try {
                        if (onDiagnostic) {
                            Diagnostic d;
                            d.severity = Severity::Error;
                            d.category = Category::Service;
                            d.message = std::string("the host's ") + what + " threw";
                            onDiagnostic(d);
                        }
                    }
                    catch (...) {
                    }
                }

                static void diagnosticThunk(void *user, const OrRslsDiagnostic *d) noexcept {
                    SessionState *self = static_cast<SessionState *>(user);
                    try {
                        if (self->onDiagnostic)
                            self->onDiagnostic(toDiagnostic(*d));
                    }
                    catch (...) {
                    }
                }
                static void getAttributeThunk(void *user, OrRslsScope scope, const char *name, OrRslsValueType expected, OrRslsValue *out) noexcept {
                    SessionState *self = static_cast<SessionState *>(user);
                    try {
                        self->host.getAttribute(scope, name != nullptr ? name : "", expected, *out);
                    }
                    catch (...) {
                        out->status = OR_RSLS_UNAVAILABLE;
                        self->serviceError("getAttribute");
                    }
                }
                static void getMatrixThunk(void *user, const char *name, OrRslsMatrixAnswer *out) noexcept {
                    SessionState *self = static_cast<SessionState *>(user);
                    try {
                        self->host.getMatrix(name != nullptr ? name : "", *out);
                    }
                    catch (...) {
                        out->status = OR_RSLS_UNAVAILABLE;
                        self->serviceError("getMatrix");
                    }
                }
                static int32_t resolveTextureThunk(void *user, const char *name, char *path, size_t capacity) noexcept {
                    SessionState *self = static_cast<SessionState *>(user);
                    try {
                        std::string resolved;
                        if (!self->host.resolveTexture(name != nullptr ? name : "", resolved) || resolved.size() + 1 > capacity)
                            return 0;
                        resolved.copy(path, resolved.size());
                        path[resolved.size()] = '\0';
                        return 1;
                    }
                    catch (...) {
                        self->serviceError("resolveTexture");
                        return 0;
                    }
                }
                static int32_t describeImageThunk(void *user, const char *name, OrRslsImageInfo *out) noexcept {
                    SessionState *self = static_cast<SessionState *>(user);
                    try {
                        return self->host.describeImage(name != nullptr ? name : "", *out) ? 1 : 0;
                    }
                    catch (...) {
                        self->serviceError("describeImage");
                        return 0;
                    }
                }
                static int32_t readImageThunk(void *user, const char *name, void *dest, size_t rowStride) noexcept {
                    SessionState *self = static_cast<SessionState *>(user);
                    try {
                        return self->host.readImage(name != nullptr ? name : "", dest, rowStride) ? 1 : 0;
                    }
                    catch (...) {
                        self->serviceError("readImage");
                        return 0;
                    }
                }
        };

    } // namespace detail

    /// A session: move-only, destroyed in its destructor. Every Session (and, in later versions, every Shader, Instance and Scene of it)
    /// must be gone before RiBegin of a renderer in the same process.
    class Session {
        public:
            Session() = default;
            Session(const Session &) = delete;
            Session &operator=(const Session &) = delete;
            Session(Session &&other) noexcept : handle_(std::exchange(other.handle_, nullptr)), state_(std::move(other.state_)) {}
            Session &operator=(Session &&other) noexcept {
                if (this != &other) {
                    reset();
                    handle_ = std::exchange(other.handle_, nullptr);
                    state_ = std::move(other.state_);
                }
                return *this;
            }
            ~Session() { reset(); }

            static Expected<Session> create(const SessionDesc &desc) {
                auto state = std::make_unique<detail::SessionState>();
                state->host = desc.host;
                state->onDiagnostic = desc.onDiagnostic;

                OrRslsHostServices host{};
                host.structSize = sizeof(host);
                host.user = state.get();
                if (state->host.getAttribute)
                    host.getAttribute = &detail::SessionState::getAttributeThunk;
                if (state->host.getMatrix)
                    host.getMatrix = &detail::SessionState::getMatrixThunk;
                if (state->host.resolveTexture)
                    host.resolveTexture = &detail::SessionState::resolveTextureThunk;
                if (state->host.describeImage)
                    host.describeImage = &detail::SessionState::describeImageThunk;
                if (state->host.readImage)
                    host.readImage = &detail::SessionState::readImageThunk;

                OrRslsPreviewSettings preview{};
                if (desc.preview) {
                    const PreviewSettings &p = *desc.preview;
                    preview.structSize = sizeof(preview);
                    preview.shutterOpen = p.shutterOpen;
                    preview.shutterClose = p.shutterClose;
                    preview.perspective = p.perspective ? 1 : 0;
                    preview.imagePlane = p.imagePlane;
                    preview.dxdPixel = p.dxdPixel;
                    preview.clipNear = p.clipNear;
                    preview.clipFar = p.clipFar;
                    for (int i = 0; i < 3; ++i) {
                        preview.worldBmin[i] = p.worldBmin[i];
                        preview.worldBmax[i] = p.worldBmax[i];
                    }
                }
                std::vector<const char *> dirs;
                for (const std::string &d : desc.shadeopDirs)
                    dirs.push_back(d.c_str());

                OrRslsSessionDesc c{};
                c.structSize = sizeof(c);
                c.apiVersion = OR_RSLS_API_VERSION;
                c.host = &host;
                c.preview = desc.preview ? &preview : nullptr;
                c.shadeopDirs = dirs.empty() ? nullptr : dirs.data();
                c.numShadeopDirs = dirs.size();
                c.maxGridSize = desc.maxGridSize;
                c.maxConcurrentEvaluations = desc.maxConcurrentEvaluations;
                c.textureMemory = desc.textureMemory;
                c.seed = desc.seed;
                c.diagnostic = &detail::SessionState::diagnosticThunk;
                c.diagnosticUser = state.get();
                c.maxStoredDiagnostics = desc.maxStoredDiagnostics;

                OrRslsSession *handle = nullptr;
                OrRslsResult *result = nullptr;
                const OrStatus code = orRslsSessionCreate(&c, &handle, &result);
                Status status = detail::takeResult(code, result);
                if (code != OR_STATUS_OK || handle == nullptr)
                    return Expected<Session>(std::move(status));
                Session s;
                s.handle_ = handle;
                s.state_ = std::move(state);
                return Expected<Session>(std::move(s));
            }

            OrRslsSession *handle() const { return handle_; }
            explicit operator bool() const { return handle_ != nullptr; }

            /// Destroys the session now (what the destructor does).
            void reset() noexcept {
                if (handle_ != nullptr)
                    orRslsSessionDestroy(handle_);
                handle_ = nullptr;
                state_.reset();
            }

        private:
            OrRslsSession *handle_ = nullptr;
            std::unique_ptr<detail::SessionState> state_;
    };

} // namespace openrender::rsls

#endif
