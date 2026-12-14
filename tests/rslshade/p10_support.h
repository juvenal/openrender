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

    // The memory the process itself has dirtied, in KiB (-1 when unreadable): on macOS the physical footprint (TASK_VM_INFO's phys_footprint, what Activity
    // Monitor shows: dirty private pages, compressed ones included), on Linux the anonymous resident memory (RssAnon). Not the resident set size: that also
    // counts the clean pages of the loaded libraries, which the system evicts and reads back as it likes, so under memory pressure (a loaded CI runner) it
    // moves by megabytes with no allocation behind it (GitHub #340: 4512 KiB on a hosted macOS runner, while locally it moved between -1776 and +992 KiB).
    inline long privateKiB() {
#if defined(__APPLE__)
        task_vm_info_data_t info;
        mach_msg_type_number_t count = TASK_VM_INFO_COUNT;
        if (task_info(mach_task_self(), TASK_VM_INFO, (task_info_t)&info, &count) != KERN_SUCCESS)
            return -1;
        return (long)(info.phys_footprint / 1024);
#else
        FILE *f = fopen("/proc/self/status", "r");
        if (f == nullptr)
            return -1;
        char line[256];
        long kib = -1;
        while (fgets(line, sizeof(line), f) != nullptr)
            if (sscanf(line, "RssAnon: %ld kB", &kib) == 1)
                break;
        fclose(f);
        return kib;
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
