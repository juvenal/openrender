/**
 * tests/rsl2/test_arrays_fixed.cpp
 *
 * Spec 044, Phase 4 (T052 to T065): fixed arrays at the RSL 2.0 level, the compile-time and warning tests, through the public API of
 * RSLCompile.h. One program, one mode per ctest entry (argv[1], the rest are the mode's arguments). Every expectation is derived by hand from
 * tasks.md T052, contracts/language.md sections 5 and 6, contracts/diagnostics.md section 2 and contracts/runtime-ops.md section 1.
 *
 *   copy_compile    Rsl2_array_copy_Compile       array_copy.sl2 with -std=rsl2: stamped, one acopy of each element type; under `auto` the same source is
 *                                                 the same object (GitHub #405: the statement means the same at the RSL 1 level)
 *   compare_ops     Rsl2_array_compare_Opcodes    array_compare.sl2: five acmpf, one each of acmpv, acmps, acmpm; the arrays of different constant
 *                                                 lengths emit nothing; the result is uniform when both arrays are, varying when one is not
 *   checked_ops     Rsl2_CheckedOpcodes           array_check.sl2: every element read and write of a layer-1 object is a chkload/chkstore (no ffroma,
 *                                                 no ftoa); the RSL 1 level (-std=rsl1) keeps ffroma and has no chk opcode; array_default_ok.sl2 has
 *                                                 none in its init code (R19)
 *   length_fixed    Rsl2_arraylength_fixed        array_length_fixed.sl2 compiles, folds to constants (no ralength, no racapacity opcode)
 *   malformed <f>   Rsl2_Malformed_array_<f>      malformed/<f>.sl2 with -std=rsl2: one error, the text and the line of the table below
 *   default_fixed   Rsl2_Malformed_default_fixed  default_assign.sl2 and default_arraylength.sl2 are errors; array_default_ok.sl2 compiles
 *   rsl1compare     Rsl2_Rsl1Compare              an RSL 1 source with `b = a` and `a == b`: under `auto`, `-std=rsl1` and -std=rsl2 the same bytes, marker 2.0, no warning
 *   rsl1plain       Rsl2_Rsl1Plain138             the 138 shaders at `auto`: header 2.1.0 and marker 1.0, no whole-array or checked opcode, no first-element warning
 *   same138 <fmt>   Rsl2_StdRsl2Same138_<fmt>     the 138 shaders compiled with `auto` and with -std=rsl2 are byte for byte the same, no stamp (no exemption since GitHub #405)
 *   names           Rsl2_Names                    the six names as user functions, variables, a formal and a parameter stay ordinary in RSL 1; the RSL 1
 *                                                 call of arraylength with no user function gets the hint (FR-014)
 */

#include <dirent.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <set>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "RSLCompile.h"

namespace {

