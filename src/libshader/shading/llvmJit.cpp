/**
 * Project: openRender
 *
 * File: llvmJit.cpp
 *
 * Description:
 *   CLLVMJitEngine implementation: Manages ORC JIT v2 for on-the-fly shader compilation.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */

#include "llvmJit.h"
#include "common/diagnostics.h"
#include "common/sloFormat.h"
#include "logging.hpp"

#include <cstdio>

// LLVM headers generate warnings under our strict flags; suppress them for this block only.
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-parameter"
#pragma GCC diagnostic ignored "-Wshadow"
#pragma GCC diagnostic ignored "-Wpedantic"
#include <llvm/Bitcode/BitcodeReader.h>
#include <llvm/ExecutionEngine/Orc/JITTargetMachineBuilder.h>
#include <llvm/ExecutionEngine/Orc/ExecutorProcessControl.h>
#include <llvm/ExecutionEngine/Orc/LLJIT.h>
#include <llvm/ExecutionEngine/Orc/MapperJITLinkMemoryManager.h>
#include <llvm/ExecutionEngine/Orc/MemoryMapper.h>
#include <llvm/Config/llvm-config.h>
#include <llvm/IR/Metadata.h>
#include <llvm/IR/Module.h>
#include <llvm/Support/DynamicLibrary.h>
#include <llvm/Support/Error.h>
#include <llvm/Support/MemoryBuffer.h>
#include <llvm/Support/TargetSelect.h>
#include <llvm/Support/raw_ostream.h>
#pragma GCC diagnostic pop

// CLLVMJitEngine::extractMetadataFromModule / extractMetadataFromFile now live in
// llvmJitMetadata.cpp, built into the standalone libshader_jitmeta static library.
// That code touches only LLVM bitcode APIs (no ri/CRenderer symbols), so tools like
// sloinfo that only need metadata inspection can link it without pulling in the rest
// of libshader_shading (sloinfo needs neither the JIT nor a renderer).

// =========================================================================
// CLLVMJitEngine constructor / destructor / getInstance
// =========================================================================
void CLLVMJitEngine::addProcessSymbol(const char *name, void *addr) {
    llvm::sys::DynamicLibrary::AddSymbol(name, addr);
}

CLLVMJitEngine::CLLVMJitEngine() {
    // LLVM requires native target initialization before any JIT compilation.
    llvm::InitializeNativeTarget();
    llvm::InitializeNativeTargetAsmPrinter();
    llvm::InitializeNativeTargetAsmParser();

    llvm::orc::LLJITBuilder builder;
#if LLVM_VERSION_MAJOR == 18
    // LLVM 18.1's default in-process JITLink memory manager (jitlink::InProcessMemoryManager) never unmaps what a removed
    // dylib allocated: each module that was materialised leaves its two 4 KB pages (8 KB) mapped for the life of the process,
    // although deallocate() runs (measured on Ubuntu 24.04, LLVM 18.1.3: 1000 load/remove cycles leave 2000 mappings; the heap
    // is flat; spec 052, Jit_ReleaseModule). The mapper-based manager releases every reservation it made, so it is the manager
    // of this engine's executor control. The code it places is the same; only where the pages come from differs. Checked on 18
    // only: other versions keep LLJIT's default.
    {
        auto memMgr = llvm::orc::MapperJITLinkMemoryManager::CreateWithMapper<llvm::orc::InProcessMemoryMapper>(1024 * 1024);
        if (memMgr) {
            auto epc = llvm::orc::SelfExecutorProcessControl::Create(nullptr, nullptr, std::move(*memMgr));
            if (epc)
                builder.setExecutorProcessControl(std::move(*epc));
            else
                llvm::consumeError(epc.takeError());
        }
        else
            llvm::consumeError(memMgr.takeError());
    }
#endif
    auto jitOrErr = builder.create();
    if (!jitOrErr) {
        log_error("Failed to create LLJIT instance: {}", llvm::toString(jitOrErr.takeError()));
        return;
    }
    jit = std::move(*jitOrErr);

    // Keep the default reporting (stderr) and also remember the text, so a failed bind
    // can name the unresolved symbols in the diagnostic.
    jit->getExecutionSession().setErrorReporter([this](llvm::Error err) {
        const std::string text = llvm::toString(std::move(err));
        // the thread's sink may take it (spec 052, E12: a record of the library's call); with none it goes to stderr as llvm::errs() wrote it (both are fd 2, unbuffered)
        const std::string line = "JIT session error: " + text + "\n";
        engineText(ENGINE_TEXT_JIT, line.data(), line.size(), stderr);
        std::lock_guard<std::mutex> lock(sessionErrorMutex_);
        if (!sessionErrors_.empty())
            sessionErrors_ += " ";
        sessionErrors_ += text;
    });

    // IR dump transform — intercept the IR right before code generation.
    // Active only when OPENRENDER_DUMP_JIT_IR is set. Used to verify no
    // optimization pass silently eliminates op_clampf calls.
    if (getenv("OPENRENDER_DUMP_JIT_IR")) {
        jit->getIRTransformLayer().setTransform(
            [](llvm::orc::ThreadSafeModule TSM,
               const llvm::orc::MaterializationResponsibility &) {
                TSM.withModuleDo([](llvm::Module &M) {
                    fprintf(stderr, "[JIT-IR-DUMP] module: %s\n",
                            M.getName().str().c_str());
                    M.print(llvm::errs(), nullptr);
                });
                return TSM;
            });
    }

    // Expose process-level symbols (op_*, etc.) to JIT-compiled shaders.
    // This allows the JIT to resolve calls to runtime functions that are
    // already loaded in the orender process (from libshader_shading / ri.dylib).
    char globalPrefix = jit->getDataLayout().getGlobalPrefix();
    auto dlsgOrErr = llvm::orc::DynamicLibrarySearchGenerator::GetForCurrentProcess(globalPrefix);
    if (!dlsgOrErr) {
        log_error("Failed to create DynamicLibrarySearchGenerator: {}",
                  llvm::toString(dlsgOrErr.takeError()));
    }
    else {
        jit->getMainJITDylib().addGenerator(std::move(*dlsgOrErr));
    }
}

