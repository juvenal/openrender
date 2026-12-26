/**
 * Project: openRender
 *
 * File: api/compile.cpp
 *
 * Description:
 *   orRslcCompile and orRslcDetectLanguage (spec 043, FR-010 to FR-013, FR-019, FR-032): preprocess, parse, emit, and answer with
 *   a status and a result that holds everything; nothing is printed, nothing ends the process, an exception never leaves.
 *
 *   Phase 3: path or memory input, memory or path output. The preprocessed text goes through a memory stream (open_memstream, read back
 *   with fmemopen), the object is built in memory whatever the output kind, and a path output is written atomically at the end
 *   (a temporary in the target's directory, renamed), so a failed compile leaves no file. The front end runs under one internal lock
 *   (api/compileLock.h); the library reads no environment variable and has no built-in include directory. Language detection is Phase 5.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <new>
#include <string>
#include <vector>

#include "api/compileLock.h"
#include "api/detect.h"
#include "api/diagnostics.h"
#include "api/frontObserver.h"
#include "api/internal.h"
#include "api/memoryStreams.h"
#include "common/diagnostics.h"
#include "ir.h"
#include "preproc/ppreport.h"
#include "rslo.h"

// The front-end observer's slot (api/frontObserver.h): one definition, null in production
rslcapi::IFrontObserver *&rslcapi::frontObserverSlot() {
    static thread_local rslcapi::IFrontObserver *slot = nullptr;
    return slot;
}

namespace {

    using rslcapi::SDiagRecord;

    // The preprocessor's report hook: every message it raises becomes a record of the compile in progress. It is called from C frames that run
    // no cleanup, so nothing may leave it (not a std::bad_alloc either): a failure is noted and the compile ends as out of memory afterwards.
    struct SHookState {
            rslcapi::IDiagSink *sink = nullptr;
            bool failed = false;
            size_t delivered = 0;
    };

    void preprocessorHook(void *user, int kind, const char *file, unsigned line, const char *message, const char *text) {
        SHookState *state = static_cast<SHookState *>(user);
        try {
            state->sink->report(rslcapi::preprocessorRecord(kind, file, line, message, text));
            ++state->delivered;
        }
        catch (...) {
            state->failed = true;
        }
    }

    OrRslcShaderType shaderTypeOf(int slc) {
        switch (slc) {
            case SLC_SURFACE:
                return OR_RSLC_SHADER_SURFACE;
            case SLC_LIGHT:
                return OR_RSLC_SHADER_LIGHT;
            case SLC_DISPLACEMENT:
                return OR_RSLC_SHADER_DISPLACEMENT;
            case SLC_VOLUME:
                return OR_RSLC_SHADER_VOLUME;
            case SLC_TRANSFORMATION:
                return OR_RSLC_SHADER_TRANSFORMATION;
            case SLC_IMAGER:
                return OR_RSLC_SHADER_IMAGER;
            case SLC_GENERIC:
                return OR_RSLC_SHADER_GENERIC;
            default:
                return OR_RSLC_SHADER_NONE;
        }
    }

    // Owns what a compile allocates outside the CScriptContext and releases it on every path out, an exception included.
    struct SCompileScope {
            rslcapi::CMemoryWriter preprocessed;
            rslcapi::CMemoryReader parserInput;
            TSearchpath *dsoPath = nullptr;
            CDiagnosticSink *previousThreadSink = nullptr;
            bool installedThreadSink = false;
            bool hookInstalled = false;

            ~SCompileScope() {
                if (hookInstalled)
                    ppSetReportHook(nullptr, nullptr);
                if (installedThreadSink)
                    installThreadDiagnosticSink(previousThreadSink);
                while (dsoPath != nullptr) {
                    TSearchpath *next = dsoPath->next;
                    free(dsoPath->directory);
                    delete dsoPath;
                    dsoPath = next;
                }
            }
    };

    // A result that carries only a refusal (BAD_ARGUMENT and the like): one usage record, delivered to the session's callback.
    OrStatus refuse(OrRslcSession *session, OrRslcResult **out, OrStatus status, OrRslcCategory category, const std::string &message) {
        if (out == nullptr)
            return status;
        try {
            std::unique_ptr<OrRslcResult> r(new OrRslcResult());
            r->status = status;
            r->errors = 1;
            r->diagnostics.push_back(rslcapi::apiRecord(OR_RSLC_SEVERITY_ERROR, category, message));
            if (session != nullptr && session->callback != nullptr) {
                rslcapi::CCollector sink(session->callback, session->callbackUser, 1);
                sink.report(r->diagnostics.back());
            }
            *out = r.release();
        }
        catch (...) {
            *out = nullptr;
        }
        return status;
    }

// The one pipeline behind orRslcCompile and orRslcDetectLanguage: detectOnly stops after the preprocessor and the language detection, makes no
// object, and answers the detected level through levelOut.
OrStatus runPipeline(OrRslcSession *session, const OrRslcOptions *optionsIn, const OrRslcInput *inputIn, const OrRslcOutput *outputIn, OrRslcResult **out, bool detectOnly, OrRslcLanguage *levelOut) {
    const std::string entry = detectOnly ? "orRslcDetectLanguage" : "orRslcCompile";
    if (out == nullptr)
        return OR_STATUS_BAD_ARGUMENT;
    *out = nullptr;
    if (session == nullptr)
        return refuse(nullptr, out, OR_STATUS_BAD_ARGUMENT, OR_RSLC_CATEGORY_USAGE, entry + ": the session is NULL");
    if (rslcapi::insideLibraryCall() || (session->active != nullptr && session->active->inCallback()))
        return refuse(nullptr, out, OR_STATUS_BAD_ARGUMENT, OR_RSLC_CATEGORY_USAGE, entry + " was called from the diagnostic callback");
    rslcapi::CCallScope callScope;
    try {
        rslcapi::SOptions options;
        std::string message;
        if (optionsIn == nullptr)
            options = session->defaults;
        else if (rslcapi::copyOptions(optionsIn, options, message) != OR_STATUS_OK)
            return refuse(session, out, OR_STATUS_BAD_ARGUMENT, OR_RSLC_CATEGORY_USAGE, message);

        if (inputIn == nullptr || inputIn->structSize == 0)
            return refuse(session, out, OR_STATUS_BAD_ARGUMENT, OR_RSLC_CATEGORY_USAGE, entry + ": the input is NULL or its structSize is 0");
        OrRslcInput input{};
        std::memcpy(&input, inputIn, inputIn->structSize < sizeof(input) ? inputIn->structSize : sizeof(input));
        OrRslcOutput output{};
        const bool pathOutput = outputIn != nullptr;
        if (pathOutput) {
            if (outputIn->structSize == 0)
                return refuse(session, out, OR_STATUS_BAD_ARGUMENT, OR_RSLC_CATEGORY_USAGE, entry + ": the output's structSize is 0");
            std::memcpy(&output, outputIn, outputIn->structSize < sizeof(output) ? outputIn->structSize : sizeof(output));
        }
        if (input.kind != OR_RSLC_INPUT_PATH && input.kind != OR_RSLC_INPUT_MEMORY)
            return refuse(session, out, OR_STATUS_BAD_ARGUMENT, OR_RSLC_CATEGORY_USAGE, entry + ": the input kind is not known");
        if (input.kind == OR_RSLC_INPUT_PATH && (input.path == nullptr || input.path[0] == '\0'))
            return refuse(session, out, OR_STATUS_BAD_ARGUMENT, OR_RSLC_CATEGORY_USAGE, entry + ": a path input needs a path");
        if (input.kind == OR_RSLC_INPUT_MEMORY && input.data == nullptr && input.size != 0)
            return refuse(session, out, OR_STATUS_BAD_ARGUMENT, OR_RSLC_CATEGORY_USAGE, entry + ": a memory input has a size but no data");
        if (pathOutput && output.kind != OR_RSLC_OUTPUT_MEMORY && output.kind != OR_RSLC_OUTPUT_PATH)
            return refuse(session, out, OR_STATUS_BAD_ARGUMENT, OR_RSLC_CATEGORY_USAGE, entry + ": the output kind is not known");
        const bool toPath = pathOutput && output.kind == OR_RSLC_OUTPUT_PATH;
        if (toPath && (output.path == nullptr || output.path[0] == '\0'))
            return refuse(session, out, OR_STATUS_BAD_ARGUMENT, OR_RSLC_CATEGORY_USAGE, entry + ": a path output needs a path");

        std::unique_ptr<OrRslcResult> result(new OrRslcResult());
        rslcapi::CCollector collector(session->callback, session->callbackUser, options.maxStoredDiagnostics);
        struct SActive {
                OrRslcSession *s;
                SActive(OrRslcSession *s_, rslcapi::CCollector *c) : s(s_) { s->active = c; }
                ~SActive() { s->active = nullptr; }
        } active(session, &collector);

        auto finish = [&](OrStatus status) -> OrStatus {
            result->status = status;
            result->diagnostics = collector.stored();
            result->dropped = collector.dropped();
            *out = result.release();
            return status;
        };
        auto say = [&](OrRslcSeverity severity, OrRslcCategory category, const std::string &text) {
            collector.report(rslcapi::apiRecord(severity, category, text));
            if (severity == OR_RSLC_SEVERITY_ERROR)
                ++result->errors;
        };

        // what this library can produce, and what this phase supports
        const OrRslcFormat format = options.format == OR_RSLC_FORMAT_NONE ? OR_RSLC_FORMAT_RSLO : options.format;
        if (!detectOnly && format != OR_RSLC_FORMAT_RSLO && format != OR_RSLC_FORMAT_SLO) {
            say(OR_RSLC_SEVERITY_ERROR, OR_RSLC_CATEGORY_USAGE, "the output format " + std::to_string((int)format) + " is not one this library produces");
            return finish(OR_STATUS_UNSUPPORTED);
        }
        if (!detectOnly && format == OR_RSLC_FORMAT_SLO && !rslcapi::sloAvailable()) {
            say(OR_RSLC_SEVERITY_ERROR, OR_RSLC_CATEGORY_USAGE, "the output format .slo (LLVM bitcode) needs a library built with LLVM; this one has none");
            return finish(OR_STATUS_UNSUPPORTED);
        }
        SCompileScope scope;
        CDiagnosticSink *previous = nullptr;
        rslcapi::CCommonCapture capture(collector);
        previous = installThreadDiagnosticSink(&capture);
        scope.previousThreadSink = previous;
        scope.installedThreadSink = true;

        const bool memoryInput = input.kind == OR_RSLC_INPUT_MEMORY;
        const std::string sourceLogical = memoryInput ? (input.name != nullptr && input.name[0] != '\0' ? input.name : "<memory>") : std::string(input.path);

        // the front end: preprocess, parse, build the IR, emit the .rslo (or retain the IR for the .slo); one compile at a time
        std::string objectBytes;
        bool compiled = false;
        std::unique_ptr<CScriptContext> contextHolder;
        std::unique_ptr<IRModule> retainedModule;
        std::string compiledName;
        bool dumpIR = false;
        int compileErrors = 0, compileWarnings = 0, shaderTypeSlc = 0, finalLine = 0;
        static_assert((int)OR_RSLC_LANGUAGE_RSL1 == SLC_LEVEL_RSL1 && (int)OR_RSLC_LANGUAGE_RSL2 == SLC_LEVEL_RSL2, "the context's levels are the API's");
        OrRslcLanguage level = OR_RSLC_LANGUAGE_RSL1;
        rslcapi::SShaderFacts facts;
        std::string finalSource;
        {
            rslcapi::CFrontEndLock lock;
            // The context's source name belongs to the scanner (a #line directive frees it and makes another) and its shadeop list to the scope: this
            // guard, which runs on every path out, frees the first and lets go of the second, then destroys the context, all under the lock.
            struct SContextOwner {
                    std::unique_ptr<CScriptContext> &holder;
                    ~SContextOwner() {
                        if (holder) {
                            free(holder->sourceFile);
                            holder->sourceFile = nullptr;
                            holder->dsoPath = nullptr;
                            holder.reset();
                        }
                    }
            } contextOwner{contextHolder};

            FILE *preprocessedStream = scope.preprocessed.open();
            if (preprocessedStream == nullptr)
                throw std::bad_alloc();
            // no built-in include directory and no environment variable (FR-013): the search path is exactly the caller's list
            std::vector<std::string> arguments = {"oshader-library", "-c", "6", "-d", "OPENRENDER"};
            for (const std::string &d : options.defines) {
                arguments.push_back("-d");
                arguments.push_back(d);
            }
            for (const std::string &d : options.includeDirs) {
                arguments.push_back("-i");
                arguments.push_back(d);
            }
            arguments.push_back("-v"); // verbose off: the preprocessor starts verbose
            std::vector<char *> argv;
            for (std::string &a : arguments)
                argv.push_back(a.data()); // the preprocessor edits a "-d SYMBOL=VALUE" in place
            std::string name = sourceLogical;
            int preprocessorErrors = 0, preprocessorWarnings = 0;
            SHookState hookState;
            hookState.sink = &collector;
            ppSetReportHook(&preprocessorHook, &hookState);
            scope.hookInstalled = true;
            const int preprocessStatus = memoryInput ? ppRunMemory(name.data(), static_cast<const char *>(input.data), input.size, preprocessedStream, (int)argv.size(), argv.data(), &preprocessorErrors, &preprocessorWarnings)
                                                     : ppRun(name.data(), preprocessedStream, (int)argv.size(), argv.data(), &preprocessorErrors, &preprocessorWarnings);
            ppSetReportHook(nullptr, nullptr);
            scope.hookInstalled = false;
            if (hookState.failed)
                throw std::bad_alloc();
            result->preprocessErrors = (uint32_t)preprocessorErrors;
            result->errors += (uint32_t)preprocessorErrors;
            result->warnings += (uint32_t)preprocessorWarnings;
            if (preprocessStatus != 0) {
                ++result->errors; // the fatal error itself
                result->aborted = OR_RSLC_ABORT_PREPROCESS;
                if (hookState.delivered == 0) // a fatal that could not even format its message (out of memory)
                    say(OR_RSLC_SEVERITY_ERROR, OR_RSLC_CATEGORY_PREPROCESS, "the preprocessor stopped before it could report why");
                return finish(OR_STATUS_ERROR);
            }
            if (!scope.preprocessed.close())
                throw std::bad_alloc();
            FILE *parserStream = scope.parserInput.open(scope.preprocessed.data(), scope.preprocessed.size());
            if (parserStream == nullptr)
                throw std::bad_alloc();

            // the language level (R16): detection on the preprocessed text; a forced RSL 1 skips it (a layer-1 construct is then an ordinary parse error)
            rslcapi::SRsl2Detection detection;
            bool constructFound = false;
            OrRslcLanguage detected = OR_RSLC_LANGUAGE_RSL1;
            if (options.language != OR_RSLC_LANGUAGE_RSL1 && rslcapi::detectRsl2(scope.preprocessed.data(), scope.preprocessed.size(), sourceLogical, detection))
                constructFound = true;
            if (options.language == OR_RSLC_LANGUAGE_AUTO && constructFound)
                detected = OR_RSLC_LANGUAGE_RSL2;
            level = rslcapi::selectLevel(options.language, detected);
            result->language = level;
            if (levelOut != nullptr)
                *levelOut = level;
            if (detectOnly) {
                if (constructFound) { // one info record names the first construct and its line
                    const rslcapi::SRsl2Construct &construct = detection.constructs.front();
                    rslcapi::SDiagRecord record;
                    record.severity = OR_RSLC_SEVERITY_INFO;
                    record.category = OR_RSLC_CATEGORY_LANGUAGE;
                    record.sourceName = construct.file;
                    record.line = construct.line;
                    record.message = "RSL 2.0 construct: " + construct.phrase;
                    record.text = construct.file + "(" + std::to_string(construct.line) + ") Info: " + record.message;
                    collector.report(record);
                }
                return finish(OR_STATUS_OK);
            }
            if (level == OR_RSLC_LANGUAGE_RSL2 && preprocessorErrors == 0) {
                // the refusal (FR-021, contracts/diagnostics.md section 1): the construct this build does not compile, a class or a method of spec 045 before any
                // construct of spec 044 whatever the order in the source; a forced RSL 2.0 level over a source with none compiles. A preprocessor error comes
                // first: the source is then parsed below and the status is ERROR, as for any source with a preprocessor error
                const rslcapi::SRsl2Construct *refused = detection.firstUnsupported();
                if (refused != nullptr) {
                    rslcapi::SDiagRecord record;
                    record.severity = OR_RSLC_SEVERITY_ERROR;
                    record.category = OR_RSLC_CATEGORY_LANGUAGE;
                    record.sourceName = refused->file;
                    record.line = refused->line;
                    record.message = rslcapi::refusalMessage(*refused);
                    record.text = record.sourceName + "(" + std::to_string(record.line) + ") Error: " + record.message;
                    collector.report(record);
                    ++result->errors;
                    return finish(OR_STATUS_UNSUPPORTED);
                }
            }

            // parse and build the IR
            contextHolder.reset(new CScriptContext((options.flags & OR_RSLC_FLAG_RESOLUTION_INFO) != 0 ? 0 : COMPILER_SUPPRESS_DEFINITIONS));
            CScriptContext &ctx = *contextHolder;
            rslcapi::applyLevel(ctx, level);
            ctx.factsOut = &facts;
            ctx.diagSink = &collector;
            ctx.dumpIR = (options.flags & OR_RSLC_FLAG_DUMP_IR) != 0;
            ctx.suppressObject = preprocessorErrors > 0;
            ctx.emitJIT = format == OR_RSLC_FORMAT_SLO;
            ctx.sourceFile = strdup(sourceLogical.c_str());
            if (ctx.sourceFile == nullptr)
                throw std::bad_alloc();
            TSearchpath **tail = &scope.dsoPath;
            for (const std::string &d : options.shadeopDirs) {
                TSearchpath *node = new TSearchpath;
                node->directory = strdup(d.c_str());
                node->next = nullptr;
                *tail = node;
                tail = &node->next;
            }
            ctx.dsoPath = scope.dsoPath;

            rslcapi::CMemoryWriter rsloText;
            rslcapi::IFrontObserver *const observer = rslcapi::frontObserverSlot(); // null in production: a test seam (api/frontObserver.h)
            try {
                if (observer != nullptr)
                    observer->onContextReady(ctx);
                FILE *rsloStream = format == OR_RSLC_FORMAT_RSLO ? rsloText.open() : nullptr;
                if (format == OR_RSLC_FORMAT_RSLO && rsloStream == nullptr)
                    throw std::bad_alloc();
                compiled = ctx.compileToStream(parserStream, rsloStream) != 0;
            }
            catch (const CCompileAbort &) {
                result->aborted = OR_RSLC_ABORT_COMPILE;
                ++result->errors;
            }
            if (compiled && format == OR_RSLC_FORMAT_RSLO) {
                if (!rsloText.close())
                    throw std::bad_alloc();
                objectBytes.assign(rsloText.data(), rsloText.size());
            }
            if (observer != nullptr)
                observer->onCompiled(ctx);
            compileErrors = ctx.compileError;
            compileWarnings = ctx.compileWarning;
            shaderTypeSlc = ctx.shaderType;
            dumpIR = ctx.dumpIR;
            finalLine = ctx.lineNo;
            if (ctx.sourceFile != nullptr)
                finalSource = ctx.sourceFile;
            if (ctx.shaderName != nullptr)
                compiledName = ctx.shaderName;
            retainedModule = std::move(ctx.lastCompiledModule);
        } // contextOwner destroys the context here, still under the lock: its teardown touches the front end's state // the front end's lock is released: the bitcode and the file are built outside it

        result->errors += (uint32_t)compileErrors;
        result->warnings += (uint32_t)compileWarnings;
        result->shaderName = compiledName;
        result->shaderType = shaderTypeOf(shaderTypeSlc);

        if (result->aborted != OR_RSLC_ABORT_NONE || result->preprocessErrors > 0 || compileErrors > 0 || !compiled)
            return finish(OR_STATUS_ERROR);

        if (format == OR_RSLC_FORMAT_SLO && !(retainedModule && rslcapi::emitSlo(*retainedModule, compiledName, dumpIR, objectBytes, collector))) {
            say(OR_RSLC_SEVERITY_ERROR, OR_RSLC_CATEGORY_EMIT, "the .slo emitter could not produce the bitcode of shader \"" + result->shaderName + "\"");
            return finish(OR_STATUS_ERROR);
        }
        if (toPath) {
            std::string why;
            if (!rslcapi::writeFileAtomically(output.path, objectBytes.data(), objectBytes.size(), why)) {
                // today's text: the .rslo reports it as the compiler's own error at the end of the source, the .slo as the emitter's
                rslcapi::SDiagRecord record;
                record.severity = OR_RSLC_SEVERITY_ERROR;
                record.stream = OR_RSLC_STREAM_STDERR;
                if (format == OR_RSLC_FORMAT_RSLO) {
                    record.category = OR_RSLC_CATEGORY_EMIT;
                    record.sourceName = finalSource;
                    record.line = finalLine > 0 ? (uint32_t)finalLine : 0;
                    record.message = std::string("Failed to open \"") + output.path + "\"";
                    record.text = finalSource + "(" + std::to_string(finalLine) + ") Error: " + record.message;
                }
                else {
                    record.category = OR_RSLC_CATEGORY_EMIT;
                    record.message = std::string("llvmEmitter: cannot open '") + output.path + "': " + why;
                    record.text = record.message;
                }
                collector.report(record);
                ++result->errors;
                return finish(OR_STATUS_ERROR);
            }
        }
        else {
            result->object.assign(objectBytes.begin(), objectBytes.end());
        }
        // the metadata the reader will find in this object (R15)
        if (format == OR_RSLC_FORMAT_RSLO) {
            rslcapi::buildRsloMetadata(facts, result->metadata);
            result->hasMetadata = true;
        }
        else if (retainedModule && rslcapi::describeSlo(*retainedModule, compiledName, result->metadata)) {
            result->hasMetadata = true;
        }
        if (result->hasMetadata) {
            result->defaultStringViews.resize(result->metadata.parameters.size());
            for (size_t k = 0; k < result->metadata.parameters.size(); ++k)
                for (const std::string &text : result->metadata.parameters[k].defaultStrings)
                    result->defaultStringViews[k].push_back(text.c_str());
        }
        result->format = format;
        result->hasJitEntry = format == OR_RSLC_FORMAT_SLO ? 1 : 0;
        return finish(OR_STATUS_OK);
    }
    catch (const std::bad_alloc &) {
        return refuse(session, out, OR_STATUS_OUT_OF_MEMORY, OR_RSLC_CATEGORY_INTERNAL, "out of memory");
    }
    catch (...) {
        return refuse(session, out, OR_STATUS_ERROR, OR_RSLC_CATEGORY_INTERNAL, "an unexpected exception ended the compile");
    }
}

} // namespace

extern "C" {

OR_RSLC_API OrStatus orRslcCompile(OrRslcSession *session, const OrRslcOptions *optionsIn, const OrRslcInput *inputIn, const OrRslcOutput *outputIn, OrRslcResult **out) {
    return runPipeline(session, optionsIn, inputIn, outputIn, out, false, nullptr);
}

OR_RSLC_API OrStatus orRslcDetectLanguage(OrRslcSession *session, const OrRslcOptions *options, const OrRslcInput *input, OrRslcLanguage *level, OrRslcResult **out) {
    if (out == nullptr || level == nullptr)
        return OR_STATUS_BAD_ARGUMENT;
    *level = OR_RSLC_LANGUAGE_AUTO;
    return runPipeline(session, options, input, nullptr, out, true, level);
}

} // extern "C"
