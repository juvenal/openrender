// Spec 052 (libRSLShade) Phase 8 tests: a host that answers what the test tells it to. The PUBLIC API only (RSLShade.h): a test that includes this
// header is a program an editor could write. One host per test; every callback is recorded, so a test can say which names reached the host and
// which did not (the library answers `current`, `camera`, `world`, `object`, `shader` and `light` itself).
#ifndef TESTS_RSLSHADE_HOST_SUPPORT_H
#define TESTS_RSLSHADE_HOST_SUPPORT_H

#include <cstdint>
#include <cstring>
#include <functional>
#include <map>
#include <mutex>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "RSLShade.h"

namespace rslshost {

    // A value the host stores for an attribute, an option or a renderer information name
    struct SStored {
            OrRslsQueryStatus status = OR_RSLS_FOUND;
            OrRslsValueType type = OR_RSLS_VALUE_FLOAT;
            std::vector<float> floats;
            std::vector<std::string> strings;
            std::vector<const char *> stringPointers; // built when the value is added
    };

    // A coordinate system the host names: its matrices and, for a moving one, the shutter-close key
    struct SMatrix {
            OrRslsQueryStatus status = OR_RSLS_FOUND;
            float from[16], to[16];
            bool moving = false;
            float from1[16], to1[16];
    };

    struct SImage {
            OrRslsImageInfo info{};
            std::vector<unsigned char> pixels; // rows top first, tightly packed
    };

    class CHost {
        public:
            // ---- what the host knows ----
            std::map<std::pair<int, std::string>, SStored> values; // (scope, name)
            std::map<std::string, SMatrix> matrices;
            std::map<std::string, std::string> paths; // resolveTexture
            std::map<std::string, SImage> images;     // describeImage / readImage

            // ---- which members the table has (a member left out is UNAVAILABLE / absent) ----
            bool hasAttribute = true, hasMatrix = true, hasResolve = true, hasDescribe = true, hasRead = true;

            // ---- what it saw ----
            struct SCall {
                    std::string member; // "attribute", "matrix", "resolve", "describe", "read"
                    int scope = 0;
                    std::string name;
                    int expected = 0;
            };
            std::vector<SCall> calls;
            mutable std::mutex callsLock; // callbacks may run on several threads at once; the maps above are read-only while they do
            int count(const std::string &member, const std::string &name = "") const {
                std::lock_guard<std::mutex> guard(callsLock);
                int n = 0;
                for (const SCall &c : calls)
                    if (c.member == member && (name.empty() || c.name == name))
                        ++n;
                return n;
            }

            // ---- members whose callbacks throw a C++ exception (the library must catch it: nothing unwinds through the C API) ----
            std::set<std::string> throwIn;

            // ---- a hook run inside every callback (the re-entry tests) ----
            std::function<void(const std::string &member)> inCallback;

            void setFloats(OrRslsScope scope, const std::string &name, std::vector<float> f, OrRslsValueType type) {
                SStored s;
                s.type = type;
                s.floats = std::move(f);
                values[{(int)scope, name}] = std::move(s);
            }
            void setString(OrRslsScope scope, const std::string &name, std::vector<std::string> strings) {
                SStored s;
                s.type = OR_RSLS_VALUE_STRING;
                s.strings = std::move(strings);
                for (const std::string &t : s.strings)
                    s.stringPointers.push_back(t.c_str());
                values[{(int)scope, name}] = std::move(s);
                // the pointers must point into the stored copy
                SStored &stored = values[{(int)scope, name}];
                stored.stringPointers.clear();
                for (const std::string &t : stored.strings)
                    stored.stringPointers.push_back(t.c_str());
            }
            void setStatus(OrRslsScope scope, const std::string &name, OrRslsQueryStatus status) {
                SStored s;
                s.status = status;
                s.floats = {0.0f};
                values[{(int)scope, name}] = std::move(s);
            }
            void setMatrix(const std::string &name, const float *from, const float *to, const float *from1 = nullptr, const float *to1 = nullptr) {
                SMatrix m;
                std::memcpy(m.from, from, sizeof(m.from));
                std::memcpy(m.to, to, sizeof(m.to));
                m.moving = from1 != nullptr;
                if (from1 != nullptr) {
                    std::memcpy(m.from1, from1, sizeof(m.from1));
                    std::memcpy(m.to1, to1, sizeof(m.to1));
                }
                matrices[name] = m;
            }

            // The table for orRslsSessionCreate: the members this host has, `user` pointing at it
            OrRslsHostServices table() {
                OrRslsHostServices t;
                std::memset(&t, 0, sizeof(t));
                t.structSize = sizeof(t);
                t.user = this;
                if (hasAttribute)
                    t.getAttribute = &getAttributeThunk;
                if (hasMatrix)
                    t.getMatrix = &getMatrixThunk;
                if (hasResolve)
                    t.resolveTexture = &resolveThunk;
                if (hasDescribe)
                    t.describeImage = &describeThunk;
                if (hasRead)
                    t.readImage = &readThunk;
                return t;
            }