CLLVMJitEngine::~CLLVMJitEngine() {}

CLLVMJitEngine &CLLVMJitEngine::getInstance() {
    static CLLVMJitEngine instance;
    return instance;
}

// =========================================================================
// CLLVMJitEngine::getCachedMetadata
// =========================================================================
bool CLLVMJitEngine::getCachedMetadata(const std::string &shaderName, SLOShaderInfo &info) const {
    std::lock_guard<std::mutex> lock(compileMutex_); // spec 052, E5: another thread may be inserting into the cache
    auto it = metaCache_.find(shaderName);
    if (it == metaCache_.end())
        return false;
    info = it->second;
    return true;
}

// =========================================================================
// CLLVMJitEngine::compileShader
// =========================================================================
// Spec 044: the language marker of a module (the named metadata openrender.shader.format) and what a reader does with it. A module whose format predates the node
// is refused, and so is a language level this renderer does not run. Returns true when the module may be loaded; `refusal` holds the text otherwise.
static bool sloMarkerAccepted(const llvm::Module &module, const SFormatVersion &format, std::string &refusal) {
    const llvm::NamedMDNode *node = module.getNamedMetadata(SLO_FORMAT_MARKER_KEY);
    if (node == nullptr || node->getNumOperands() == 0)
        return true;
    char text[320];
    if (format.minor < SLO_FORMAT_MINOR_LAYER1) {
        sloFormatNodeTooOldText(text, sizeof(text), format.major, format.minor, format.patch);
        refusal = text;
        return false;
    }
    std::string level;
    const llvm::MDNode *entry = node->getOperand(0);
    if (entry->getNumOperands() >= 1)
        if (const auto *s = llvm::dyn_cast<llvm::MDString>(entry->getOperand(0)))
            level = s->getString().str();
    if (level != "1.0" && level != "2.0") {
        sloFormatMarkerText(text, sizeof(text), level.c_str());
        refusal = text;
        return false;
    }
    return true;
}

