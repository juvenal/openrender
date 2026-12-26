/**
 * Project: openRender
 *
 * File: oshader.cpp
 *
 * Description:
 *   This file implements the functionality for oshader.
 *
 * Authors:
 *   Okan Arikan <okan@cs.utexas.edu>
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 1999 - 2003, Okan Arikan <okan@cs.utexas.edu>
 *               2022 - 2025, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */

/**
 *  File: oshader.cpp
 *  Description: The main shader compiler source code
 */

#define LOGGING_IMPLEMENTATION
#include "logging.h"

#include "RSLCompile.h"
#include "common/global.h" // The glorious global header
#include "common/os.h"     // OS dependent stuff

// Standard includes
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>

#include <atomic>
#include <string>
#include <vector>

// Return codes (contracts/oshader-cli.md)
#define ERR_NONE 0       // No error
#define ERR_FILE 1       // Cannot load file, cannot create tempfile
#define ERR_PREPROCESS 2 // Error in preprocessing (a compile whose preprocessor reported an error: FR-032)
#define ERR_COMPILE 3    // Error in compilation

// The environment variables to be searched for the preprocessor and include files
#define SHADERS_INCLUDE "SHADERS_INCLUDE" // The default include path for the preprocessor

// The name of the executable
static const char *compilerName = "oshader";

// Program command line switches
static const char *argumentIncludeDirectory = "-I";
static const char *argumentDefine = "-D";
static const char *argumentOutput = "-o";
static const char *argumentSuppressWarnings = "-nw";
static const char *argumentSuppressErrors = "-ne";
static const char *argumentResolutionInfo = "-ri";
static const char *argumentHelp = "-h";
static const char *argumentPrintVersionInfo = "-v";
static const char *argumentQuietInfo = "-q";
static const char *argumentLogLevel = "-d";
static const char *argumentLegacyRSLObject = "--legacy-sdr";
static const char *argumentJIT = "--jit";
static const char *argumentLanguage = "-std=";
static const char *argumentDiagnostics = "--diagnostics=";

// True when the library can produce .slo (a build with LLVM): the capability query, not a compile-time flag (US6 scenario 3)
static bool jitAvailable() {
    OrRslcCapabilities capabilities{};
    capabilities.structSize = sizeof(capabilities);
    return orRslcCapabilities(&capabilities) == OR_STATUS_OK && (capabilities.formats & (1u << OR_RSLC_FORMAT_SLO)) != 0;
}

/**
 * Function: printVersion
 * Description: Print the version
 * Return Value: -
 * Comments:
 */
static void printVersion() {
    printf("oshader - A RenderMan Shading Language Compiler\n");
    printf("openRender - Open Rendering Tools %s (Adheres to the RenderMan Standard)\n", openrender_version_string());
    printf("   (c) Copyright 2025-2026 by Juvenal A. Silva Jr.  All rights reserved.\n\n");
    printf("       The RenderMan (R) Interface Procedures and RIB Protocol are:\n");
    printf("            Copyright 1988, 1989, Pixar. All rights reserved.\n");
    printf("            RenderMan (R) is a registered trademark of Pixar\n");
    // printf("openRender is free software. There is NO warranty; not even for\n");
    // printf("MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.\n");
}

/**
 * Function: printUsage
 * Description: Print the compiler usage
 * Return Value: -
 * Comments:
 */