        private:
            static CHost *self(void *user) { return static_cast<CHost *>(user); }
            void record(const char *member, int scope, const char *name, int expected) {
                {
                    std::lock_guard<std::mutex> guard(callsLock);
                    calls.push_back({member, scope, name != nullptr ? name : "", expected});
                }
                if (inCallback)
                    inCallback(member);
                if (throwIn.count(member) != 0)
                    throw std::runtime_error(std::string("the host's ") + member + " throws");
            }
            static void getAttributeThunk(void *user, OrRslsScope scope, const char *name, OrRslsValueType expected, OrRslsValue *out) {
                CHost *h = self(user);
                h->record("attribute", (int)scope, name, (int)expected);
                out->status = OR_RSLS_NOT_FOUND;
                auto it = h->values.find({(int)scope, name != nullptr ? name : ""});
                if (it == h->values.end())
                    return;
                const SStored &s = it->second;
                out->status = s.status;
                out->type = s.type;
                if (s.type == OR_RSLS_VALUE_STRING) {
                    out->count = (uint32_t)s.strings.size();
                    out->strings = s.stringPointers.data();
                }
                else {
                    out->count = (uint32_t)s.floats.size();
                    out->floats = s.floats.data();
                }
            }
            static void getMatrixThunk(void *user, const char *name, OrRslsMatrixAnswer *out) {
                CHost *h = self(user);
                h->record("matrix", 0, name, 0);
                out->status = OR_RSLS_NOT_FOUND;
                auto it = h->matrices.find(name != nullptr ? name : "");
                if (it == h->matrices.end())
                    return;
                const SMatrix &m = it->second;
                out->status = m.status;
                std::memcpy(out->from, m.from, sizeof(out->from));
                std::memcpy(out->to, m.to, sizeof(out->to));
                out->hasShutterClose = m.moving ? 1 : 0;
                if (m.moving) {
                    std::memcpy(out->from1, m.from1, sizeof(out->from1));
                    std::memcpy(out->to1, m.to1, sizeof(out->to1));
                }
            }
            static int32_t resolveThunk(void *user, const char *name, char *path, size_t capacity) {
                CHost *h = self(user);
                h->record("resolve", 0, name, 0);
                auto it = h->paths.find(name != nullptr ? name : "");
                if (it == h->paths.end() || it->second.size() + 1 > capacity)
                    return 0;
                std::memcpy(path, it->second.c_str(), it->second.size() + 1);
                return 1;
            }
            static int32_t describeThunk(void *user, const char *name, OrRslsImageInfo *out) {
                CHost *h = self(user);
                h->record("describe", 0, name, 0);
                auto it = h->images.find(name != nullptr ? name : "");
                if (it == h->images.end())
                    return 0;
                const uint32_t callerSize = out->structSize;
                OrRslsImageInfo info = it->second.info;
                info.structSize = sizeof(info);
                std::memcpy(out, &info, callerSize < sizeof(info) ? callerSize : sizeof(info));
                out->structSize = callerSize;
                return 1;
            }
            static int32_t readThunk(void *user, const char *name, void *dest, size_t rowStride) {
                CHost *h = self(user);
                h->record("read", 0, name, 0);
                auto it = h->images.find(name != nullptr ? name : "");
                if (it == h->images.end())
                    return 0;
                const SImage &img = it->second;
                const size_t bytes = (img.info.sampleType == OR_RSLS_SAMPLE_U8 ? 1 : img.info.sampleType == OR_RSLS_SAMPLE_U16 ? 2
                                                                                                                               : 4);
                const size_t row = (size_t)img.info.width * img.info.channels * bytes;
                for (uint32_t y = 0; y < img.info.height; ++y)
                    std::memcpy(static_cast<unsigned char *>(dest) + (size_t)y * rowStride, img.pixels.data() + (size_t)y * row, row);
                return 1;
            }
    };

    // Column-major matrices of the tests: a scale and a translation (the translation in elements 12 to 14), and its inverse
    inline void scaleTranslate(float *m, float sx, float sy, float sz, float tx, float ty, float tz) {
        std::memset(m, 0, 16 * sizeof(float));
        m[0] = sx;
        m[5] = sy;
        m[10] = sz;
        m[12] = tx;
        m[13] = ty;
        m[14] = tz;
        m[15] = 1.0f;
    }
    inline void scaleTranslateInverse(float *m, float sx, float sy, float sz, float tx, float ty, float tz) {
        scaleTranslate(m, 1.0f / sx, 1.0f / sy, 1.0f / sz, -tx / sx, -ty / sy, -tz / sz);
    }

} // namespace rslshost

#endif
