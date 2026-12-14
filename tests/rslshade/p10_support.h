// Spec 052 (libRSLShade) Phase 10 tests: what the failure, session and lifetime programs share. The public API only (plus the engine's own object counters,
// which libRIBCommon exports: common/stats.h).
#ifndef TESTS_RSLSHADE_P10_SUPPORT_H
#define TESTS_RSLSHADE_P10_SUPPORT_H

#include <dirent.h>

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

#include "common/diagnostics.h"
#include "probe_support.h"

#if defined(__APPLE__)
#include <mach/mach.h>
#endif

namespace rslsp10 {

    // True when the calling thread has no diagnostic sink installed: a call of the library installs one for its length (api/internal.h, CCallScope) and must
    // never leave it there, however the call ended (an exception included). Reading it installs nullptr and restores what was there.
    inline bool threadSinkClean() {
        CDiagnosticSink *left = installThreadDiagnosticSink(nullptr);
        installThreadDiagnosticSink(left);
        return left == nullptr;
    }

    using namespace rslsprobe;

    // resident set size in KiB (-1 when unreadable)
    inline long residentKiB() {
#if defined(__APPLE__)
        mach_task_basic_info info;
        mach_msg_type_number_t count = MACH_TASK_BASIC_INFO_COUNT;
        if (task_info(mach_task_self(), MACH_TASK_BASIC_INFO, (task_info_t)&info, &count) != KERN_SUCCESS)
            return -1;
        return (long)(info.resident_size / 1024);
#else
        FILE *f = fopen("/proc/self/statm", "r");
        if (f == nullptr)
            return -1;
        long size = 0, resident = 0;
        const int got = fscanf(f, "%ld %ld", &size, &resident);
        fclose(f);
        return got == 2 ? resident * (sysconf(_SC_PAGESIZE) / 1024) : -1;
#endif
    }

    inline std::vector<unsigned char> readBytes(const std::string &path) {
        std::ifstream in(path, std::ios::binary);
        return std::vector<unsigned char>((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    }

    // FNV-1a over the bits of floats: what two runs of the same batch must agree on
    struct SHash {
            uint64_t h = 1469598103934665603ull;
            void add(const std::vector<float> &v) {
                const unsigned char *p = reinterpret_cast<const unsigned char *>(v.data());
                for (size_t i = 0; i < v.size() * sizeof(float); ++i)
                    h = (h ^ p[i]) * 1099511628211ull;
            }
    };

    // The names of the compiled files of a directory with the extension (no extension in the name), sorted
    inline std::vector<std::string> listCompiled(const std::string &dir, const std::string &ext) {
        std::vector<std::string> names;
        if (DIR *d = opendir(dir.c_str())) {
            while (dirent *e = readdir(d)) {
                const std::string n = e->d_name;
                if (n.size() > ext.size() + 1 && n.compare(n.size() - ext.size() - 1, std::string::npos, "." + ext) == 0)
                    names.push_back(n.substr(0, n.size() - ext.size() - 1));
            }
            closedir(d);
        }
        std::sort(names.begin(), names.end());
        return names;
    }

    // One evaluation of a loaded surface's fresh instance over the 16 x 16 grid: Ci then Oi, as the facade gives them (empty when it failed)
    inline std::vector<float> surfaceRun(OrRslsSession *session, OrRslsShader *shader, bool grid = true, OrStatus *status = nullptr) {
        OrRslsInstance *in = nullptr;
        OrRslsResult *r = nullptr;
        const OrStatus st = orRslsInstanceCreate(shader, OR_RSLS_ROLE_SURFACE, nullptr, &in, &r);
        orRslsResultRelease(r);
        std::vector<float> data;
        if (st == OR_STATUS_OK && in != nullptr) {
            const SOut out = evaluateBoth(session, in, nullptr, makeBatch(grid));
            if (status != nullptr)
                *status = out.status;
            if (out.status == OR_STATUS_OK) {
                data = out.ci;
                data.insert(data.end(), out.oi.begin(), out.oi.end());
            }
        }
        else if (status != nullptr)
            *status = st;
        orRslsInstanceRelease(in);
        return data;
    }

} // namespace rslsp10

#endif