static void printUsage() {
    printf("Usage: %s [options] filename.sl [filename.sl ...]\n", compilerName);
    printf("The filenames are wildcard-expanded\n\n");
    printf("  Options:\n");
    printf("      %s <path>           Additional include path for the preprocessor\n", argumentIncludeDirectory);
    printf("      %s <symbol>         Define <symbol> for the preprocessor\n", argumentDefine);
    printf("      %s <symbol>=<value> Define <symbol> to be <value>\n", argumentDefine);
    printf("      %s <filename>       Output to <filename> \n", argumentOutput);
    printf("      %s        Force .sdr output extension (legacy)\n", argumentLegacyRSLObject);
    if (jitAvailable())
        printf("      %s              Emit .slo (LLVM JIT bitcode) instead of .rslo\n", argumentJIT);
    printf("      %s<level>        Language level: auto (detect, the default), rsl1, or rsl2 (compile as RSL 2.0: structs and resizable arrays)\n", argumentLanguage);
    printf("      %sjson  Print each diagnostic as one JSON object on stderr\n", argumentDiagnostics);
    printf("      %s                 Suppress warnings\n", argumentSuppressWarnings);
    printf("      %s                 Suppress errors\n", argumentSuppressErrors);
    printf("      %s                  Quiet, suppress progress display\n", argumentQuietInfo);
    printf("      %s                 Display resolution information\n", argumentResolutionInfo);
    printf("      %s                  Display version information\n", argumentPrintVersionInfo);
    printf("      %s                  Display this help\n", argumentHelp);
    printf("      %s <level>          Set log verbosity: error|warn|info|debug (default: warn)\n\n", argumentLogLevel);
    printf("Environment variables:\n");
    printf("  SHADERS_INCLUDE    Additional include paths for the preprocessor\n");
}

/**
 * Function: append
 * Description: Append a file name
 * Return Value: -
 * Comments:
 */
static int append(const char *file, void *ud) {
    static_cast<std::vector<std::string> *>(ud)->push_back(file);

    return TRUE;
}

// ---- the diagnostics callback ---------------------------------------------------------------------------------------------------

namespace {

    struct SPrinter {
            bool suppressWarnings = false;
            bool suppressErrors = false;
            bool json = false;
            // the last error record that -ne kept off the screen: a compiler FATAL error is printed even under -ne (the old fatal() never
            // tested the flag), and it is the last record before the abort
            std::string lastSuppressedText;
            OrRslcStream lastSuppressedStream = OR_RSLC_STREAM_STDERR;
    };

    // The records the compiler's own error() and warning() made (and the failure to write the object, which the old compiler reported
    // the same way) are the ones -nw and -ne silence; the preprocessor's lines, the emitter's and the dumps are never silenced.
    bool compilerRecord(const OrRslcDiagnostic *d) {
        if (d->category == OR_RSLC_CATEGORY_SYNTAX || d->category == OR_RSLC_CATEGORY_SEMANTIC)
            return true;
        return d->category == OR_RSLC_CATEGORY_EMIT && strncmp(d->message, "Failed to open", 14) == 0;
    }

    const char *categoryName(OrRslcCategory c) {
        switch (c) {
            case OR_RSLC_CATEGORY_IO:
                return "io";
            case OR_RSLC_CATEGORY_PREPROCESS:
                return "preprocess";
            case OR_RSLC_CATEGORY_SYNTAX:
                return "syntax";
            case OR_RSLC_CATEGORY_SEMANTIC:
                return "semantic";
            case OR_RSLC_CATEGORY_EMIT:
                return "emit";
            case OR_RSLC_CATEGORY_USAGE:
                return "usage";
            case OR_RSLC_CATEGORY_INTERNAL:
                return "internal";
            case OR_RSLC_CATEGORY_RESOLUTION:
                return "resolution";
            case OR_RSLC_CATEGORY_MESSAGE:
                return "message";
            case OR_RSLC_CATEGORY_LANGUAGE:
                return "language";
        }
        return "unknown";
    }

    const char *severityName(OrRslcSeverity s) {
        switch (s) {
            case OR_RSLC_SEVERITY_INFO:
                return "info";
            case OR_RSLC_SEVERITY_WARNING:
                return "warning";
            case OR_RSLC_SEVERITY_ERROR:
                return "error";
        }
        return "unknown";
    }

    // A JSON string literal (O-22): " and \ escaped, the control characters as \b \f \n \r \t or \u00XX, every other byte as it is (UTF-8).
    void appendJsonString(std::string &out, const char *s) {
        out += '"';
        for (const unsigned char *p = reinterpret_cast<const unsigned char *>(s != nullptr ? s : ""); *p != 0; ++p) {
            switch (*p) {
                case '"':
                    out += "\\\"";
                    break;
                case '\\':
                    out += "\\\\";
                    break;
                case '\b':
                    out += "\\b";
                    break;
                case '\f':
                    out += "\\f";
                    break;
                case '\n':
                    out += "\\n";
                    break;
                case '\r':
                    out += "\\r";
                    break;
                case '\t':
                    out += "\\t";
                    break;
                default:
                    if (*p < 0x20) {
                        char buffer[8];
                        snprintf(buffer, sizeof(buffer), "\\u%04x", *p);
                        out += buffer;
                    }
                    else
                        out += static_cast<char>(*p);
            }
        }
        out += '"';
    }

