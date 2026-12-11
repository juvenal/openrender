/**
 * src/libshader/tests/loader_support.h
 *
 * What the loader tests of spec 052 share (Loader_ConcurrentParse, Loader_BufferEqualsPath, Jit_BufferModules,
 * Jit_ReleaseModule): reading a directory of compiled shaders, reading a file into memory, a description digest, a file
 * resolver, a resident-memory probe and (JIT builds) a compile of RSL source to .slo bytes through libRSLCompile's memory
 * entry. Header only; no state of its own.
 *
 * describe() turns a loaded description into text that two loads of one shader must share exactly: its name, type,
 * used-parameters and time bits, flags, backend key, every parameter (name, class, type, storage, counts, the default
 * value bytes of a scalar or vector parameter and the text of a string default; an array's default only by its shape, as
 * its tail may be left as the allocator had it), the payload's frame layout (variable sizes, string table, string slots)
 * and, for the interpreter, the two entry points. For a JIT description it says whether the two entry points exist. It reads
 * no pointer value: two descriptions of equal content give equal text wherever they live. The instruction stream is not part
 * of it (see the comment in describe()).
 */
#ifndef SRC_LIBSHADER_TESTS_LOADER_SUPPORT_H
#define SRC_LIBSHADER_TESTS_LOADER_SUPPORT_H

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <sstream>
#include <string>
#include <vector>

#include <unistd.h>
#if defined(__APPLE__)
#include <mach/mach.h>
#endif

#include "common/global.h"
#include "common/variable.h"
#include "libshader/shading/shader.h"
#include "libshader/shading/shaderBackend.h"
#include "libshader/shading/shaderPayload.h"

namespace loadertest {

    // The files of `dir` with extension `ext` (".rslo"), sorted, as {logical name, path}
    struct SShaderFile {
            std::string name;
            std::string path;
    };

    inline std::vector<SShaderFile> listShaders(const std::string &dir, const std::string &ext) {
        std::vector<SShaderFile> files;
        std::error_code ec;
        for (const auto &entry : std::filesystem::directory_iterator(dir, ec)) {
            if (entry.is_regular_file() && entry.path().extension() == ext)
                files.push_back({entry.path().stem().string(), entry.path().string()});
        }
        std::sort(files.begin(), files.end(), [](const SShaderFile &a, const SShaderFile &b) { return a.name < b.name; });
        return files;
    }