    int failures = 0;

#define EXPECT(cond)                                                        \
    do {                                                                    \
        if (!(cond)) {                                                      \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
            ++failures;                                                     \
        }                                                                   \
    } while (0)
#define EXPECT_MSG(cond, ...)                                               \
    do {                                                                    \
        if (!(cond)) {                                                      \
            fprintf(stderr, "FAIL %s:%d: %s: ", __FILE__, __LINE__, #cond); \
            fprintf(stderr, __VA_ARGS__);                                   \
            fprintf(stderr, "\n");                                          \
            ++failures;                                                     \
        }                                                                   \
    } while (0)

    std::string envOrDie(const char *name) {
        const char *v = std::getenv(name);
        if (v == nullptr) {
            fprintf(stderr, "test_arrays_fixed: the environment variable %s is not set\n", name);
            exit(2);
        }
        return v;
    }

    bool contains(const std::string &h, const std::string &n) { return h.find(n) != std::string::npos; }

    // ---- the library through its C API ------------------------------------------------------------------------------------------

    struct SRecord {
            OrRslcSeverity severity;
            OrRslcCategory category;
            std::string source;
            uint32_t line;
            std::string message;
    };

    struct SResult {
            OrStatus status = OR_STATUS_ERROR;
            std::vector<SRecord> records;
            std::string object;
            bool haveObject = false;
            size_t count(OrRslcSeverity s) const {
                size_t n = 0;
                for (const SRecord &r : records)
                    n += r.severity == s;
                return n;
            }
            std::string describe() const {
                std::string t = "status " + std::to_string((int)status);
                for (const SRecord &r : records)
                    t += "; " + r.source + "(" + std::to_string(r.line) + ") " + (r.severity == OR_RSLC_SEVERITY_ERROR ? "Error: " : "Warning: ") + r.message;
                return t;
            }
    };

    // One compile of a file (path) or of text (name), with the shader include directories of the environment.
    SResult compile(const std::string &pathOrName, const std::string *text, OrRslcLanguage language, OrRslcFormat format, const std::vector<std::string> &includes) {
        SResult out;
        OrRslcSessionDesc desc{};
        desc.structSize = sizeof(desc);
        desc.apiVersion = OR_RSLC_API_VERSION;
        OrRslcSession *session = nullptr;
        if (orRslcSessionCreate(&desc, &session) != OR_STATUS_OK) {
            fprintf(stderr, "FAIL: orRslcSessionCreate\n");
            ++failures;
            return out;
        }
        std::vector<const char *> inc;
        for (const std::string &s : includes)
            inc.push_back(s.c_str());
        OrRslcOptions options{};
        options.structSize = sizeof(options);
        options.language = language;
        options.format = format;
        options.includeDirs = inc.data();
        options.numIncludeDirs = inc.size();
        OrRslcInput in{};
        in.structSize = sizeof(in);
        if (text != nullptr) {
            in.kind = OR_RSLC_INPUT_MEMORY;
            in.data = text->data();
            in.size = text->size();
            in.name = pathOrName.c_str();
        }
        else {
            in.kind = OR_RSLC_INPUT_PATH;
            in.path = pathOrName.c_str();
        }
        OrRslcResult *result = nullptr;
        out.status = orRslcCompile(session, &options, &in, nullptr, &result);
        if (result != nullptr) {
            const size_t n = orRslcResultDiagnosticCount(result);
            for (size_t i = 0; i < n; ++i) {
                OrRslcDiagnostic d{};
                d.structSize = sizeof(d);
                if (orRslcResultDiagnostic(result, i, &d) == OR_STATUS_OK)
                    out.records.push_back({d.severity, d.category, d.sourceName != nullptr ? d.sourceName : "", d.line, d.message != nullptr ? d.message : ""});
            }
            const void *data = nullptr;
            size_t size = 0;
            if (orRslcResultObject(result, &data, &size) == OR_STATUS_OK && data != nullptr) {
                out.object.assign((const char *)data, size);
                out.haveObject = true;
            }
            orRslcResultRelease(result);
        }
        orRslcSessionDestroy(session);
        return out;
    }

    std::vector<std::string> includeDirs() { return {envOrDie("SHADER_INCLUDES"), envOrDie("SHIPPED_SRC_DIR")}; }

    SResult compileFile(const std::string &path, OrRslcLanguage language, OrRslcFormat format = OR_RSLC_FORMAT_RSLO) { return compile(path, nullptr, language, format, includeDirs()); }
    SResult compileText(const std::string &name, const std::string &text, OrRslcLanguage language) { return compile(name, &text, language, OR_RSLC_FORMAT_RSLO, includeDirs()); }

    std::string probeSource(const std::string &file) { return envOrDie("RSL2_SRC_DIR") + "/" + file; }

    // ---- reading a .rslo text ---------------------------------------------------------------------------------------------------

    struct SObject {
            std::vector<std::string> init, code;        // the instruction lines, trimmed
            std::map<std::string, std::string> storage; // variable name -> "uniform" or "varying"
    };

    SObject parse(const std::string &object) {
        SObject o;
        std::istringstream in(object);
        std::string line, section;
        while (std::getline(in, line)) {
            if (line.compare(0, 2, "#!") == 0) {
                if (line.compare(0, 7, "#!Init:") == 0)
                    section = "init";
                else if (line.compare(0, 7, "#!Code:") == 0)
                    section = "code";
                else if (line.compare(0, 12, "#!variables:") == 0)
                    section = "variables";
                else if (line.compare(0, 13, "#!parameters:") == 0)
                    section = "parameters";
                continue;
            }
            size_t b = line.find_first_not_of(" \t");
            if (b == std::string::npos)
                continue;
            const std::string t = line.substr(b);
            if (section == "init")
                o.init.push_back(t);
            else if (section == "code")
                o.code.push_back(t);
            else if (section == "variables" || section == "parameters") {
                std::istringstream ls(t);
                std::string storageWord, typeWord, name;
                ls >> storageWord >> typeWord >> name;
                const size_t br = name.find('[');
                if (br != std::string::npos)
                    name.resize(br);
                o.storage[name] = storageWord;
            }
        }
        return o;
    }

    std::string opcodeOf(const std::string &line) {
        const size_t e = line.find_first_of(" \t(");
        return e == std::string::npos ? line : line.substr(0, e);
    }

    size_t countOpcodes(const std::vector<std::string> &lines, const std::string &prefix) {
        size_t n = 0;
        for (const std::string &l : lines)
            n += opcodeOf(l).compare(0, prefix.size(), prefix) == 0;
        return n;
    }

    // the destination (first operand) of the k-th instruction whose opcode starts with `prefix`
    std::string destinationOf(const std::vector<std::string> &lines, const std::string &prefix, size_t k) {
        for (const std::string &l : lines)
            if (opcodeOf(l).compare(0, prefix.size(), prefix) == 0 && k-- == 0) {
                std::istringstream ls(l);
                std::string op, dest;
                ls >> op >> dest;
                return dest;
            }
        return "";
    }

    bool stamped(const std::string &object) { return contains(object, "#!format 2.0"); }

    // ---- the modes --------------------------------------------------------------------------------------------------------------

    void modeCopyCompile() {
        const std::string src = probeSource("shaders/array_copy.sl2");
        SResult r = compileFile(src, OR_RSLC_LANGUAGE_RSL2);
        EXPECT_MSG(r.status == OR_STATUS_OK && r.haveObject, "-std=rsl2: %s", r.describe().c_str());
        if (!r.haveObject)
            return;
        EXPECT_MSG(stamped(r.object), "the object of a whole-array assignment is not stamped");
        const SObject o = parse(r.object);
        // mode 0, 1 and 2 copy float arrays (three assignments), mode 3 colours, mode 4 strings, mode 5 matrices
        EXPECT_MSG(countOpcodes(o.code, "acopyf") == 3, "acopyf: %zu, want 3", countOpcodes(o.code, "acopyf"));
        EXPECT_MSG(countOpcodes(o.code, "acopyv") == 1, "acopyv: %zu, want 1", countOpcodes(o.code, "acopyv"));
        EXPECT_MSG(countOpcodes(o.code, "acopys") == 1, "acopys: %zu, want 1", countOpcodes(o.code, "acopys"));
        EXPECT_MSG(countOpcodes(o.code, "acopym") == 1, "acopym: %zu, want 1", countOpcodes(o.code, "acopym"));
        EXPECT_MSG(r.count(OR_RSLC_SEVERITY_WARNING) == 0, "a warning at the RSL 2.0 level: %s", r.describe().c_str());

        // under `auto` the source is at the RSL 1 level, and a whole-array assignment is the same statement there (GitHub #405): the same bytes, six
        // copies, marker 2.0 (RISpec 3.2 has no whole-array assignment) and no warning
        SResult a = compileFile(src, OR_RSLC_LANGUAGE_AUTO);
        EXPECT_MSG(a.status == OR_STATUS_OK && a.haveObject, "auto: %s", a.describe().c_str());
        EXPECT_MSG(stamped(a.object), "auto: the object of a whole-array assignment says 1.0");
        EXPECT_MSG(a.object == r.object, "auto and -std=rsl2 give different bytes");
        EXPECT_MSG(countOpcodes(parse(a.object).code, "acopy") == 6, "auto: acopy: %zu, want 6 (one per site)", countOpcodes(parse(a.object).code, "acopy"));
        EXPECT_MSG(a.count(OR_RSLC_SEVERITY_WARNING) == 0, "a warning under auto: %s", a.describe().c_str());
    }

    void modeCompareOps() {
        SResult r = compileFile(probeSource("shaders/array_compare.sl2"), OR_RSLC_LANGUAGE_RSL2);
        EXPECT_MSG(r.status == OR_STATUS_OK && r.haveObject, "-std=rsl2: %s", r.describe().c_str());
        if (!r.haveObject)
            return;
        EXPECT_MSG(stamped(r.object), "not stamped");
        const SObject o = parse(r.object);
        // mode 0: a == b, a != b, a != c, a == c (uniform) and v1 == v2 (varying) are five acmpf; mode 1's {3} against {4} fold to 0 and emit
        // nothing; mode 2: one each of colour, string and matrix; mode 3: ua == va, va == ua and va != ua are three more acmpf (the `!=` of a varying result
        // takes its 0 from a varying register)
        EXPECT_MSG(countOpcodes(o.code, "acmpf") == 8, "acmpf: %zu, want 8", countOpcodes(o.code, "acmpf"));
        EXPECT_MSG(countOpcodes(o.code, "acmpv") == 1, "acmpv: %zu, want 1", countOpcodes(o.code, "acmpv"));
        EXPECT_MSG(countOpcodes(o.code, "acmps") == 1, "acmps: %zu, want 1", countOpcodes(o.code, "acmps"));
        EXPECT_MSG(countOpcodes(o.code, "acmpm") == 1, "acmpm: %zu, want 1", countOpcodes(o.code, "acmpm"));
        EXPECT_MSG(countOpcodes(o.code, "racmp") == 0, "racmp in an object with fixed arrays only");
        // the result of a comparison of two uniform arrays is uniform, of a varying one varying (FR-034's join relies on it)
        for (size_t k = 0; k < 4; ++k) {
            const std::string dest = destinationOf(o.code, "acmpf", k);
            auto it = o.storage.find(dest);
            EXPECT_MSG(it != o.storage.end() && it->second == "uniform", "acmpf #%zu (two uniform arrays): destination '%s' is %s", k, dest.c_str(), it == o.storage.end() ? "not declared" : it->second.c_str());
        }
        {
            const std::string dest = destinationOf(o.code, "acmpf", 4);
            auto it = o.storage.find(dest);
            EXPECT_MSG(it != o.storage.end() && it->second == "varying", "acmpf #4 (a varying array): destination '%s' is %s", dest.c_str(), it == o.storage.end() ? "not declared" : it->second.c_str());
        }
    }

    void modeCheckedOps() {
        const std::string src = probeSource("shaders/array_check.sl2");
        SResult r = compileFile(src, OR_RSLC_LANGUAGE_RSL2);
        EXPECT_MSG(r.status == OR_STATUS_OK && r.haveObject, "-std=rsl2: %s", r.describe().c_str());
        if (r.haveObject) {
            const SObject o = parse(r.object);
            EXPECT_MSG(stamped(r.object), "not stamped");
            EXPECT_MSG(countOpcodes(o.code, "chkloadf") >= 1, "no chkloadf");
            EXPECT_MSG(countOpcodes(o.code, "chkstoref") >= 1, "no chkstoref");
            EXPECT_MSG(countOpcodes(o.code, "ffroma") == 0 && countOpcodes(o.code, "ftoa") == 0, "an unchecked array access in a layer-1 object: ffroma %zu, ftoa %zu", countOpcodes(o.code, "ffroma"), countOpcodes(o.code, "ftoa"));
        }
        // the RSL 1 level keeps today's opcodes (SC-001, SC-008): the same source forced to RSL 1
        // (the source's `copy = a;` is a layer-1 use at every level since GitHub #405, so it is taken out: the rest is an RSL 1 source)
        std::string rsl1Text;
        {
            std::ifstream in(src);
            std::stringstream ss;
            ss << in.rdbuf();
            rsl1Text = ss.str();
            const size_t at = rsl1Text.find("    copy = a;\n");
            if (at != std::string::npos)
                rsl1Text.erase(at, 14);
            EXPECT_MSG(at != std::string::npos, "array_check.sl2 has no `copy = a;` line");
        }
        SResult one = compileText("array_check_rsl1.sl2", rsl1Text, OR_RSLC_LANGUAGE_RSL1);
        EXPECT_MSG(one.status == OR_STATUS_OK && one.haveObject, "-std=rsl1: %s", one.describe().c_str());
        if (one.haveObject) {
            const SObject o = parse(one.object);
            EXPECT_MSG(!stamped(one.object), "an RSL 1 object is stamped");
            EXPECT_MSG(countOpcodes(o.code, "chk") == 0, "an RSL 1 object has a chk opcode");
            EXPECT_MSG(countOpcodes(o.code, "ffroma") >= 1, "an RSL 1 object has no ffroma");
        }
        // R19: no checked opcode in the init code of a shader parameter's default, in a layer-1 object
        SResult d = compileFile(probeSource("shaders/array_default_ok.sl2"), OR_RSLC_LANGUAGE_RSL2);
        EXPECT_MSG(d.status == OR_STATUS_OK && d.haveObject, "array_default_ok: %s", d.describe().c_str());
        if (d.haveObject) {
            const SObject o = parse(d.object);
            EXPECT_MSG(stamped(d.object), "array_default_ok is not a layer-1 object");
            EXPECT_MSG(countOpcodes(o.init, "chk") == 0 && countOpcodes(o.init, "acopy") == 0 && countOpcodes(o.init, "acmp") == 0, "a layer-1 opcode in the init code");
            EXPECT_MSG(countOpcodes(o.init, "ffroma") >= 1, "the default's fixed-array access lost its unchecked opcode (init: %zu instructions)", o.init.size());
            EXPECT_MSG(countOpcodes(o.code, "acopy") >= 1, "the body's whole-array assignment is missing");
        }
    }

    void modeLengthFixed() {
        SResult r = compileFile(probeSource("shaders/array_length_fixed.sl2"), OR_RSLC_LANGUAGE_RSL2);
        EXPECT_MSG(r.status == OR_STATUS_OK && r.haveObject, "-std=rsl2: %s", r.describe().c_str());
        if (!r.haveObject)
            return;
        const SObject o = parse(r.object);
        EXPECT_MSG(countOpcodes(o.code, "ralength") == 0 && countOpcodes(o.code, "racapacity") == 0, "arraylength or capacity of a fixed array is not a constant");
        EXPECT_MSG(r.count(OR_RSLC_SEVERITY_WARNING) == 0, "a warning: %s", r.describe().c_str());
    }

    struct SMalformed {
            const char *file;
            uint32_t line;
            const char *message; // a substring of the record's message
    };

    const SMalformed kMalformed[] = {
        {"array_assign_length", 8, "cannot assign array \"a\" of length 3 to \"b\" of length 4"},
        {"array_assign_type", 8, "cannot assign array \"a\" of type float to \"b\" of type color"},
        {"array_assign_varying", 8, "Can not assign varying to uniform b"},
        {"array_plus", 8, "a whole array cannot be used with \"+\": \"a\""},
        {"array_cond", 9, "a whole array cannot be used with \"?:\": \"a\""},
        {"array_builtin_arg", 7, "a whole array cannot be used with \"sin\": \"a\""},
        {"array_resize_fixed", 7, "\"resize\" needs a resizable array; \"a\" has the fixed length 3"},
        {"array_push_fixed", 7, "\"push\" needs a resizable array; \"a\" has the fixed length 3"},
        {"default_assign", 6, "a whole-array assignment cannot be used while the default of a shader parameter is computed"},
        {"default_arraylength", 5, "\"arraylength\" cannot be used while the default of a shader parameter is computed"},
    };

    void expectMalformed(const SMalformed &m) {
        SResult r = compileFile(probeSource(std::string("malformed/") + m.file + ".sl2"), OR_RSLC_LANGUAGE_RSL2);
        EXPECT_MSG(r.status == OR_STATUS_ERROR && !r.haveObject, "%s: status %d, object %d (%s)", m.file, (int)r.status, (int)r.haveObject, r.describe().c_str());
        EXPECT_MSG(r.count(OR_RSLC_SEVERITY_ERROR) == 1, "%s: %zu error records (%s)", m.file, r.count(OR_RSLC_SEVERITY_ERROR), r.describe().c_str());
        bool found = false;
        for (const SRecord &rec : r.records)
            if (rec.severity == OR_RSLC_SEVERITY_ERROR && contains(rec.message, m.message) && rec.line == m.line && contains(rec.source, std::string(m.file) + ".sl2"))
                found = true;
        EXPECT_MSG(found, "%s: no error '%s' at line %u in the file; got: %s", m.file, m.message, m.line, r.describe().c_str());
    }

    // GitHub #405 and #499: a whole array assigned a non-array, a non-array given a whole array, and a whole array used as a single value are errors at the RSL 1 and the RSL 2.0 level, in both formats
    const SMalformed kMixed[] = {
        {"array_assign_scalar", 7, "a whole array cannot be assigned a non-array: \"a\""},
        {"scalar_assign_array", 8, "a whole array cannot be assigned to the non-array \"x\": \"a\""},
        {"scalar_init_array", 5, "a whole array cannot be assigned to the non-array \"x\": \"a\""},
        // GitHub #499: a whole array used as a single value is an error at both levels, in both formats
        {"array_plus", 8, "a whole array cannot be used with \"+\": \"a\""},
        {"array_cond", 9, "a whole array cannot be used with \"?:\": \"a\""},
        {"array_builtin_arg", 7, "a whole array cannot be used with \"sin\": \"a\""},
        {"value_neg", 10, "a whole array cannot be used with \"-\": \"a\""},
        {"value_not", 10, "a whole array cannot be used with \"!\": \"a\""},
        {"value_pluseq", 10, "a whole array cannot be used with \"+=\": \"a\""},
        {"value_minuseq", 10, "a whole array cannot be used with \"-=\": \"a\""},
        {"value_muleq", 10, "a whole array cannot be used with \"*=\": \"a\""},
        {"value_diveq", 10, "a whole array cannot be used with \"/=\": \"a\""},
        {"value_array_pluseq", 10, "a whole array cannot be used with \"+=\": \"a\""},
        {"value_array_scalar_pluseq", 10, "a whole array cannot be used with \"+=\": \"a\""},
        {"value_inc", 10, "a whole array cannot be used with \"++\": \"a\""},
        {"value_dec", 10, "a whole array cannot be used with \"--\": \"a\""},
        {"value_return", 4, "a whole array cannot be used with \"return\": \"v\""},
        {"value_return_local", 5, "a whole array cannot be used with \"return\": \"t\""},
        {"value_arg_scalar", 14, "a whole array cannot be used with \"g\": \"a\""},
        {"value_arg_output", 15, "a whole array cannot be used with \"o\": \"a\""},
        {"value_arg_array_formal", 14, "a non-array cannot be used with \"h\": \"c\""},
        {"value_dot", 10, "a whole array cannot be used with \".\": \"a\""},
        {"value_cross", 11, "a whole array cannot be used with \"^\": \"va\""},
        {"value_color", 10, "a whole array cannot be used with \"color\": \"a\""},
        {"value_point", 10, "a whole array cannot be used with \"(x, y, z)\": \"a\""},
        {"value_matrix", 10, "a whole array cannot be used with \"matrix\": \"a\""},
        {"value_if", 10, "a whole array cannot be used with \"if\": \"a\""},
        {"value_while", 10, "a whole array cannot be used with \"while\": \"a\""},
        {"value_for", 10, "a whole array cannot be used with \"for\": \"a\""},
        {"value_index", 10, "a whole array cannot be used with \"[]\": \"a\""},
        {"value_item", 10, "a whole array cannot be used with \"{}\": \"a\""},
    };

    void modeMixed(const std::string &file) {
        for (const SMalformed &m : kMixed) {
            if (file != m.file)
                continue;
            for (OrRslcLanguage level : {OR_RSLC_LANGUAGE_RSL1, OR_RSLC_LANGUAGE_RSL2})
                for (OrRslcFormat format : {OR_RSLC_FORMAT_RSLO, OR_RSLC_FORMAT_SLO}) {
                    SResult r = compileFile(probeSource(std::string("malformed/") + m.file + ".sl2"), level, format);
                    if (format == OR_RSLC_FORMAT_SLO && r.status == OR_STATUS_UNSUPPORTED)
                        continue; // a build with no JIT has no .slo
                    EXPECT_MSG(r.status == OR_STATUS_ERROR && !r.haveObject, "%s level %d format %d: status %d (%s)", m.file, (int)level, (int)format, (int)r.status, r.describe().c_str());
                    EXPECT_MSG(r.count(OR_RSLC_SEVERITY_ERROR) == 1, "%s level %d format %d: %zu error records (%s)", m.file, (int)level, (int)format, r.count(OR_RSLC_SEVERITY_ERROR), r.describe().c_str());
                    bool found = false;
                    for (const SRecord &rec : r.records)
                        if (rec.severity == OR_RSLC_SEVERITY_ERROR && contains(rec.message, m.message) && rec.line == m.line)
                            found = true;
                    EXPECT_MSG(found, "%s level %d format %d: no error '%s' at line %u; got: %s", m.file, (int)level, (int)format, m.message, m.line, r.describe().c_str());
                }
            return;
        }
        fprintf(stderr, "test_arrays_fixed: no mixed case \"%s\"\n", file.c_str());
        ++failures;
    }

    void modeMalformed(const std::string &file) {
        for (const SMalformed &m : kMalformed)
            if (file == m.file) {
                expectMalformed(m);
                return;
            }
        fprintf(stderr, "test_arrays_fixed: no malformed case \"%s\"\n", file.c_str());
        ++failures;
    }

    void modeDefaultFixed() {
        modeMalformed("default_assign");
        modeMalformed("default_arraylength");
        SResult ok = compileFile(probeSource("shaders/array_default_ok.sl2"), OR_RSLC_LANGUAGE_RSL2);
        EXPECT_MSG(ok.status == OR_STATUS_OK && ok.haveObject, "an ordinary fixed-array read in a default's function: %s", ok.describe().c_str());
    }

    const char *const kRsl1Source =
        "surface s()\n"                      // 1
        "{\n"                                // 2
        "    uniform float a[2] = {1, 2};\n" // 3
        "    uniform float b[2];\n"          // 4
        "    b = a;\n"                       // 5
        "    if (a == b)\n"                  // 6
        "        Ci = color(1, 0, 0);\n"
        "    else\n"
        "        Ci = color(0, 1, 0);\n"
        "    Oi = 1;\n"
        "}\n";

    void modeRsl1Compare() {
        const std::string text = kRsl1Source;
        SResult a = compileText("rsl1.sl", text, OR_RSLC_LANGUAGE_AUTO);
        SResult one = compileText("rsl1.sl", text, OR_RSLC_LANGUAGE_RSL1);
        SResult two = compileText("rsl1.sl", text, OR_RSLC_LANGUAGE_RSL2);
        EXPECT_MSG(a.status == OR_STATUS_OK && a.haveObject, "auto: %s", a.describe().c_str());
        EXPECT_MSG(one.status == OR_STATUS_OK && one.haveObject, "-std=rsl1: %s", one.describe().c_str());
        EXPECT_MSG(two.status == OR_STATUS_OK && two.haveObject, "-std=rsl2: %s", two.describe().c_str());
        EXPECT_MSG(a.object == one.object, "auto and -std=rsl1 differ");
        // GitHub #405: the statements mean the same at every level, so the three objects are one, with marker 2.0 and no warning
        for (const SResult *r : {&a, &one, &two})
            EXPECT_MSG(r->count(OR_RSLC_SEVERITY_WARNING) == 0, "%zu warnings, want none: %s", r->count(OR_RSLC_SEVERITY_WARNING), r->describe().c_str());
        EXPECT_MSG(stamped(a.object) && stamped(one.object), "RSL 1: the object does not say 2.0");
        EXPECT_MSG(countOpcodes(parse(a.object).code, "acopyf") == 1 && countOpcodes(parse(a.object).code, "acmpf") == 1, "RSL 1: acopyf %zu, acmpf %zu, want 1 and 1", countOpcodes(parse(a.object).code, "acopyf"), countOpcodes(parse(a.object).code, "acmpf"));
        // -std=rsl2: the statements are layer-1 uses (language.md section 1)
        EXPECT_MSG(stamped(two.object), "-std=rsl2: not stamped");
        EXPECT_MSG(two.object == a.object, "-std=rsl2 gives other bytes than auto");
        EXPECT_MSG(countOpcodes(parse(two.object).code, "acopyf") == 1 && countOpcodes(parse(two.object).code, "acmpf") == 1, "-std=rsl2: acopyf %zu, acmpf %zu, want 1 and 1", countOpcodes(parse(two.object).code, "acopyf"), countOpcodes(parse(two.object).code, "acmpf"));
    }

    std::vector<std::string> shaderSources() {
        std::vector<std::string> paths;
        for (const char *var : {"SHIPPED_SRC_DIR", "PROBE_SRC_DIR"}) {
            const std::string dir = envOrDie(var);
            std::vector<std::string> names;
            if (DIR *d = opendir(dir.c_str())) {
                while (dirent *e = readdir(d)) {
                    const std::string n = e->d_name;
                    if (n.size() > 3 && n.compare(n.size() - 3, 3, ".sl") == 0)
                        names.push_back(n);
                }
                closedir(d);
            }
            std::sort(names.begin(), names.end());
            for (const std::string &n : names)
                paths.push_back(dir + "/" + n);
        }
        return paths;
    }

    // GitHub #405: none of the 138 shaders uses a construct beyond RISpec 3.2, so each compiles at `auto` to an object that says 1.0, with the
    // format version of every object, no whole-array or checked-access opcode and no warning (the bytes themselves are pinned by Compiler_Bytes137)
    void modeRsl1Plain() {
        const auto sources = shaderSources();
        EXPECT_MSG(sources.size() == 138, "%zu shaders", sources.size());
        size_t bad = 0;
        for (const std::string &path : sources) {
            SResult r = compileFile(path, OR_RSLC_LANGUAGE_AUTO);
            if (r.status != OR_STATUS_OK || !r.haveObject) {
                ++bad;
                fprintf(stderr, "FAIL: %s does not compile: %s\n", path.c_str(), r.describe().c_str());
                continue;
            }
            if (r.object.compare(0, 29, "#!version 2.1.0\n#!format 1.0\n") != 0) {
                ++bad;
                fprintf(stderr, "FAIL: %s does not begin with the 2.1.0 and 1.0 lines\n", path.c_str());
            }
            const SObject o = parse(r.object);
            if (countOpcodes(o.code, "acopy") + countOpcodes(o.code, "acmp") + countOpcodes(o.code, "chk") != 0) {
                ++bad;
                fprintf(stderr, "FAIL: %s has a layer-1 opcode\n", path.c_str());
            }
            if (r.count(OR_RSLC_SEVERITY_WARNING) != 0 && contains(r.describe(), "first element")) {
                ++bad;
                fprintf(stderr, "FAIL: %s raises a first-element warning\n", path.c_str());
            }
        }
        EXPECT_MSG(bad == 0, "%zu shaders", bad);
    }

    void modeSame138(const std::string &fmt) {
        const OrRslcFormat format = fmt == "slo" ? OR_RSLC_FORMAT_SLO : OR_RSLC_FORMAT_RSLO;
        if (format == OR_RSLC_FORMAT_SLO) {
            OrRslcCapabilities caps{};
            caps.structSize = sizeof(caps);
            if (orRslcCapabilities(&caps) != OR_STATUS_OK || (caps.formats & (1u << OR_RSLC_FORMAT_SLO)) == 0) {
                printf("no JIT in this build: skipped\n");
                exit(77);
            }
        }
        const auto sources = shaderSources();
        EXPECT_MSG(sources.size() == 138, "%zu shaders", sources.size());
        size_t different = 0;
        for (const std::string &path : sources) {
            SResult a = compileFile(path, OR_RSLC_LANGUAGE_AUTO, format);
            SResult b = compileFile(path, OR_RSLC_LANGUAGE_RSL2, format);
            if (!a.haveObject || !b.haveObject || a.status != OR_STATUS_OK || b.status != OR_STATUS_OK) {
                fprintf(stderr, "FAIL: %s: auto: %s / -std=rsl2: %s\n", path.c_str(), a.describe().c_str(), b.describe().c_str());
                ++failures;
                continue;
            }
            if (a.object != b.object) {
                ++different;
                fprintf(stderr, "FAIL: %s: -std=rsl2 gives other bytes than auto\n", path.c_str());
            }
            if (format == OR_RSLC_FORMAT_RSLO && stamped(b.object)) {
                ++different;
                fprintf(stderr, "FAIL: %s: -std=rsl2 stamped an RSL 1 shader\n", path.c_str());
            }
        }
        EXPECT_MSG(different == 0, "%zu shaders differ", different);
    }

    void modeNames() {
        // user functions, and variables, a formal and a shader parameter, named like the six builtins: ordinary at every level, the same bytes
        for (const char *file : {"shaders/names_function.sl2", "shaders/names_variable.sl2"}) {
            const std::string src = probeSource(file);
            SResult a = compileFile(src, OR_RSLC_LANGUAGE_AUTO);
            SResult one = compileFile(src, OR_RSLC_LANGUAGE_RSL1);
            SResult two = compileFile(src, OR_RSLC_LANGUAGE_RSL2);
            EXPECT_MSG(a.status == OR_STATUS_OK && one.status == OR_STATUS_OK && two.status == OR_STATUS_OK, "%s: auto: %s / rsl1: %s / rsl2: %s", file, a.describe().c_str(), one.describe().c_str(), two.describe().c_str());
            EXPECT_MSG(a.object == one.object && a.object == two.object, "%s: the three levels give different bytes", file);
            EXPECT_MSG(!stamped(a.object) && !stamped(two.object), "%s: stamped", file);
            EXPECT_MSG(a.count(OR_RSLC_SEVERITY_WARNING) == 0, "%s: a warning: %s", file, a.describe().c_str());
        }
        // the RSL 1 call of arraylength with no user function: the existing error and the hint; with -std=rsl2 it compiles (and is a layer-1 use)
        const std::string hint = probeSource("malformed/names_hint.sl2");
        SResult a = compileFile(hint, OR_RSLC_LANGUAGE_AUTO);
        EXPECT_MSG(a.status == OR_STATUS_ERROR && !a.haveObject, "auto: %s", a.describe().c_str());
        bool notFound = false, hinted = false;
        for (const SRecord &rec : a.records) {
            notFound |= rec.severity == OR_RSLC_SEVERITY_ERROR && contains(rec.message, "Function \"arraylength\" is not found") && rec.line == 6;
            hinted |= contains(rec.message, "\"arraylength\" is an RSL 2.0 builtin: compile with -std=rsl2") && rec.line == 6;
        }
        EXPECT_MSG(notFound, "no 'not found' error at line 6: %s", a.describe().c_str());
        EXPECT_MSG(hinted, "no hint at line 6: %s", a.describe().c_str());
        SResult two = compileFile(hint, OR_RSLC_LANGUAGE_RSL2);
        EXPECT_MSG(two.status == OR_STATUS_OK && two.haveObject, "-std=rsl2: %s", two.describe().c_str());
        EXPECT_MSG(stamped(two.object), "-std=rsl2: a call of a layer-1 builtin is a layer-1 use (language.md section 1), the object is not stamped");
    }

} // namespace

int main(int argc, char **argv) {
    if (argc < 2) {
        fprintf(stderr, "usage: %s <mode> [argument]\n", argv[0]);
        return 2;
    }
    const std::string mode = argv[1];
    const std::string arg = argc > 2 ? argv[2] : "";
    if (mode == "copy_compile")
        modeCopyCompile();
    else if (mode == "compare_ops")
        modeCompareOps();
    else if (mode == "checked_ops")
        modeCheckedOps();
    else if (mode == "length_fixed")
        modeLengthFixed();
    else if (mode == "malformed")
        modeMalformed(arg);
    else if (mode == "mixed")
        modeMixed(arg);
    else if (mode == "default_fixed")
        modeDefaultFixed();
    else if (mode == "rsl1compare")
        modeRsl1Compare();
    else if (mode == "rsl1plain")
        modeRsl1Plain();
    else if (mode == "same138")
        modeSame138(arg);
    else if (mode == "names")
        modeNames();
    else {
        fprintf(stderr, "unknown mode %s\n", mode.c_str());
        return 2;
    }
    if (failures != 0) {
        fprintf(stderr, "%d failure(s)\n", failures);
        return 1;
    }
    printf("%s: ok\n", mode.c_str());
    return 0;
}