    void printRecord(const OrRslcDiagnostic *d, bool json) {
        if (!json) {
            fprintf(d->stream == OR_RSLC_STREAM_STDOUT ? stdout : stderr, "%s\n", d->text);
            return;
        }
        std::string line = "{\"severity\":";
        appendJsonString(line, severityName(d->severity));
        line += ",\"category\":";
        appendJsonString(line, categoryName(d->category));
        line += ",\"source\":";
        appendJsonString(line, d->sourceName);
        line += ",\"line\":" + std::to_string(d->line) + ",\"column\":" + std::to_string(d->column) + ",\"message\":";
        appendJsonString(line, d->message);
        line += "}";
        fprintf(stderr, "%s\n", line.c_str());
    }

    void onDiagnostic(void *user, const OrRslcDiagnostic *d) {
        SPrinter *p = static_cast<SPrinter *>(user);
        if (compilerRecord(d)) {
            if (d->severity == OR_RSLC_SEVERITY_ERROR && p->suppressErrors) {
                p->lastSuppressedText = d->text;
                p->lastSuppressedStream = d->stream;
                return;
            }
            if (d->severity == OR_RSLC_SEVERITY_WARNING && p->suppressWarnings)
                return;
        }
        printRecord(d, p->json);
    }

    // The object of a compile with no -o is written to <shader>.<ext>: a temporary next to it, renamed when complete.
    bool writeAtomically(const std::string &path, const void *data, size_t size) {
        static std::atomic<unsigned> counter{0};
        const std::string temporary = path + ".tmp-" + std::to_string((long)getpid()) + "-" + std::to_string(counter.fetch_add(1));
        FILE *f = fopen(temporary.c_str(), "wb");
        if (f == nullptr)
            return false;
        const bool ok = (size == 0 || fwrite(data, 1, size, f) == size) && fflush(f) == 0;
        const bool closed = fclose(f) == 0;
        if (!ok || !closed || rename(temporary.c_str(), path.c_str()) != 0) {
            remove(temporary.c_str());
            return false;
        }
        return true;
    }

    const char *baseName(const std::string &path) {
        const size_t slash = path.rfind(OS_DIR_SEPERATOR);
        return slash == std::string::npos ? path.c_str() : path.c_str() + slash + 1;
    }

} // namespace

/**
 * Function: main
 * Description: Shading compiler main
 * Return Value: -
 * Comments:
 */