    inline std::vector<unsigned char> readFile(const std::string &path) {
        std::ifstream f(path, std::ios::binary);
        return std::vector<unsigned char>((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    }

    // A directory resolver: <dir>/<name>.<extension>
    class CDirResolver : public openrender::shading::IShaderFileResolver {
        public:
            explicit CDirResolver(std::string d) : dir(std::move(d)) {}
            int locate(char *result, const char *name, const char *extension) const override {
                const std::string path = dir + "/" + name + "." + extension;
                if (!std::filesystem::exists(path))
                    return FALSE;
                strcpy(result, path.c_str());
                return TRUE;
            }
            std::string dir;
    };

    inline void hex(std::ostringstream &o, const void *data, size_t bytes) {
        const unsigned char *p = static_cast<const unsigned char *>(data);
        static const char digits[] = "0123456789abcdef";
        for (size_t i = 0; i < bytes; i++)
            o << digits[p[i] >> 4] << digits[p[i] & 15];
    }

    inline std::string describe(const CShader &s) {
        std::ostringstream o;
        o << "name=" << s.name << " type=" << s.type << " used=" << s.usedParameters << " time=" << s.timeGlobals << " flags=" << s.flags
          << " backend=" << (s.backend != nullptr ? s.backend->key() : "none") << "\n";

        for (const CVariable *v = s.parameters; v != nullptr; v = v->next) {
            o << "param " << v->name << " items=" << v->numItems << " floats=" << v->numFloats << " entry=" << v->entry << " usage=" << v->usageMarker
              << " accessor=" << v->accessor << " type=" << (int)v->type << " container=" << (int)v->container << " storage=" << (int)v->storage;
            if (v->defaultValue != nullptr && v->numItems > 1 && v->type != TYPE_STRING) {
                // an array's default is partly what the loader wrote and partly what the allocator left (an array with fewer initialisers
                // than elements): not comparable byte for byte, so only its shape is part of the digest
                o << " array-default";
            }
            else if (v->defaultValue != nullptr) {
                if (v->type == TYPE_STRING) {
                    for (int i = 0; i < v->numItems; i++) {
                        const char *text = reinterpret_cast<char *const *>(v->defaultValue)[i];
                        o << " str[" << i << "]=" << (text != nullptr ? text : "(null)");
                    }
                }
                else {
                    o << " default=";
                    hex(o, v->defaultValue, sizeof(float) * (size_t)v->numFloats * (size_t)(v->numItems > 0 ? v->numItems : 1));
                }
            }
            o << "\n";
        }

        if (s.payload == nullptr)
            return o.str();

        const CRslPayload *p = rslPayloadOf(s);
        o << "layout globals=" << p->numGlobals << " strings=" << p->numStrings << " variables=" << p->numVariables << "\n";
        for (int i = 0; i < p->numVariables; i++)
            o << (i == 0 ? "sizes" : "") << " " << p->varyingSizes[i];
        o << "\n";
        for (int i = 0; i < p->numStrings; i++)
            o << "string[" << i << "]=" << (p->strings[i] != nullptr ? p->strings[i] : "(null)") << "\n";
        o << "slots";
        for (char c : p->stringSlot)
            o << " " << (int)c;
        o << "\n";

        if (s.backend != nullptr && strcmp(s.backend->key(), "rslo") == 0) {
            const CRsloPayload *r = rsloPayloadOf(s);
            o << "entry code=" << r->codeEntryPoint << " init=" << r->initEntryPoint << "\n";
            // The instruction stream itself is not read: the loader does not store its length, and the operand pointer of an instruction
            // it does not give operands is left as the allocator had it, so no length can be derived from the block. The code is compared
            // by what it does (Loader_BufferEqualsPath runs the surfaces), and both routes share one parse body, so equal entry points and
            // an equal frame layout and parameter table are the loader-level evidence.
        }
#ifdef OPENRENDER_HAVE_LLVM
        else if (s.backend != nullptr && strcmp(s.backend->key(), "slo") == 0) {
            const CSloPayload *j = sloPayloadOf(s);
            o << "jit entry=" << (j->jitEntry != nullptr ? 1 : 0) << " init=" << (j->jitInitEntry != nullptr ? 1 : 0) << "\n";
        }
#endif
        return o.str();
    }

    // The coordinate and colour systems a shipped shader names that the standalone services double does not know on its own: the renderer answers
    // each of them (an unknown name leaves the engine's system kind unset), identity matrices here. "object" stays unregistered: a
    // run with no shaded object answers NoObject for it, as the standalone harness does. A template, so this header needs no include of the
    // double's header.
    template <class Services>
    void registerStandardSpaces(Services &svc) {
        svc.setMatrix("current", COORDINATE_CURRENT);
        svc.setMatrix("world", COORDINATE_WORLD);
        svc.setMatrix("shader", COORDINATE_SHADER);
        svc.setMatrix("camera", COORDINATE_CAMERA);
        svc.setMatrix("screen", COORDINATE_SCREEN);
        svc.setMatrix("raster", COORDINATE_RASTER);
        svc.setMatrix("NDC", COORDINATE_NDC);
        svc.setMatrix("light", COORDINATE_LIGHT);
        svc.setMatrix("rgb", COLOR_RGB);
        svc.setMatrix("hsv", COLOR_HSV);
        svc.setMatrix("hsl", COLOR_HSL);
        svc.setMatrix("xyz", COLOR_XYZ);
        svc.setMatrix("CIE", COLOR_CIE);
        svc.setMatrix("yiq", COLOR_YIQ);
        svc.setMatrix("xyY", COLOR_XYY);
    }

    // The resident set of this process in KB (macOS: task_basic_info resident_size; Linux: /proc/self/statm), 0 if unreadable
    inline size_t residentKB() {
#if defined(__APPLE__)
        mach_task_basic_info_data_t info;
        mach_msg_type_number_t count = MACH_TASK_BASIC_INFO_COUNT;
        if (task_info(mach_task_self(), MACH_TASK_BASIC_INFO, (task_info_t)&info, &count) != KERN_SUCCESS)
            return 0;
        return (size_t)(info.resident_size / 1024);
#else
        long total = 0, resident = 0;
        FILE *f = fopen("/proc/self/statm", "r");
        if (f == nullptr)
            return 0;
        if (fscanf(f, "%ld %ld", &total, &resident) != 2)
            resident = 0;
        fclose(f);
        return (size_t)resident * (size_t)(sysconf(_SC_PAGESIZE) / 1024);
#endif
    }

    // The memory this process is charged for, in KB: macOS phys_footprint (task_vm_info), which counts the pages the system has compressed or
    // swapped out of the resident set as still the process's (resident_size shrinks when it does, which on this machine is all the time, and
    // would let a leak pass); Linux: the resident set (/proc/self/statm), which Linux does not compress. 0 if unreadable.
    inline size_t footprintKB() {
#if defined(__APPLE__)
        task_vm_info_data_t info;
        mach_msg_type_number_t count = TASK_VM_INFO_COUNT;
        if (task_info(mach_task_self(), TASK_VM_INFO, (task_info_t)&info, &count) != KERN_SUCCESS)
            return 0;
        return (size_t)(info.phys_footprint / 1024);
#else
        return residentKB();
#endif
    }

} // namespace loadertest

#ifdef OPENRENDER_HAVE_LLVM
#include "RSLCompile.hpp"

namespace loadertest {

    // RSL source to .slo bytes through the compiler library's memory entry (no file is written). Empty on a compile error.
    inline std::vector<unsigned char> compileSlo(const std::string &source, const std::string &logicalName, const std::vector<std::string> &shadeopDirs = {}) {
        openrender::rslc::Session session = openrender::rslc::Session::create();
        openrender::rslc::Options options;
        options.format = OR_RSLC_FORMAT_SLO;
        options.shadeopDirs = shadeopDirs;
        openrender::rslc::Result result = session.compileMemory(source, logicalName, &options);
        if (result.status() != OR_STATUS_OK) {
            for (const auto &d : result.diagnostics())
                fprintf(stderr, "compileSlo(%s): %s\n", logicalName.c_str(), d.text.c_str());
            return {};
        }
        const std::vector<std::byte> bytes = result.objectCopy();
        std::vector<unsigned char> out(bytes.size());
        memcpy(out.data(), bytes.data(), bytes.size());
        return out;
    }

} // namespace loadertest
#endif

#endif