TShaderJitEntry CLLVMJitEngine::compileShader(const std::string &filename,
                                              const std::string &shaderName) {
    if (!jit)
        return nullptr;

    std::lock_guard<std::mutex> lock(compileMutex_);

    // Return cached entry point if already compiled.
    auto cached = cache_.find(shaderName);
    if (cached != cache_.end())
        return cached->second;

    // Load the bitcode from the .slo file.
    auto bufferOrErr = llvm::MemoryBuffer::getFile(filename);
    if (!bufferOrErr) {
        log_error("Failed to open shader file '{}': {}", filename,
                  bufferOrErr.getError().message());
        return nullptr;
    }

    auto ctx = std::make_unique<llvm::LLVMContext>();
    auto moduleOrErr = llvm::parseBitcodeFile(bufferOrErr.get()->getMemBufferRef(), *ctx);
    if (!moduleOrErr) {
        log_error("Failed to parse bitcode in '{}': {}", filename,
                  llvm::toString(moduleOrErr.takeError()));
        return nullptr;
    }

    auto &module = *moduleOrErr;

    // Check the format before anything is added or linked: a module of another
    // major, or newer than this loader, may call entries that do not exist or mean
    // something else. A module without a record predates the versioning: 1.0.0.
    {
        SFormatVersion format{1, 0, 0};
        const bool recorded = readFormat(*module, format);
        if (formatVersionVerdict(format.major, format.minor, SLO_FORMAT_MAJOR, SLO_FORMAT_MINOR) == EFormatVerdict::Unreadable) {
            error(CODE_BADFILE,
                  "Cannot load JIT shader \"%s\" (%s): its .slo format is %d.%d.%d%s, this renderer reads %d.%d.%d "
                  "(same major; a newer minor loads with a warning). Recompile it with `oshader --jit`.\n",
                  shaderName.c_str(), filename.c_str(), format.major, format.minor, format.patch,
                  recorded ? "" : " (it has no readable format record, which counts as 1.0.0)", SLO_FORMAT_MAJOR,
                  SLO_FORMAT_MINOR, SLO_FORMAT_PATCH);
            return nullptr;
        }
        if (formatVersionVerdict(format.major, format.minor, SLO_FORMAT_MAJOR, SLO_FORMAT_MINOR) == EFormatVerdict::NewerMinor) {
            char text[320];
            sloFormatNewerMinorText(text, sizeof(text), format.major, format.minor, format.patch);
            warning(CODE_BADFILE, "JIT shader \"%s\" (%s): %s\n", shaderName.c_str(), filename.c_str(), text);
        }
        std::string refusal;
        if (!sloMarkerAccepted(*module, format, refusal)) {
            error(CODE_BADFILE, "Cannot load JIT shader \"%s\" (%s): %s. Recompile it with `oshader --jit`.\n", shaderName.c_str(), filename.c_str(),
                  refusal.c_str());
            return nullptr;
        }
    }

    // Extract named metadata before transferring ownership to the JIT.
    SLOShaderInfo meta;
    bool hasInit = false;
    if (extractMetadataFromModule(*module, meta)) {
        metaCache_[shaderName] = std::move(meta);
        // Check for non-trivial init section.
        const llvm::NamedMDNode *initMD = module->getNamedMetadata("openrender.shader.hasinit");
        hasInit = (initMD && initMD->getNumOperands() > 0);
    }

    // The DSO operands the module calls (spec 038): the slot list, in slot order.
    std::vector<std::pair<std::string, std::string>> shadeops;
    if (const llvm::NamedMDNode *slots = module->getNamedMetadata("openrender.shader.shadeops")) {
        for (unsigned i = 0; i < slots->getNumOperands(); ++i) {
            const llvm::MDNode *entry = slots->getOperand(i);
            const auto *name = entry->getNumOperands() >= 2 ? llvm::dyn_cast<llvm::MDString>(entry->getOperand(0)) : nullptr;
            const auto *proto = entry->getNumOperands() >= 2 ? llvm::dyn_cast<llvm::MDString>(entry->getOperand(1)) : nullptr;
            if (name == nullptr || proto == nullptr) {
                error(CODE_BADFILE, "Cannot load JIT shader \"%s\" (%s): its DSO operand list is malformed. Recompile it with `oshader --jit`.\n",
                      shaderName.c_str(), filename.c_str());
                return nullptr;
            }
            shadeops.emplace_back(name->getString().str(), proto->getString().str());
        }
    }

    {
        std::lock_guard<std::mutex> errLock(sessionErrorMutex_);
        sessionErrors_.clear();
    }

    // Add the module to the JIT (transfers ownership).
    if (auto err = jit->addIRModule(
            llvm::orc::ThreadSafeModule(std::move(module), std::move(ctx)))) {
        const std::string text = llvm::toString(std::move(err));
        log_error("Failed to add IR module to JIT: {}", text);
        error(CODE_BADFILE, "Cannot load JIT shader \"%s\" (%s): %s\n", shaderName.c_str(), filename.c_str(), text.c_str());
        return nullptr;
    }

    // Look up the main entry point.
    auto symOrErr = jit->lookup(shaderName);
    if (!symOrErr) {
        std::string text = llvm::toString(symOrErr.takeError());
        {
            std::lock_guard<std::mutex> errLock(sessionErrorMutex_);
            if (!sessionErrors_.empty())
                text += " (" + sessionErrors_ + ")";
        }
        log_error("Failed to find shader entry '{}' in JIT: {}", shaderName, text);
        // Binding fails when the module calls a runtime entry that no longer exists
        // (an older ABI), so say what to do about it, in the diagnostic sink the
        // .rslo loader reports through.
        error(CODE_BADFILE,
              "Cannot bind JIT shader \"%s\" (%s): the .slo is stale or incompatible with this renderer and must be recompiled with `oshader --jit`. %s\n",
              shaderName.c_str(), filename.c_str(), text.c_str());
        return nullptr;
    }

    TShaderJitEntry entry = reinterpret_cast<TShaderJitEntry>(symOrErr->getValue());

    // The module's slot array, written by bindShadeops() once the loader has resolved the operands.
    if (!shadeops.empty()) {
        auto arrayOrErr = jit->lookup(shaderName + ".shadeops");
        if (!arrayOrErr) {
            const std::string text = llvm::toString(arrayOrErr.takeError());
            error(CODE_BADFILE, "Cannot bind JIT shader \"%s\" (%s): its DSO slot array is missing (%s). Recompile it with `oshader --jit`.\n",
                  shaderName.c_str(), filename.c_str(), text.c_str());
            return nullptr;
        }
        shadeopSlots_[shaderName] = std::move(shadeops);
        shadeopArrays_[shaderName] = reinterpret_cast<void **>(arrayOrErr->getValue());
    }

    cache_[shaderName] = entry;

    // Cache init entry if present.
    if (hasInit) {
        const std::string initName = shaderName + "_init";
        auto initOrErr = jit->lookup(initName);
        if (initOrErr) {
            initCache_[shaderName] =
                reinterpret_cast<TShaderJitEntry>(initOrErr->getValue());
        }
        else {
            llvm::consumeError(initOrErr.takeError());
        }
    }

    return entry;
}

