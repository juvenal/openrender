// Spec 052 (libRSLShade) Phase 10 helper: rewrites the format record of a .slo with the project's own LLVM, so that a test can make a module of a format this
// renderer does not read (a future MAJOR or MINOR) from a good one. No crafted binary: the module is parsed, its named metadata "openrender.slo.format" is replaced
// and the module is written back (the same edit src/libshader/tests/test_format_versions.cpp makes).
//
// Usage: rslshade_slo_patch <in.slo> <out.slo> <major> <minor> <patch>
#include <cstdio>
#include <cstdlib>
#include <system_error>

#include "llvm/Bitcode/BitcodeReader.h"
#include "llvm/Bitcode/BitcodeWriter.h"
#include "llvm/IR/Constants.h"
#include "llvm/IR/LLVMContext.h"
#include "llvm/IR/Metadata.h"
#include "llvm/IR/Module.h"
#include "llvm/Support/MemoryBuffer.h"
#include "llvm/Support/raw_ostream.h"

int main(int argc, char **argv) {
    if (argc != 6) {
        fprintf(stderr, "usage: rslshade_slo_patch <in.slo> <out.slo> <major> <minor> <patch>\n");
        return 2;
    }
    llvm::LLVMContext context;
    auto buffer = llvm::MemoryBuffer::getFile(argv[1]);
    if (!buffer) {
        fprintf(stderr, "cannot read %s\n", argv[1]);
        return 1;
    }
    auto module = llvm::parseBitcodeFile((*buffer)->getMemBufferRef(), context);
    if (!module) {
        fprintf(stderr, "cannot parse %s\n", argv[1]);
        return 1;
    }
    const char *key = "openrender.slo.format";
    if (llvm::NamedMDNode *old = (*module)->getNamedMetadata(key))
        (*module)->eraseNamedMetadata(old);
    llvm::Type *i32 = llvm::Type::getInt32Ty(context);
    llvm::Metadata *ops[3];
    for (int i = 0; i < 3; ++i)
        ops[i] = llvm::ConstantAsMetadata::get(llvm::ConstantInt::get(i32, std::atoi(argv[3 + i])));
    (*module)->getOrInsertNamedMetadata(key)->addOperand(llvm::MDNode::get(context, ops));
    std::error_code ec;
    llvm::raw_fd_ostream out(argv[2], ec);
    if (ec) {
        fprintf(stderr, "cannot write %s\n", argv[2]);
        return 1;
    }
    llvm::WriteBitcodeToFile(**module, out);
    out.flush();
    return 0;
}
