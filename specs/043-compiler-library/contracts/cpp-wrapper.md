# Contract: the C++ wrapper `RSLCompile.hpp`

Source: `src/libshader/compiler/public/RSLCompile.hpp`, installed beside `RSLCompile.h`. Header-only C++20 over the C API
(FR-008): it includes `RSLCompile.h` and the standard library only, adds no behaviour the C API lacks, lets no exception
cross the C boundary (the C functions never throw; the wrapper itself throws nothing either: every outcome is a value), and
passes no C++ type into the library. A consumer may use a different compiler and standard library than the one that built
`libRSLCompile` (the shared library's ABI is the C API).

```cpp
namespace openrender::rslc {

struct Diagnostic {                     // a copy of OrRslcDiagnostic (owning strings)
    OrRslcSeverity severity; OrRslcCategory category; OrRslcStream stream;
    std::string sourceName; uint32_t line, column; std::string message, text;
};

struct Parameter { /* owning copy of OrRslcParameter: std::string, std::vector<float>, std::vector<std::string> */ };
struct ShaderMetadata { /* owning copy of OrRslcShaderMetadata + std::vector<Parameter> parameters, locals */ };

struct Options {                        // converted to OrRslcOptions for the call
    std::vector<std::string> includeDirs, defines, shadeopDirs;
    OrRslcLanguage language = OR_RSLC_LANGUAGE_AUTO;
    OrRslcFormat format = OR_RSLC_FORMAT_RSLO;
    uint32_t flags = 0, maxStoredDiagnostics = 0;
};

class Result {                          // RAII over OrRslcResult*; move-only
  public:
    OrStatus status() const; OrRslcAbort aborted() const;
    std::span<const std::byte> object() const;          // empty unless a memory output succeeded
    std::vector<std::byte> objectCopy() const;
    std::string_view shaderName() const; OrRslcShaderType shaderType() const;
    OrRslcFormat format() const; OrRslcLanguage language() const;
    uint32_t errors() const, warnings() const, droppedDiagnostics() const;
    std::vector<Diagnostic> diagnostics() const;
    std::optional<ShaderMetadata> metadata() const;     // nullopt when no shader was produced
    explicit operator bool() const;                     // status() == OR_STATUS_OK
};

class Session {                         // RAII over OrRslcSession*; move-only
  public:
    // Fails (status() != OK) on a version mismatch: the header's OR_RSLC_API_VERSION is passed for the caller.
    static Session create(const Options &defaults = {}, std::function<void(const Diagnostic &)> callback = {});
    OrStatus status() const;
    Result compileMemory(std::string_view source, std::string_view logicalName, const Options *options = nullptr);
    Result compileFile(const std::string &path, const Options *options = nullptr);           // output to memory
    Result compileFileToFile(const std::string &path, const std::string &outPath, const Options *options = nullptr);
    Result compileMemoryToFile(std::string_view source, std::string_view logicalName, const std::string &outPath,
                               const Options *options = nullptr);
    std::pair<OrRslcLanguage, Result> detect(std::string_view source, std::string_view logicalName,
                                             const Options *options = nullptr);
};

OrRslcCapabilities capabilities();
uint32_t apiVersion();                 // the library's (orRslcApiVersion), to compare with OR_RSLC_API_VERSION

} // namespace openrender::rslc
```

- The callback adaptor is a `static` function with C linkage semantics that forwards to the `std::function` stored in the
  `Session`; an exception thrown by the user's callable is caught in the adaptor and dropped (it never unwinds into the
  library), documented.
- `Compiler_CxxWrapper` compiles the header alone as C++20 with `-Wall -Wextra -Werror` against the staged install headers
  and runs a memory compile through it; the out-of-tree consumer (C++ half) uses it.