// =========================================================================
// CLLVMJitEngine::bindShadeops
// =========================================================================
int CLLVMJitEngine::bindShadeops(const std::string &shaderName,
                                 const std::function<void *(const std::string &, const std::string &)> &resolve,
                                 std::string *failedName, std::string *failedPrototype) {
    std::lock_guard<std::mutex> lock(compileMutex_);
    auto slots = shadeopSlots_.find(shaderName);
    if (slots == shadeopSlots_.end())
        return -1;
    void **array = shadeopArrays_[shaderName];
    for (size_t k = 0; k < slots->second.size(); ++k) {
        void *entry = resolve(slots->second[k].first, slots->second[k].second);
        if (entry == nullptr) {
            if (failedName)
                *failedName = slots->second[k].first;
            if (failedPrototype)
                *failedPrototype = slots->second[k].second;
            return static_cast<int>(k);
        }
        array[k] = entry;
    }
    return -1;
}

// =========================================================================
// CLLVMJitEngine::lookupInitEntry
// =========================================================================
TShaderJitEntry CLLVMJitEngine::lookupInitEntry(const std::string &shaderName) {
    std::lock_guard<std::mutex> lock(compileMutex_); // spec 052, E5: another thread may be inserting into the cache
    auto it = initCache_.find(shaderName);
    return (it != initCache_.end()) ? it->second : nullptr;
}

