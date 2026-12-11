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

#include <array>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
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

    enum class Format { Auto = OR_RSLS_FORMAT_AUTO,
                        Rslo = OR_RSLS_FORMAT_RSLO,
                        Slo = OR_RSLS_FORMAT_SLO };
    enum class ShaderType { Surface = OR_RSLS_TYPE_SURFACE,
                            Displacement = OR_RSLS_TYPE_DISPLACEMENT,
                            Light = OR_RSLS_TYPE_LIGHT };
    enum class Role { Surface = OR_RSLS_ROLE_SURFACE,
                      Displacement = OR_RSLS_ROLE_DISPLACEMENT,
                      Light = OR_RSLS_ROLE_LIGHT };
    enum class VarType { Float = OR_RSLS_VAR_FLOAT,
                         Color = OR_RSLS_VAR_COLOR,
                         Point = OR_RSLS_VAR_POINT,
                         Vector = OR_RSLS_VAR_VECTOR,
                         Normal = OR_RSLS_VAR_NORMAL,
                         Matrix = OR_RSLS_VAR_MATRIX,
                         String = OR_RSLS_VAR_STRING };
    enum class Shape { Grid = OR_RSLS_SHAPE_GRID,
                       Points = OR_RSLS_SHAPE_POINTS };

    /// One parameter of a loaded shader, a value.
    struct Parameter {
            std::string name, space;
            VarType type = VarType::Float;
            bool varying = false, output = false;
            uint32_t arraySize = 0; // 0 scalar
            std::vector<float> defaults;
            std::vector<std::string> defaultStrings;
    };

    /// What an instance is bound with: its key (0 = the library's rule), its "shader" space and, for a moving one, the shutter-close key.
    struct BindOptions {
            uint64_t instanceKey = 0;
            std::array<float, 16> from{}; // all zero = the identity
            std::optional<std::array<float, 16>> from1;
    };

    /// One per-point field of a batch: a view of the caller's floats. `stride` counts floats from one point to the next (the field's width,
    /// or more for padded vectors; 0 = one value for every point). An empty span is an absent field.
    struct Field {
            std::span<const float> data;
            uint32_t stride = 0;
    };

    /// A batch of points: non-owning views, valid for the call. P is required; the others are optional. The presence protocol is the engine's:
    /// what a batch leaves out the engine fills (s = u, t = v, the attributes' Cs and Os, N from Ng, I = P, du and dv from the footprint).
    struct Batch {
            Shape shape = Shape::Grid;
            uint32_t numPoints = 0, gridU = 0, gridV = 0;
            Field P, N, Ng, I, u, v, du, dv, s, t, dPdu, dPdv, time, dPdtime, Cs, Os;
            std::span<const uint64_t> sampleKey;
            uint32_t sampleKeyStride = 0; // uint64 elements; 0 = one key for every point
            uint64_t seed = 0, batchId = 0;
            std::optional<std::array<float, 16>> objectToCamera, objectToCamera1, worldToCamera;
    };

    /// The caller's output arrays (3 floats a point each); a span shorter than 3 * numPoints is refused before the call.
    struct Outputs {
            std::span<float> Ci, Oi; // a surface
            std::span<float> P, N;   // a displacement: the displaced position and normal
            std::span<float> L, Cl, Ol; // a light evaluated alone (L points from the light toward the point)
            /// Output parameters of the surface read after the run: floatsPerPoint floats a point (1, 3 or 16: the parameter's own), a uniform one repeated.
            struct Named {
                    std::string name;
                    std::span<float> dest;
                    uint32_t floatsPerPoint = 1;
            };
            std::vector<Named> extra;
    };

    namespace detail {

        inline OrRslsField toField(const Field &f) {
            OrRslsField out;
            out.data = f.data.empty() ? nullptr : f.data.data();
            out.stride = f.stride;
            return out;
        }

        // The widest read of a field of `width` floats over `numPoints` points: what the span must hold
        inline size_t floatsNeeded(const Field &f, uint32_t width, uint32_t numPoints) {
            return f.stride == 0 ? width : (size_t)(numPoints - 1) * f.stride + width;
        }

    } // namespace detail

    class Instance {
        public:
            Instance() = default;
            Instance(const Instance &) = delete;
            Instance &operator=(const Instance &) = delete;
            Instance(Instance &&o) noexcept : handle_(std::exchange(o.handle_, nullptr)), state_(std::move(o.state_)) {}
            Instance &operator=(Instance &&o) noexcept {
                if (this != &o) {
                    reset();
                    handle_ = std::exchange(o.handle_, nullptr);
                    state_ = std::move(o.state_);
                }
                return *this;
            }
            ~Instance() { reset(); }

            /// Sets a float-valued parameter (`channels` floats per item: 1, 3 or 16; `arrayLength` 0 for a scalar).
            Status set(std::string_view name, VarType type, uint32_t channels, std::span<const float> values, uint32_t arrayLength = 0) {
                OrRslsResult *result = nullptr;
                const std::string n(name);
                const OrStatus code = orRslsInstanceSetFloats(handle_, n.c_str(), static_cast<OrRslsVarType>(type), channels, arrayLength, values.data(), &result);
                return detail::takeResult(code, result);
            }
            /// Sets a string-valued parameter (one string, or an array of `values.size()` when the parameter is an array).
            Status set(std::string_view name, std::span<const std::string_view> values) {
                OrRslsResult *result = nullptr;
                const std::string n(name);
                std::vector<std::string> copies(values.begin(), values.end());
                std::vector<const char *> pointers;
                for (const std::string &c : copies)
                    pointers.push_back(c.c_str());
                const OrStatus code = orRslsInstanceSetStrings(handle_, n.c_str(), values.size() > 1 ? (uint32_t)values.size() : 0u, pointers.data(), &result);
                return detail::takeResult(code, result);
            }
            /// A re-bind with a new "shader" space (the values are applied again).
            Status setTransform(const std::array<float, 16> &from, const std::array<float, 16> *from1 = nullptr) {
                OrRslsResult *result = nullptr;
                const OrStatus code = orRslsInstanceSetTransform(handle_, from.data(), from1 != nullptr ? from1->data() : nullptr, &result);
                return detail::takeResult(code, result);
            }

            OrRslsInstance *handle() const { return handle_; }
            explicit operator bool() const { return handle_ != nullptr; }
            void reset() noexcept {
                if (handle_ != nullptr)
                    orRslsInstanceRelease(handle_);
                handle_ = nullptr;
                state_.reset();
            }

        private:
            friend class Shader;
            Instance(OrRslsInstance *handle, std::shared_ptr<detail::SessionState> state) : handle_(handle), state_(std::move(state)) {}
            OrRslsInstance *handle_ = nullptr;
            std::shared_ptr<detail::SessionState> state_;
    };

    class Shader {
        public:
            Shader() = default;
            Shader(const Shader &) = delete;
            Shader &operator=(const Shader &) = delete;
            Shader(Shader &&o) noexcept : handle_(std::exchange(o.handle_, nullptr)), state_(std::move(o.state_)) {}
            Shader &operator=(Shader &&o) noexcept {
                if (this != &o) {
                    reset();
                    handle_ = std::exchange(o.handle_, nullptr);
                    state_ = std::move(o.state_);
                }
                return *this;
            }
            ~Shader() { reset(); }

            std::string name() const { return orRslsShaderName(handle_); }
            ShaderType type() const { return static_cast<ShaderType>(orRslsShaderType(handle_)); }
            Format format() const { return static_cast<Format>(orRslsShaderFormat(handle_)); }
            uint64_t contentHash() const { return orRslsShaderContentHash(handle_); }

            std::vector<Parameter> parameters() const {
                std::vector<Parameter> out;
                const size_t n = orRslsShaderParameterCount(handle_);
                for (size_t i = 0; i < n; ++i) {
                    OrRslsParameter p{};
                    p.structSize = sizeof(p);
                    if (orRslsShaderParameter(handle_, i, &p) != OR_STATUS_OK)
                        continue;
                    Parameter q;
                    q.name = p.name != nullptr ? p.name : "";
                    q.space = p.space != nullptr ? p.space : "";
                    q.type = static_cast<VarType>(p.type);
                    q.varying = p.varying != 0;
                    q.output = p.output != 0;
                    q.arraySize = p.arraySize;
                    if (p.defaultFloats != nullptr)
                        q.defaults.assign(p.defaultFloats, p.defaultFloats + p.numFloats);
                    for (uint32_t k = 0; k < p.numStrings; ++k)
                        q.defaultStrings.emplace_back(p.defaultStrings[k] != nullptr ? p.defaultStrings[k] : "");
                    out.push_back(std::move(q));
                }
                return out;
            }

            Expected<Instance> instantiate(Role role, const BindOptions &options = {}) {
                OrRslsBindOptions o{};
                o.structSize = sizeof(o);
                o.instanceKey = options.instanceKey;
                for (size_t i = 0; i < 16; ++i)
                    o.from[i] = options.from[i];
                o.from1 = options.from1 ? options.from1->data() : nullptr;
                OrRslsInstance *handle = nullptr;
                OrRslsResult *result = nullptr;
                const OrStatus code = orRslsInstanceCreate(handle_, static_cast<OrRslsRole>(role), &o, &handle, &result);
                Status status = detail::takeResult(code, result);
                if (code != OR_STATUS_OK || handle == nullptr)
                    return Expected<Instance>(std::move(status));
                return Expected<Instance>(Instance(handle, state_));
            }

            OrRslsShader *handle() const { return handle_; }
            explicit operator bool() const { return handle_ != nullptr; }
            void reset() noexcept {
                if (handle_ != nullptr)
                    orRslsShaderRelease(handle_);
                handle_ = nullptr;
                state_.reset();
            }

        private:
            friend class Session;
            Shader(OrRslsShader *handle, std::shared_ptr<detail::SessionState> state) : handle_(handle), state_(std::move(state)) {}
            OrRslsShader *handle_ = nullptr;
            std::shared_ptr<detail::SessionState> state_;
    };

    /// A scene of lights: the lights in the order they were added. A scene keeps a light alive after the Instance that made it is destroyed, and sees a later
    /// change of the light (a change is refused while an evaluation uses it). Changing a scene that an evaluation is using is the caller's error.
    class Scene {
        public:
            Scene() = default;
            Scene(const Scene &) = delete;
            Scene &operator=(const Scene &) = delete;
            Scene(Scene &&o) noexcept : handle_(std::exchange(o.handle_, nullptr)), state_(std::move(o.state_)) {}
            Scene &operator=(Scene &&o) noexcept {
                if (this != &o) {
                    reset();
                    handle_ = std::exchange(o.handle_, nullptr);
                    state_ = std::move(o.state_);
                }
                return *this;
            }
            ~Scene() { reset(); }

            /// Adds a light instance (role Light, of the scene's session). A light of another session or an instance that is not a light is OR_STATUS_BAD_ARGUMENT.
            Status addLight(const Instance &light) {
                Status status(orRslsSceneAddLight(handle_, light.handle()), {}, 0);
                return status;
            }
            void clear() noexcept { orRslsSceneClear(handle_); }
            const OrRslsScene *handle() const { return handle_; }
            explicit operator bool() const { return handle_ != nullptr; }
            void reset() noexcept {
                if (handle_ != nullptr)
                    orRslsSceneRelease(handle_);
                handle_ = nullptr;
                state_.reset();
            }

        private:
            friend class Session;
            Scene(OrRslsScene *handle, std::shared_ptr<detail::SessionState> state) : handle_(handle), state_(std::move(state)) {}
            OrRslsScene *handle_ = nullptr;
            std::shared_ptr<detail::SessionState> state_;
    };

    /// What an evaluation runs: a surface and/or a displacement (the displacement runs first) over a scene of lights, or one light alone (exclusive with the
    /// others: L, Cl and Ol of the outputs).
    struct Evaluation {
            Instance *surface = nullptr;
            Instance *displacement = nullptr;
            Instance *light = nullptr;
            const Scene *scene = nullptr;
    };

    /// A session: move-only, destroyed in its destructor. Every Session (and, in later versions, every Shader, Instance and Scene of it)
    /// must be gone before RiBegin of a renderer in the same process.
    class Session {
        public:
            Session() = default;
            Session(const Session &) = delete;
            Session &operator=(const Session &) = delete;
            Session(Session &&other) noexcept : handle_(std::exchange(other.handle_, nullptr)), state_(std::move(other.state_)) {}
            friend class Shader;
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
                auto state = std::make_shared<detail::SessionState>();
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

            Expected<Shader> loadFile(const std::string &path, Format format = Format::Auto) {
                OrRslsShader *shader = nullptr;
                OrRslsResult *result = nullptr;
                const OrStatus code = orRslsShaderLoadFile(handle_, path.c_str(), static_cast<OrRslsFormat>(format), &shader, &result);
                Status status = detail::takeResult(code, result);
                if (code != OR_STATUS_OK || shader == nullptr)
                    return Expected<Shader>(std::move(status));
                return Expected<Shader>(Shader(shader, state_));
            }

            /// A new, empty scene of lights.
            Expected<Scene> createScene() {
                OrRslsScene *scene = nullptr;
                const OrStatus code = orRslsSceneCreate(handle_, &scene);
                if (code != OR_STATUS_OK || scene == nullptr)
                    return Expected<Scene>(Status(code, {}, 0));
                return Expected<Scene>(Scene(scene, state_));
            }

            Expected<Shader> loadMemory(std::string_view name, std::span<const std::byte> bytes, Format format = Format::Auto) {
                OrRslsShader *shader = nullptr;
                OrRslsResult *result = nullptr;
                const std::string n(name);
                const OrStatus code = orRslsShaderLoadMemory(handle_, n.c_str(), bytes.data(), bytes.size(), static_cast<OrRslsFormat>(format), &shader, &result);
                Status status = detail::takeResult(code, result);
                if (code != OR_STATUS_OK || shader == nullptr)
                    return Expected<Shader>(std::move(status));
                return Expected<Shader>(Shader(shader, state_));
            }

            /// Evaluates the batch. An output span shorter than the batch needs, and a field span shorter than its stride and point count say it
            /// reads, are refused here (OR_STATUS_BAD_ARGUMENT, one Usage record) before the C call: nothing outside a span is ever touched.
            Status evaluate(const Evaluation &what, const Batch &batch, Outputs &outputs) {
                auto refuse = [](const std::string &message) {
                    Diagnostic d;
                    d.severity = Severity::Error;
                    d.category = Category::Usage;
                    d.message = message;
                    return Status(OR_STATUS_BAD_ARGUMENT, std::vector<Diagnostic>{d}, 0);
                };
                const uint32_t n = batch.numPoints;
                struct SNamed {
                        const char *name;
                        const Field &field;
                        uint32_t width;
                };
                if (n > 0) {
                    const SNamed fields[] = {{"P", batch.P, 3}, {"N", batch.N, 3}, {"Ng", batch.Ng, 3}, {"I", batch.I, 3}, {"u", batch.u, 1}, {"v", batch.v, 1}, {"du", batch.du, 1}, {"dv", batch.dv, 1}, {"s", batch.s, 1}, {"t", batch.t, 1}, {"dPdu", batch.dPdu, 3}, {"dPdv", batch.dPdv, 3}, {"time", batch.time, 1}, {"dPdtime", batch.dPdtime, 3}, {"Cs", batch.Cs, 3}, {"Os", batch.Os, 3}};
                    for (const SNamed &f : fields)
                        if (!f.field.data.empty() && f.field.data.size() < detail::floatsNeeded(f.field, f.width, n))
                            return refuse(std::string("Batch.") + f.name + " holds " + std::to_string(f.field.data.size()) + " floats, fewer than its stride and " + std::to_string(n) +
                                          " points read");
                    if (!batch.sampleKey.empty() && batch.sampleKey.size() < (batch.sampleKeyStride == 0 ? 1u : (size_t)(n - 1) * batch.sampleKeyStride + 1))
                        return refuse("Batch.sampleKey is shorter than its stride and the points read");
                    const std::pair<const char *, std::span<float> *> outs[] = {{"Ci", &outputs.Ci}, {"Oi", &outputs.Oi}, {"P", &outputs.P}, {"N", &outputs.N}, {"L", &outputs.L}, {"Cl", &outputs.Cl}, {"Ol", &outputs.Ol}};
                    for (const auto &o : outs)
                        if (!o.second->empty() && o.second->size() < 3 * (size_t)n)
                            return refuse(std::string("Outputs.") + o.first + " holds " + std::to_string(o.second->size()) + " floats, fewer than 3 * " + std::to_string(n));
                    for (const Outputs::Named &e : outputs.extra)
                        if (e.dest.size() < (size_t)e.floatsPerPoint * n)
                            return refuse("Outputs.extra '" + e.name + "' holds " + std::to_string(e.dest.size()) + " floats, fewer than " + std::to_string(e.floatsPerPoint) + " * " + std::to_string(n));
                }
                OrRslsBatch b{};
                b.structSize = sizeof(b);
                b.shape = static_cast<OrRslsShape>(batch.shape);
                b.numPoints = batch.numPoints;
                b.gridU = batch.gridU;
                b.gridV = batch.gridV;
                b.P = detail::toField(batch.P);
                b.N = detail::toField(batch.N);
                b.Ng = detail::toField(batch.Ng);
                b.I = detail::toField(batch.I);
                b.u = detail::toField(batch.u);
                b.v = detail::toField(batch.v);
                b.du = detail::toField(batch.du);
                b.dv = detail::toField(batch.dv);
                b.s = detail::toField(batch.s);
                b.t = detail::toField(batch.t);
                b.dPdu = detail::toField(batch.dPdu);
                b.dPdv = detail::toField(batch.dPdv);
                b.time = detail::toField(batch.time);
                b.dPdtime = detail::toField(batch.dPdtime);
                b.Cs = detail::toField(batch.Cs);
                b.Os = detail::toField(batch.Os);
                b.sampleKey.data = batch.sampleKey.empty() ? nullptr : batch.sampleKey.data();
                b.sampleKey.stride = batch.sampleKeyStride;
                b.seed = batch.seed;
                b.batchId = batch.batchId;
                if (batch.objectToCamera)
                    for (size_t i = 0; i < 16; ++i)
                        b.objectToCamera[i] = (*batch.objectToCamera)[i];
                b.objectToCamera1 = batch.objectToCamera1 ? batch.objectToCamera1->data() : nullptr;
                if (batch.worldToCamera)
                    for (size_t i = 0; i < 16; ++i)
                        b.worldToCamera[i] = (*batch.worldToCamera)[i];
                OrRslsOutputs o{};
                o.structSize = sizeof(o);
                o.Ci = outputs.Ci.empty() ? nullptr : outputs.Ci.data();
                o.Oi = outputs.Oi.empty() ? nullptr : outputs.Oi.data();
                o.P = outputs.P.empty() ? nullptr : outputs.P.data();
                o.N = outputs.N.empty() ? nullptr : outputs.N.data();
                o.L = outputs.L.empty() ? nullptr : outputs.L.data();
                o.Cl = outputs.Cl.empty() ? nullptr : outputs.Cl.data();
                o.Ol = outputs.Ol.empty() ? nullptr : outputs.Ol.data();
                std::vector<OrRslsOutput> extra;
                for (Outputs::Named &e : outputs.extra)
                    extra.push_back({e.name.c_str(), e.dest.empty() ? nullptr : e.dest.data(), e.floatsPerPoint});
                o.extra = extra.empty() ? nullptr : extra.data();
                o.numExtra = extra.size();
                OrRslsEvaluation w{};
                w.structSize = sizeof(w);
                w.surface = what.surface != nullptr ? what.surface->handle() : nullptr;
                w.displacement = what.displacement != nullptr ? what.displacement->handle() : nullptr;
                w.light = what.light != nullptr ? what.light->handle() : nullptr;
                w.scene = what.scene != nullptr ? what.scene->handle() : nullptr;
                OrRslsResult *result = nullptr;
                const OrStatus code = orRslsEvaluate(handle_, &w, &b, &o, &result);
                return detail::takeResult(code, result);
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
            std::shared_ptr<detail::SessionState> state_; // shared with every Shader and Instance: the host's functions outlive the session handle
    };

} // namespace openrender::rsls

#endif
