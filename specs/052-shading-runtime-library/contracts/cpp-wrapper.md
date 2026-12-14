# Contract: `RSLShade.hpp`, the C++20 wrapper

The wrapper is a header-only C++20 layer over `RSLShade.h`, in the namespace `openrender::rsls` (FR-008). It adds no behaviour of its own:
every member calls one or more `orRsls*` functions. It names no openRender-internal type and compiles against the installed headers
alone (`Shade_CxxWrapper`, `-std=c++20 -Wall -Wextra -Werror`). It does not need to be built with the library's compiler or standard library,
because only C types cross the boundary.

| C++ | Over |
|---|---|
| `Session` (move-only RAII; `Session::create(const SessionDesc &) -> Expected<Session>`) | `orRslsSessionCreate`/`Destroy` |
| `SessionDesc` (value: `HostServices host`, `PreviewSettings preview`, `std::vector<std::string> shadeopDirs`, limits, `seed`, `std::function<void(const Diagnostic &)> onDiagnostic`) | `OrRslsSessionDesc` |
| `HostServices` (value of `std::function` members: `getAttribute`, `getMatrix`, `resolveTexture`, `describeImage`, `readImage`) | `OrRslsHostServices`. The wrapper owns one heap trampoline object, which is the C `user` pointer; it holds the `std::function`s and lives as long as the session |
| `Shader` (RAII; `Session::loadFile(path, Format)`, `Session::loadMemory(std::string_view name, std::span<const std::byte>, Format)`) | `orRslsShaderLoad*`, `Release`, accessors |
| `Parameter` (value: `std::string name, space`, `VarType`, `bool varying, output`, `uint32_t arraySize`, `std::vector<float> defaults`, `std::vector<std::string> defaultStrings`) and `Shader::parameters() -> std::vector<Parameter>` | `orRslsShaderParameter*` |
| `Instance` (RAII; `Shader::instantiate(Role, BindOptions)`; `set(std::string_view, VarType, uint32_t channels, std::span<const float>)`, `set(std::string_view, std::span<const std::string_view>)`, `setTransform`) | `orRslsInstance*` |
| `Scene` (RAII; `add(Instance &)`, `clear()`) | `orRslsScene*` |
| `Batch` (non-owning views: `std::span<const float>` per field, plus the shape) and `Outputs` (`std::span<float>` per output) | `OrRslsBatch`, `OrRslsOutputs` |
| `Session::evaluate(const Evaluation &, const Batch &, Outputs &) -> Status` | `orRslsEvaluate` |
| `Status` (the `OrStatus` value and `std::vector<Diagnostic>`), `Expected<T>` (a value or a `Status`) | `OrRslsResult`, released by the wrapper |
| `Diagnostic` (value: `Severity`, `Category`, `int engineCode`, `std::string object`, `std::string message`) | `OrRslsDiagnostic` |
| `apiVersion()`, `capabilities()` | `orRslsApiVersion`, `orRslsCapabilities` |

## Rules

- **Exceptions and callbacks.** No exception crosses into C.
  - Every trampoline catches everything a `std::function` throws.
  - A throw from a host query is answered `UNAVAILABLE`. A throw from a texture read makes the read fail.
  - Either case records one `OR_RSLS_CAT_SERVICE` error, so the evaluation reports `OR_STATUS_ERROR` as a value (US5 corpus item).
  - The wrapper itself throws nothing: failures are `Status` values. Only `std::bad_alloc` from its own containers can propagate, because that is outside the library.
- **Memory.** The wrapper owns every C handle it creates and releases each one exactly once. Its objects are moveable and not copyable. In a program that also renders, every `Session`, `Shader`, `Instance` and `Scene` object must be gone before `RiBegin`, in every build (O-11), so none of them may be a global or a static.
- **Header version.** The wrapper's version is the C header's version.