// =========================================================================
// CLLVMJitEngine::compileShaderFromBuffer (spec 052, E4)
// =========================================================================
CSloModule *CLLVMJitEngine::compileShaderFromBuffer(const std::string &logicalName, const void *bytes, size_t length) {
    if (!jit) {
        error(CODE_BADFILE, "Cannot load JIT shader \"%s\": the JIT is not available\n", logicalName.c_str());
        return nullptr;
    }
    if (bytes == nullptr || length == 0) {
        error(CODE_BADFILE, "Cannot load JIT shader \"%s\": no bytes\n", logicalName.c_str());
        return nullptr;
    }

    std::lock_guard<std::mutex> lock(compileMutex_);

    // Parse the bitcode once, from the caller's bytes (not copied, not written)
    std::unique_ptr<llvm::MemoryBuffer> buffer =
        llvm::MemoryBuffer::getMemBuffer(llvm::StringRef(static_cast<const char *>(bytes), length), logicalName, /*RequiresNullTerminator=*/false);
    auto ctx = std::make_unique<llvm::LLVMContext>();
    auto moduleOrErr = llvm::parseBitcodeFile(buffer->getMemBufferRef(), *ctx);
    if (!moduleOrErr) {
        error(CODE_BADFILE, "Cannot load JIT shader \"%s\": the bytes are not LLVM bitcode (%s)\n", logicalName.c_str(),
              llvm::toString(moduleOrErr.takeError()).c_str());
        return nullptr;
    }
    auto &module = *moduleOrErr;

    // The format record, as compileShader() checks it
    {
        SFormatVersion format{1, 0, 0};
        const bool recorded = readFormat(*module, format);
        if (formatVersionVerdict(format.major, format.minor, SLO_FORMAT_MAJOR, SLO_FORMAT_MINOR) == EFormatVerdict::Unreadable) {
            error(CODE_BADFILE,
                  "Cannot load JIT shader \"%s\" (from memory): its .slo format is %d.%d.%d%s, this library reads %d.%d.%d "
                  "(same major; a newer minor loads with a warning). Recompile it with `oshader --jit`.\n",
                  logicalName.c_str(), format.major, format.minor, format.patch,
                  recorded ? "" : " (it has no readable format record, which counts as 1.0.0)", SLO_FORMAT_MAJOR, SLO_FORMAT_MINOR,
                  SLO_FORMAT_PATCH);
            return nullptr;
        }
        if (formatVersionVerdict(format.major, format.minor, SLO_FORMAT_MAJOR, SLO_FORMAT_MINOR) == EFormatVerdict::NewerMinor) {
            char text[320];
            sloFormatNewerMinorText(text, sizeof(text), format.major, format.minor, format.patch);
            warning(CODE_BADFILE, "JIT shader \"%s\" (from memory): %s\n", logicalName.c_str(), text);
        }
        std::string refusal;
        if (!sloMarkerAccepted(*module, format, refusal)) {
            error(CODE_BADFILE, "Cannot load JIT shader \"%s\" (from memory): %s. Recompile it with `oshader --jit`.\n", logicalName.c_str(), refusal.c_str());
            return nullptr;
        }
    }

    std::unique_ptr<CSloModule> out(new CSloModule);
    out->logicalName = logicalName;

    // The named metadata, before the module goes to the JIT
    bool hasInit = false;
    if (extractMetadataFromModule(*module, out->info)) {
        const llvm::NamedMDNode *initMD = module->getNamedMetadata("openrender.shader.hasinit");
        hasInit = (initMD && initMD->getNumOperands() > 0);
    }
    if (const llvm::NamedMDNode *slots = module->getNamedMetadata("openrender.shader.shadeops")) {
        for (unsigned i = 0; i < slots->getNumOperands(); ++i) {
            const llvm::MDNode *entry = slots->getOperand(i);
            const auto *name = entry->getNumOperands() >= 2 ? llvm::dyn_cast<llvm::MDString>(entry->getOperand(0)) : nullptr;
            const auto *proto = entry->getNumOperands() >= 2 ? llvm::dyn_cast<llvm::MDString>(entry->getOperand(1)) : nullptr;
            if (name == nullptr || proto == nullptr) {
                error(CODE_BADFILE, "Cannot load JIT shader \"%s\" (from memory): its DSO operand list is malformed. Recompile it with `oshader --jit`.\n",
                      logicalName.c_str());
                return nullptr;
            }
            out->shadeopSlots.emplace_back(name->getString().str(), proto->getString().str());
        }
    }

    {
        std::lock_guard<std::mutex> errLock(sessionErrorMutex_);
        sessionErrors_.clear();
    }

    // A dylib of its own, with the runtime's symbols visible in it
    auto dylibOrErr = jit->createJITDylib("slo-buffer:" + logicalName + ":" + std::to_string(++moduleSerial_));
    if (!dylibOrErr) {
        error(CODE_BADFILE, "Cannot load JIT shader \"%s\" (from memory): %s\n", logicalName.c_str(), llvm::toString(dylibOrErr.takeError()).c_str());
        return nullptr;
    }
    llvm::orc::JITDylib &dylib = *dylibOrErr;
    out->dylib = &dylib;

    // Whatever fails from here removes the dylib again
    auto fail = [&](const std::string &text) -> CSloModule * {
        error(CODE_BADFILE, "Cannot load JIT shader \"%s\" (from memory): %s\n", logicalName.c_str(), text.c_str());
        if (llvm::Error err = jit->getExecutionSession().removeJITDylib(dylib))
            llvm::consumeError(std::move(err));
        return nullptr;
    };

    auto generatorOrErr = llvm::orc::DynamicLibrarySearchGenerator::GetForCurrentProcess(jit->getDataLayout().getGlobalPrefix());
    if (!generatorOrErr)
        return fail(llvm::toString(generatorOrErr.takeError()));
    dylib.addGenerator(std::move(*generatorOrErr));

    if (auto err = jit->addIRModule(dylib, llvm::orc::ThreadSafeModule(std::move(module), std::move(ctx))))
        return fail(llvm::toString(std::move(err)));

    // The main entry
    auto symOrErr = jit->lookup(dylib, logicalName);
    if (!symOrErr) {
        std::string text = llvm::toString(symOrErr.takeError());
        {
            std::lock_guard<std::mutex> errLock(sessionErrorMutex_);
            if (!sessionErrors_.empty())
                text += " (" + sessionErrors_ + ")";
        }
        // Binding fails when the module calls a runtime entry that no longer exists (an older ABI)
        return fail("the .slo is stale or incompatible with this library and must be recompiled with `oshader --jit`. " + text);
    }
    out->entry = reinterpret_cast<TShaderJitEntry>(symOrErr->getValue());

    // The slot array of the DSO operands
    if (!out->shadeopSlots.empty()) {
        auto arrayOrErr = jit->lookup(dylib, logicalName + ".shadeops");
        if (!arrayOrErr)
            return fail("its DSO slot array is missing (" + llvm::toString(arrayOrErr.takeError()) + "). Recompile it with `oshader --jit`.");
        out->shadeopArray = reinterpret_cast<void **>(arrayOrErr->getValue());
    }

    // The init section
    if (hasInit) {
        auto initOrErr = jit->lookup(dylib, logicalName + "_init");
        if (initOrErr)
            out->initEntry = reinterpret_cast<TShaderJitEntry>(initOrErr->getValue());
        else
            llvm::consumeError(initOrErr.takeError());
    }

    ++liveModules_;
    return out.release();
}