int main(int argc, char *argv[]) {
    SPrinter printer;
    std::vector<std::string> sourceFiles, defines, includeDirs, shadeopDirs;
    std::string outName;
    bool haveOutName = false;
    int error = ERR_NONE;
    bool legacyRSLObjectExt = false;
    bool emitJIT = false;
    bool resolutionInfo = false;
    OrRslcLanguage language = OR_RSLC_LANGUAGE_AUTO;

    orender_log_init();

    // SHADERS_INCLUDE comes first in the include list, as it always did (it was the first "-i" the preprocessor was given)
    if (const char *includeEnv = osEnvironment(SHADERS_INCLUDE)) {
        char *envCopy = strdup(includeEnv);
        for (char *tok = strtok(envCopy, ":"); tok != nullptr; tok = strtok(nullptr, ":"))
            includeDirs.push_back(tok);
        free(envCopy);
    }

    // Require some parameters, or else print help and exit
    if (argc < 2) {
        printVersion();
        printf("\n");
        printUsage();
        exit(1);
    }

    // Process the arguments
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], argumentSuppressWarnings) == 0) {
            printer.suppressWarnings = true;
        }
        else if (strcmp(argv[i], argumentSuppressErrors) == 0) {
            printer.suppressErrors = true;
        }
        else if (strcmp(argv[i], argumentResolutionInfo) == 0) {
            resolutionInfo = true;
        }
        else if (strcmp(argv[i], argumentQuietInfo) == 0) {
            LOG_SET_LEVEL(LOG_LEVEL_ERROR);
        }
        else if (strcmp(argv[i], argumentLogLevel) == 0) {
            if (++i < argc) {
                if (strcasecmp(argv[i], "error") == 0)
                    LOG_SET_LEVEL(LOG_LEVEL_ERROR);
                else if (strcasecmp(argv[i], "warn") == 0)
                    LOG_SET_LEVEL(LOG_LEVEL_WARN);
                else if (strcasecmp(argv[i], "info") == 0)
                    LOG_SET_LEVEL(LOG_LEVEL_INFO);
                else if (strcasecmp(argv[i], "debug") == 0)
                    LOG_SET_LEVEL(LOG_LEVEL_DEBUG);
                else {
                    LOG_ERROR("Unknown log level: %s", argv[i]);
                    exit(1);
                }
            }
        }
        else if (strcmp(argv[i], "-x") == 0) {
            if (++i < argc) {
                int level = atoi(argv[i]);
                if (level == 1)
                    LOG_SET_LEVEL(LOG_LEVEL_ERROR);
                else if (level == 2)
                    LOG_SET_LEVEL(LOG_LEVEL_WARN);
                else if (level == 3)
                    LOG_SET_LEVEL(LOG_LEVEL_INFO);
                else if (level == 4)
                    LOG_SET_LEVEL(LOG_LEVEL_DEBUG);
                else {
                    LOG_ERROR("Unknown numeric log level: %s", argv[i]);
                    exit(1);
                }
            }
        }
        else if (strcmp(argv[i], argumentPrintVersionInfo) == 0 || strcmp(argv[i], "-version") == 0 || strcmp(argv[i], "--version") == 0) {
            printVersion();
            exit(0);
        }
        else if (strcmp(argv[i], argumentLegacyRSLObject) == 0) {
            legacyRSLObjectExt = true;
        }
        else if (strcmp(argv[i], argumentJIT) == 0) {
            if (!jitAvailable()) {
                fprintf(stderr, "oshader: --jit requires LLVM support (not compiled in)\n");
                exit(1);
            }
            emitJIT = true;
        }
        else if (strncmp(argv[i], argumentLanguage, strlen(argumentLanguage)) == 0) {
            const char *value = argv[i] + strlen(argumentLanguage);
            if (strcmp(value, "auto") == 0)
                language = OR_RSLC_LANGUAGE_AUTO;
            else if (strcmp(value, "rsl1") == 0)
                language = OR_RSLC_LANGUAGE_RSL1;
            else if (strcmp(value, "rsl2") == 0)
                language = OR_RSLC_LANGUAGE_RSL2;
            else {
                fprintf(stderr, "Unknown language level '%s'\n", value);
                exit(1);
            }
        }
        else if (strncmp(argv[i], argumentDiagnostics, strlen(argumentDiagnostics)) == 0) {
            const char *value = argv[i] + strlen(argumentDiagnostics);
            if (strcmp(value, "json") == 0)
                printer.json = true;
            else if (strcmp(value, "text") == 0)
                printer.json = false;
            else {
                fprintf(stderr, "Unknown diagnostics format '%s'\n", value);
                exit(1);
            }
        }
        else if (strcmp(argv[i], argumentHelp) == 0 || strcmp(argv[i], "-help") == 0 || strcmp(argv[i], "--help") == 0) {
            printVersion();
            printf("\n");
            printUsage();
            exit(0);
        }
        else if (strcmp(argv[i], argumentOutput) == 0) {
            if (i < (argc - 1)) {
                outName = argv[i + 1];
                haveOutName = true;
                i++;
            }
            else {
                fprintf(stderr, "Output filename expected\n");
                // LOG_ERROR("Output filename expected");
            }
        }
        else if (strncmp(argv[i], argumentDefine, strlen(argumentDefine)) == 0) {
            // Accepts both the attached form ("-Dsymbol", value read from the
            // same argv token) and the space-separated form ("-D symbol",
            // GitHub #12's sibling case to -I below): when nothing follows
            // "-D" in this token, consume the next argv token instead of
            // silently registering an empty define and leaving that token to
            // misparse as a phantom source file.
            const char *value = &argv[i][2];
            if (*value == '\0') {
                if (i < (argc - 1)) {
                    value = argv[++i];
                }
                else {
                    fprintf(stderr, "%s expects a symbol\n", argumentDefine);
                    value = nullptr;
                }
            }
            if (value != nullptr)
                defines.push_back(value);
        }
        else if (strncmp(argv[i], argumentIncludeDirectory, strlen(argumentIncludeDirectory)) == 0) {
            // Accepts both the attached form ("-Ipath") and the
            // space-separated form ("-I path"). Pre-fix, the bare "-I" form
            // matched here with &argv[i][2] pointing at the token's null
            // terminator, silently registering an empty include path and
            // leaving the real path in argv[i+1] to fall through to the
            // source-file branch below (GitHub #12).
            const char *path = &argv[i][2];
            if (*path == '\0') {
                if (i < (argc - 1)) {
                    path = argv[++i];
                }
                else {
                    fprintf(stderr, "%s expects a path\n", argumentIncludeDirectory);
                    path = nullptr;
                }
            }
            if (path != nullptr) {
                includeDirs.push_back(path);
                // the shadeop modules are searched in each -I directory, the last one first, then in the current directory
                shadeopDirs.insert(shadeopDirs.begin(), path);
            }
        }
        else if (argv[i][0] == '-' && argv[i][1] != 0) {
            // Starts with '-' but not matched any option
            if (!printer.suppressWarnings && !printer.suppressErrors) {
                fprintf(stderr, "Unknown option '%s'\n", argv[i]);
                // LOG_ERROR("Unknown option '%s'", argv[i]);
            }
        }
        else {
            // Save the files
            sourceFiles.push_back(argv[i]);
        }
    }
    shadeopDirs.push_back(".");

    // Go over the arguments and replace the wildcards
    {
        std::vector<std::string> expanded;

        for (const std::string &file : sourceFiles) {
            if ((strchr(file.c_str(), '*') != nullptr) || (strchr(file.c_str(), '?') != nullptr))
                osEnumerate(file.c_str(), append, &expanded);
            else
                expanded.push_back(file);
        }
        sourceFiles = expanded;
    }

    // Require input file
    if (sourceFiles.empty()) {
        fprintf(stderr, "No input files\n");
        // LOG_ERROR("no input files");
        exit(0);
    };

    // If using -o only one file can be processed
    if (haveOutName && sourceFiles.size() > 1) {
        fprintf(stderr, "Output file specified with multiple input files...\n");
        fprintf(stderr, "Named output file requires single input file\n");
        // LOG_ERROR("Named output file requires single input file");
        exit(1);
    };

    // The include path after the -I entries: PPINC's ";"-separated entries, or /usr/include (the library has no built-in directory, FR-013, O-8)
    if (const char *ppinc = getenv("PPINC")) {
        char *copy = strdup(ppinc);
        for (char *tok = strtok(copy, ";"); tok != nullptr; tok = strtok(nullptr, ";"))
            includeDirs.push_back(tok);
        free(copy);
    }
    else {
        includeDirs.push_back("/usr/include");
    }

    // The library's session: the options every file shares; the diagnostics are printed by onDiagnostic as they are made
    std::vector<const char *> includeList, defineList, shadeopList;
    for (const std::string &s : includeDirs)
        includeList.push_back(s.c_str());
    for (const std::string &s : defines)
        defineList.push_back(s.c_str());
    for (const std::string &s : shadeopDirs)
        shadeopList.push_back(s.c_str());
    OrRslcOptions options{};
    options.structSize = sizeof(options);
    options.includeDirs = includeList.data();
    options.numIncludeDirs = includeList.size();
    options.defines = defineList.data();
    options.numDefines = defineList.size();
    options.shadeopDirs = shadeopList.data();
    options.numShadeopDirs = shadeopList.size();
    options.language = language;
    options.format = emitJIT ? OR_RSLC_FORMAT_SLO : OR_RSLC_FORMAT_RSLO;
    options.flags = (resolutionInfo ? OR_RSLC_FLAG_RESOLUTION_INFO : 0u) | (getenv("OPENRENDER_DUMP_IR") != nullptr ? OR_RSLC_FLAG_DUMP_IR : 0u);
    options.maxStoredDiagnostics = 1; // the callback sees every record; nothing here reads the stored ones
    OrRslcSessionDesc desc{};
    desc.structSize = sizeof(desc);
    desc.apiVersion = OR_RSLC_API_VERSION;
    desc.defaults = &options;
    desc.callback = onDiagnostic;
    desc.callbackUser = &printer;
    OrRslcSession *session = nullptr;
    if (orRslcSessionCreate(&desc, &session) != OR_STATUS_OK) {
        fprintf(stderr, "oshader: cannot start the compiler library\n");
        return ERR_FILE;
    }

    for (size_t k = 0; error == ERR_NONE && k < sourceFiles.size(); ++k) {
        const std::string &sourceFile = sourceFiles[k];

        fprintf(stderr, "Compiling %s\n", baseName(sourceFile));
        // LOG_INFO("Compiling %s", sourceBasename);

        // -o names the object (a .slo replaces or appends its extension): the library writes it, atomically; without -o the shader's own name
        // decides, so the object comes back in memory and is written below
        std::string explicitOut;
        if (haveOutName) {
            explicitOut = outName;
            if (emitJIT) {
                const size_t dot = outName.rfind('.');
                explicitOut = (dot != std::string::npos ? outName.substr(0, dot) : outName) + ".slo";
            }
        }
        OrRslcInput input{};
        input.structSize = sizeof(input);
        input.kind = OR_RSLC_INPUT_PATH;
        input.path = sourceFile.c_str();
        OrRslcOutput output{};
        output.structSize = sizeof(output);
        output.kind = OR_RSLC_OUTPUT_PATH;
        output.path = explicitOut.c_str();

        printer.lastSuppressedText.clear();
        OrRslcResult *result = nullptr;
        const OrStatus status = orRslcCompile(session, nullptr, &input, haveOutName ? &output : nullptr, &result);
        const OrRslcAbort aborted = result != nullptr ? orRslcResultAborted(result) : OR_RSLC_ABORT_NONE;
        const uint32_t preprocessErrors = result != nullptr ? orRslcResultPreprocessErrors(result) : 0;

        if (aborted == OR_RSLC_ABORT_PREPROCESS) {
            // the preprocessor's fatal error: its FATAL line is printed; the process ends with status 1
            orRslcResultRelease(result);
            exit(1);
        }
        if (aborted == OR_RSLC_ABORT_COMPILE) {
            // the compiler's fatal error: printed even under -ne; exit(-1) is what fatal() used to do
            if (!printer.lastSuppressedText.empty())
                fprintf(printer.lastSuppressedStream == OR_RSLC_STREAM_STDOUT ? stdout : stderr, "%s\n", printer.lastSuppressedText.c_str());
            orRslcResultRelease(result);
            exit(-1);
        }

        if (preprocessErrors > 0) {
            error = ERR_PREPROCESS; // FR-032: the preprocessor's errors fail the compile, whatever else happened: no object, no "compiled" line
        }
        else if (status != OR_STATUS_OK) {
            error = ERR_COMPILE;
        }
        else {
            std::string compiledName;
            if (haveOutName) {
                compiledName = baseName(explicitOut);
            }
            else {
                const char *shader = orRslcResultShaderName(result);
                const char *extension = emitJIT ? ".slo" : (legacyRSLObjectExt ? ".sdr" : ".rslo");
                const std::string path = std::string(shader) + extension;
                const void *data = nullptr;
                size_t size = 0;
                if (orRslcResultObject(result, &data, &size) != OR_STATUS_OK || !writeAtomically(path, data, size)) {
                    if (!printer.suppressErrors) {
                        // today's text, at the end of the source: the compiler's own error
                        size_t lines = 1;
                        if (FILE *f = fopen(sourceFile.c_str(), "rb")) {
                            for (int c = fgetc(f); c != EOF; c = fgetc(f))
                                if (c == '\n')
                                    ++lines;
                            fclose(f);
                        }
                        fprintf(stderr, "%s(%zu) Error: Failed to open \"%s\"\n", sourceFile.c_str(), lines, path.c_str());
                    }
                    error = ERR_COMPILE;
                }
                else {
                    compiledName = path;
                }
            }
            if (error == ERR_NONE)
                fprintf(stderr, "... compiled %s\n", compiledName.c_str());
        }
        orRslcResultRelease(result);
    }

    orRslcSessionDestroy(session);

    return error;
}
