// Spec 044, Phase 3: the .slo modules the format tests load, built at test time (JIT builds only).
//
// Each module starts as the real output of `oshader --jit` for a small source (OSHADER_BIN, SHADER_INCLUDES, and for the DSO probe SHADEOP_MODULE_DIR,
// as the LibShader_Format_* tests use them) and is then edited with the project's own LLVM, the same technique as `rewriteSloFormat` in
// src/libshader/tests/test_format_versions.cpp and `Compiler_TimeGlobalsNode`: the module stays an ordinary, linkable one and only its named
// metadata changes. No bitcode is crafted by hand.
//
//   openrender.slo.format          = !{i32 2, i32 <minor>, i32 0}
//   openrender.shader.format     = !{!"2.0"}                               (format 2.3.0)
//   openrender.shader.vars         += !{!"weights", !"float", !"resizable", !"false", !"32", !""}
//        a resizable variable: the storage word is "resizable" and the size field is the slot's size in bytes (the array header, 32 at most)
#ifndef TESTS_RSL2_SLO_BUILDER_H
#define TESTS_RSL2_SLO_BUILDER_H

#include <cstdlib>
#include <string>
#include <system_error>
#include <vector>

#include <llvm/Bitcode/BitcodeReader.h>
#include <llvm/Bitcode/BitcodeWriter.h>
#include <llvm/IR/Constants.h>
#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Metadata.h>
#include <llvm/IR/Module.h>
#include <llvm/Support/MemoryBuffer.h>
#include <llvm/Support/raw_ostream.h>

#include "format_support.h"

namespace rsl2fmt {

    enum class ESource { Plain,
                         Time,
                         Dso,
                         Resizable }; // Phase 10: a shader with a resizable local, compiled by oshader --jit as it is

    struct SSloSpec {
            ESource source = ESource::Plain;
            int minor = -1;            // the minor to record; -1 keeps what oshader wrote
            std::string formatNode;   // when not empty, set openrender.shader.format to this value ("2.0")
            bool noMarker = false;    // remove openrender.shader.format (a module of before GitHub #405)
            bool resizableVar = false; // add a resizable variable to openrender.shader.vars
    };

    inline std::string sourceText(const std::string &name, ESource source) {
        switch (source) {
            case ESource::Time:
                return "surface " + name + "()\n{\n    Ci = color(time, 0.5, 0.25);\n    Oi = Os;\n}\n";
            case ESource::Resizable:
                return "surface " + name + "()\n{\n    float a[];\n    push(a, 0.25);\n    push(a, 0.5);\n    Ci = color(a[0], a[1], arraylength(a) / 4);\n    Oi = Os;\n}\n";
            case ESource::Dso:
                return "surface " + name + "()\n{\n    float v = probe_add(0.25, 0.5);\n    Ci = color(v, v, v);\n    Oi = Os;\n}\n";
            default:
                return "surface " + name + "()\n{\n    Ci = color(1, 0.5, 0.25);\n    Oi = Os;\n}\n";
        }
    }

    // Compile dir/name.sl with `oshader --jit`; false when the tool or the compile is missing
    inline bool compileSlo(const std::string &dir, const std::string &name, ESource source) {
        const char *oshader = std::getenv("OSHADER_BIN");
        const char *includes = std::getenv("SHADER_INCLUDES");
        const char *modules = std::getenv("SHADEOP_MODULE_DIR");
        if (oshader == nullptr || (source == ESource::Dso && modules == nullptr))
            return false;
        writeFile(dir + "/" + name + ".sl", sourceText(name, source));
        const std::string cmd = std::string("\"") + oshader + "\"" + (includes != nullptr ? std::string(" -I") + includes : "") +
                                (source == ESource::Dso ? std::string(" -I") + modules : "") + " --jit " + dir + "/" + name + ".sl -o " + dir + "/" + name +
                                ".slo >/dev/null 2>&1";
        return std::system(cmd.c_str()) == 0;
    }

