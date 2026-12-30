// The compiler's record of the time globals a shader names itself (spec 060, FR-023, research R5, contracts/internal-interfaces.md, the .slo format).
//
// `oshader --jit` writes the optional named metadata `openrender.shader.timeglobals` (one string operand: the decimal bitmask of PARAMETER_TIME, PARAMETER_DTIME and
// PARAMETER_DPDTIME the shader names) only when the IR names `time`, `dtime` or `dPdtime` as an operand or a result, and then records the .slo format 2.2.0; every
// other module records 2.3.0 like every module (GitHub #405) and has no node. The emitter's own load of `time` for transmission(), visibility() and the others, which is not an
// IR operand, never sets it: the cases below that only call shadow(), environment(), transmission() or visibility() have no node.
// The pinned shaders are checked here too: none of the compiled shipped and probe shaders of SHADER_DIRS carries the node.
// Environment: OSHADER_BIN, FIXTURE_DIR (fixtures/time_globals), SHADER_INCLUDES, SHADER_DIRS (directories of compiled .slo files, separated by ':').
#include <cstdio>
#include <cstdlib>
#include <dirent.h>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

#include <llvm/Bitcode/BitcodeReader.h>
#include <llvm/IR/Constants.h>
#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Metadata.h>
#include <llvm/IR/Module.h>
#include <llvm/Support/MemoryBuffer.h>

#include "common/rendererc.h"
#include "common/sloFormat.h"
#include "../../../tests/support/scopedTempDir.h"

static int g_passed = 0, g_failed = 0;

#define CHECK(cond, msg)                                                                          \
    do {                                                                                          \
        if (cond)                                                                                 \
            ++g_passed;                                                                           \
        else {                                                                                    \
            fprintf(stderr, "FAIL: %s  (%s:%d)\n", std::string(msg).c_str(), __FILE__, __LINE__); \
            ++g_failed;                                                                           \
        }                                                                                         \
    } while (0)

static std::string g_oshader, g_fixtures, g_includes, g_work;

static bool compile(const std::string &name) {
    const std::string out = g_work + "/" + name + ".slo";
    unlink(out.c_str());
    const std::string cmd = "\"" + g_oshader + "\" -q --jit -I \"" + g_fixtures + "\" -I \"" + g_includes + "\" -o \"" + out + "\" \"" + g_fixtures + "/" + name + ".sl\" >/dev/null 2>&1";
    return system(cmd.c_str()) == 0 && access(out.c_str(), F_OK) == 0;
}

struct Facts {
        bool read = false;
        bool hasNode = false;
        std::string node; // the node's string operand
        int format[3] = {0, 0, 0};
};

static Facts read(const std::string &path) {
    Facts f;
    llvm::LLVMContext context;
    auto buffer = llvm::MemoryBuffer::getFile(path);
    if (!buffer)
        return f;
    auto module = llvm::parseBitcodeFile((*buffer)->getMemBufferRef(), context);
    if (!module)
        return f;
    f.read = true;
    if (const llvm::NamedMDNode *node = (*module)->getNamedMetadata("openrender.shader.timeglobals")) {
        f.hasNode = true;
        if (node->getNumOperands() == 1 && node->getOperand(0)->getNumOperands() == 1)
            if (auto *s = llvm::dyn_cast<llvm::MDString>(node->getOperand(0)->getOperand(0)))
                f.node = s->getString().str();
    }
    if (const llvm::NamedMDNode *node = (*module)->getNamedMetadata(SLO_FORMAT_KEY))
        if (node->getNumOperands() == 1 && node->getOperand(0)->getNumOperands() == 3)
            for (int i = 0; i < 3; ++i)
                if (auto *c = llvm::mdconst::dyn_extract<llvm::ConstantInt>(node->getOperand(0)->getOperand(i)))
                    f.format[i] = (int)c->getSExtValue();
    return f;
}

int main() {
    const char *bin = getenv("OSHADER_BIN");
    const char *fix = getenv("FIXTURE_DIR");
    const char *inc = getenv("SHADER_INCLUDES");
    const char *dirs = getenv("SHADER_DIRS");
    CHECK(bin && fix && inc && dirs, "OSHADER_BIN, FIXTURE_DIR, SHADER_INCLUDES and SHADER_DIRS must be set");
    if (!bin || !fix || !inc || !dirs)
        return 1;
    g_oshader = bin;
    g_fixtures = fix;
    g_includes = inc;
    g_work = ScopedTempDir::processDir("time_globals_node");

    struct Reader {
            const char *name;
            unsigned mask; // the node's decimal bitmask
    };
    const Reader readers[] = {{"reads_time", PARAMETER_TIME},
                              {"reads_dtime", PARAMETER_DTIME},
                              {"reads_dpdtime", PARAMETER_DPDTIME},
                              {"reads_all", PARAMETER_TIME | PARAMETER_DTIME | PARAMETER_DPDTIME},
                              {"light_reads_time", PARAMETER_TIME}};
    for (const Reader &r : readers) {
        CHECK(compile(r.name), std::string(r.name) + ": oshader --jit must compile it");
        const Facts f = read(g_work + "/" + r.name + ".slo");
        CHECK(f.read, std::string(r.name) + ": the module must read back");
        CHECK(f.hasNode, std::string(r.name) + ": a shader that names a time global carries openrender.shader.timeglobals");
        CHECK(f.node == std::to_string(r.mask), std::string(r.name) + ": the node is the decimal bitmask " + std::to_string(r.mask) + ", it is '" + f.node + "'");
        CHECK(f.format[0] == 2 && f.format[1] == 3 && f.format[2] == 0, std::string(r.name) + ": a module with the node records 2.3.0, it records " + std::to_string(f.format[0]) + "." + std::to_string(f.format[1]) + "." + std::to_string(f.format[2]));
    }
    for (const char *name : {"shadow_only", "environment_only", "transmission_only", "visibility_only", "plain"}) {
        CHECK(compile(name), std::string(name) + ": oshader --jit must compile it");
        const Facts f = read(g_work + "/" + name + ".slo");
        CHECK(f.read, std::string(name) + ": the module must read back");
        CHECK(!f.hasNode, std::string(name) + ": no explicit read of a time global: no openrender.shader.timeglobals node (its time bit comes from the builtin's row)");
        CHECK(f.format[0] == 2 && f.format[1] == 3 && f.format[2] == 0, std::string(name) + ": a module without the node records 2.3.0, it records " + std::to_string(f.format[0]) + "." + std::to_string(f.format[1]) + "." + std::to_string(f.format[2]));
    }

    // the pinned shaders: none gains the node (the shipped library and the probes)
    int scanned = 0;
    std::string list = dirs;
    for (size_t at = 0; at < list.size();) {
        size_t end = list.find(':', at);
        if (end == std::string::npos)
            end = list.size();
        const std::string dir = list.substr(at, end - at);
        at = end + 1;
        if (DIR *d = opendir(dir.c_str())) {
            while (const dirent *e = readdir(d)) {
                const std::string file = e->d_name;
                if (file.size() > 4 && file.compare(file.size() - 4, 4, ".slo") == 0) {
                    const Facts f = read(dir + "/" + file);
                    ++scanned;
                    CHECK(f.read && !f.hasNode, dir + "/" + file + ": a pinned shader must not gain the node");
                }
            }
            closedir(d);
        }
    }
    CHECK(scanned > 100, "the pinned .slo files must be found (" + std::to_string(scanned) + ")");
    printf("%d passed, %d failed (%d pinned modules scanned)\n", g_passed, g_failed, scanned);
    return g_failed == 0 ? 0 : 1;
}