// =========================================================================
// CLLVMJitEngine::bindShadeops (a buffer module)
// =========================================================================
int CLLVMJitEngine::bindShadeops(CSloModule &module,
                                 const std::function<void *(const std::string &, const std::string &)> &resolve,
                                 std::string *failedName, std::string *failedPrototype) {
    std::lock_guard<std::mutex> lock(compileMutex_);
    if (module.shadeopSlots.empty() || module.shadeopArray == nullptr)
        return -1;
    for (size_t k = 0; k < module.shadeopSlots.size(); ++k) {
        void *entry = resolve(module.shadeopSlots[k].first, module.shadeopSlots[k].second);
        if (entry == nullptr) {
            if (failedName)
                *failedName = module.shadeopSlots[k].first;
            if (failedPrototype)
                *failedPrototype = module.shadeopSlots[k].second;
            return static_cast<int>(k);
        }
        module.shadeopArray[k] = entry;
    }
    return -1;
}

// =========================================================================
// CLLVMJitEngine::releaseModule / liveModuleCount
// =========================================================================
void CLLVMJitEngine::releaseModule(CSloModule *module) {
    if (module == nullptr)
        return;
    std::lock_guard<std::mutex> lock(compileMutex_);
    if (module->dylib != nullptr && jit) {
        if (llvm::Error err = jit->getExecutionSession().removeJITDylib(*module->dylib))
            error(CODE_BADFILE, "Cannot release JIT shader \"%s\": %s\n", module->logicalName.c_str(), llvm::toString(std::move(err)).c_str());
    }
    if (liveModules_ > 0)
        --liveModules_;
    delete module;
}

size_t CLLVMJitEngine::liveModuleCount() const {
    std::lock_guard<std::mutex> lock(compileMutex_);
    return liveModules_;
}