    inline bool editSlo(const std::string &path, const SSloSpec &spec) {
        llvm::LLVMContext context;
        auto buffer = llvm::MemoryBuffer::getFile(path);
        if (!buffer)
            return false;
        auto module = llvm::parseBitcodeFile((*buffer)->getMemBufferRef(), context);
        if (!module)
            return false;
        llvm::Type *i32 = llvm::Type::getInt32Ty(context);
        if (spec.minor >= 0) {
            if (llvm::NamedMDNode *old = (*module)->getNamedMetadata("openrender.slo.format"))
                (*module)->eraseNamedMetadata(old);
            llvm::Metadata *ops[3] = {llvm::ConstantAsMetadata::get(llvm::ConstantInt::get(i32, 2)),
                                      llvm::ConstantAsMetadata::get(llvm::ConstantInt::get(i32, spec.minor)),
                                      llvm::ConstantAsMetadata::get(llvm::ConstantInt::get(i32, 0))};
            (*module)->getOrInsertNamedMetadata("openrender.slo.format")->addOperand(llvm::MDNode::get(context, ops));
        }
        if (spec.noMarker) { // a module written before GitHub #405: no marker node
            if (llvm::NamedMDNode *old = (*module)->getNamedMetadata("openrender.shader.format"))
                (*module)->eraseNamedMetadata(old);
        }
        if (!spec.formatNode.empty()) {
            if (llvm::NamedMDNode *old = (*module)->getNamedMetadata("openrender.shader.format"))
                (*module)->eraseNamedMetadata(old);
            llvm::Metadata *ops[1] = {llvm::MDString::get(context, spec.formatNode)};
            (*module)->getOrInsertNamedMetadata("openrender.shader.format")->addOperand(llvm::MDNode::get(context, ops));
        }
        if (spec.resizableVar) {
            llvm::Metadata *ops[6] = {llvm::MDString::get(context, "weights"), llvm::MDString::get(context, "float"),
                                      llvm::MDString::get(context, "resizable"), llvm::MDString::get(context, "false"),
                                      llvm::MDString::get(context, "32"), llvm::MDString::get(context, "")};
            (*module)->getOrInsertNamedMetadata("openrender.shader.vars")->addOperand(llvm::MDNode::get(context, ops));
        }
        std::error_code ec;
        llvm::raw_fd_ostream out(path, ec);
        if (ec)
            return false;
        llvm::WriteBitcodeToFile(**module, out);
        out.flush();
        return true;
    }

    // dir/name.slo, built from `spec`; empty on failure
    inline std::string buildSlo(const std::string &dir, const std::string &name, const SSloSpec &spec) {
        if (!compileSlo(dir, name, spec.source))
            return "";
        const std::string path = dir + "/" + name + ".slo";
        if ((spec.minor >= 0 || !spec.formatNode.empty() || spec.resizableVar || spec.noMarker) && !editSlo(path, spec))
            return "";
        return path;
    }

    // Whether the module has the named metadata `key`
    inline bool sloHasNode(const std::string &path, const char *key) {
        llvm::LLVMContext context;
        auto buffer = llvm::MemoryBuffer::getFile(path);
        if (!buffer)
            return false;
        auto module = llvm::parseBitcodeFile((*buffer)->getMemBufferRef(), context);
        return module && (*module)->getNamedMetadata(key) != nullptr;
    }

    // The strings of the operand of openrender.shader.vars whose first string is `variable` (the vars node's tuple: name, type, storage, writable, size, default),
    // or an empty vector
    inline std::vector<std::string> sloVarsEntry(const std::string &path, const std::string &variable) {
        std::vector<std::string> out;
        llvm::LLVMContext context;
        auto buffer = llvm::MemoryBuffer::getFile(path);
        if (!buffer)
            return out;
        auto module = llvm::parseBitcodeFile((*buffer)->getMemBufferRef(), context);
        if (!module)
            return out;
        const llvm::NamedMDNode *node = (*module)->getNamedMetadata("openrender.shader.vars");
        if (node == nullptr)
            return out;
        for (unsigned i = 0; i < node->getNumOperands(); ++i) {
            const llvm::MDNode *entry = node->getOperand(i);
            if (entry->getNumOperands() == 0)
                continue;
            const auto *first = llvm::dyn_cast<llvm::MDString>(entry->getOperand(0));
            if (first == nullptr || first->getString() != variable)
                continue;
            for (unsigned k = 0; k < entry->getNumOperands(); ++k) {
                const auto *text = llvm::dyn_cast<llvm::MDString>(entry->getOperand(k));
                out.push_back(text != nullptr ? text->getString().str() : std::string("<not a string>"));
            }
            return out;
        }
        return out;
    }

    // The three numbers of openrender.slo.format, or false
    inline bool sloFormatOf(const std::string &path, int out[3]) {
        llvm::LLVMContext context;
        auto buffer = llvm::MemoryBuffer::getFile(path);
        if (!buffer)
            return false;
        auto module = llvm::parseBitcodeFile((*buffer)->getMemBufferRef(), context);
        if (!module)
            return false;
        const llvm::NamedMDNode *node = (*module)->getNamedMetadata("openrender.slo.format");
        if (node == nullptr || node->getNumOperands() != 1 || node->getOperand(0)->getNumOperands() != 3)
            return false;
        for (int i = 0; i < 3; ++i) {
            auto *c = llvm::mdconst::dyn_extract<llvm::ConstantInt>(node->getOperand(0)->getOperand(i));
            if (c == nullptr)
                return false;
            out[i] = static_cast<int>(c->getSExtValue());
        }
        return true;
    }

} // namespace rsl2fmt

#endif
