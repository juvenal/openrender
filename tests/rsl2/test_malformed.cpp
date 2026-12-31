/**
 * tests/rsl2/test_malformed.cpp
 *
 * Spec 044, Phase 6 (T078): the malformed sources of the struct rows of contracts/diagnostics.md, one ctest entry per source
 * (Rsl2_Malformed_<name>, label rsl2;rsl2_structs). Each source is compiled in process through the public API with -std=rsl2 and must give:
 *   kError          status ERROR, no object, exactly one error record, with the message (a substring) at the line of the table, in the file itself
 *   kRefusal        status UNSUPPORTED, category `language`, no object, exactly one record (diagnostics.md section 1: the five constructs of spec 045, a struct
 *                   member function, `struct B : A`, `this`, `::` and `private`; maintainer ruling, 2026-12-24)
 * and the process is still alive when the compile returns (FR-023: reaching the end of the program is that check). Later phases add rows to the table
 * (Phase 7: the five rows of functions; Phase 8: the three rows of arrays of structs, at the end); the array rows of Phase 4 stay in test_arrays_fixed.cpp.
 *
 * Phase 9 (resizable arrays) adds the rows of the varying-region check, of the length errors and of the formals, and the kind kCompiles for the twins that must compile.
 *
 * Usage: test_rsl2_malformed <name>
 */

#include "api_compile.h"

using namespace apic;

namespace {

    enum EKind { kError, kRefusal, kCompiles };

    struct SMalformed {
            const char *file;
            uint32_t line;
            const char *message; // a substring of the record's message
            EKind kind;   // (kCompiles: the source compiles, status OK, an object and no record; line and message are not read)
            const char *also;   // nullptr, or a second substring the same message must hold (the place of the first definition)
    };

    const SMalformed kTable[] = {
        {"struct_storage_uniform", 6, "a struct variable has no storage of its own: \"s\" (declare the members \"varying\")", kError, nullptr},
        {"struct_storage_varying", 6, "a struct variable has no storage of its own: \"s\" (declare the members \"varying\")", kError, nullptr},
        {"struct_storage_member", 7, "Can not assign to uniform variable s->a", kError, nullptr},
        {"struct_default_none", 3, "struct member \"a\" needs a default value", kError, nullptr},
        {"struct_default_var", 6, "the default of struct member \"a\" must be a constant", kError, nullptr},
        {"struct_default_call", 3, "the default of struct member \"a\" must be a constant", kError, nullptr},
        {"struct_default_nested", 4, "struct member \"s\" takes its default from struct \"S\"", kError, nullptr},
        {"struct_default_array_length", 3, "the default of struct member \"a\" has 2 values; it needs 3", kError, nullptr},
        {"struct_member_twice", 3, "struct \"T\" has two members named \"a\"", kError, nullptr},
        {"struct_ctor_unknown", 6, "struct \"S\" has no member \"zz\"", kError, nullptr},
        {"struct_ctor_twice", 6, "member \"a\" is given twice in \"S(...)\"", kError, nullptr},
        {"struct_ctor_name_variable", 7, "\"S(...)\" takes pairs of a member name in quotes and a value", kError, nullptr},
        {"struct_ctor_odd", 6, "\"S(...)\" takes pairs of a member name in quotes and a value", kError, nullptr},
        {"struct_ctor_varying", 6, "Can not assign to uniform variable", kError, nullptr},
        {"struct_scope_different", 4, "struct \"S\" is already defined differently at ", kError, "struct_scope_different.sl2(3)"},
        {"struct_scope_function_first", 4, "\"S\" is already the name of a function", kError, nullptr},
        {"struct_scope_struct_first", 4, "\"S\" is already the name of a struct", kError, nullptr},
        {"struct_scope_builtin_noise", 3, "\"noise\" is already the name of a function", kError, nullptr},
        {"struct_scope_builtin_push", 3, "\"push\" is already the name of a function", kError, nullptr},
        {"struct_scope_before", 5, "\"S\" is not a type; a struct must be defined before it is used", kError, nullptr},
        {"struct_scope_outside", 11, "\"L\" is not a type; a struct must be defined before it is used", kError, nullptr},
        {"struct_arrow_unknown", 7, "struct \"S\" has no member \"zz\"", kError, nullptr},
        {"struct_arrow_nonstruct", 6, "\"->\" needs a struct: \"x\" is a float", kError, nullptr},
        {"struct_assign_type", 8, "cannot assign float to \"s\" of type struct \"S\"", kError, nullptr},
        {"struct_compare_types", 10, "cannot compare struct \"S\" with", kError, nullptr},
        {"struct_compare_plus", 9, "struct \"S\" cannot be used with \"+\"", kError, nullptr},
        {"struct_compare_cond", 9, "struct \"S\" cannot be used with \"?:\"", kError, nullptr},
        {"struct_recursive_member", 3, "struct \"A\" contains itself: A->a (A)", kError, nullptr},
        {"struct_recursive_array", 3, "struct \"A\" contains itself: A->a (A)", kError, nullptr},
        {"struct_refusal_method", 3, "not supported by this library version yet: a struct member function (planned for spec 045)", kRefusal, nullptr},
        {"struct_refusal_inherit", 4, "not supported by this library version yet: struct inheritance (planned for spec 045)", kRefusal, nullptr},
        {"struct_refusal_this", 6, "not supported by this library version yet: \"this\" (planned for spec 045)", kRefusal, nullptr},
        {"struct_refusal_scope", 6, "not supported by this library version yet: scope resolution (planned for spec 045)", kRefusal, nullptr},
        {"struct_refusal_private", 3, "not supported by this library version yet: a private struct member (planned for spec 045)", kRefusal, nullptr},
        {"struct_param", 4, "a shader parameter cannot be a struct: \"s\"", kError, nullptr},
        {"struct_param_output", 4, "a shader parameter cannot be a struct: \"s\"", kError, nullptr},
        {"struct_resizable_member", 3, "a struct member cannot be a resizable array: \"a\"", kError, nullptr},
        {"struct_list_for_struct", 6, "a struct variable cannot be initialised with a list: \"s\"", kError, nullptr},
        {"struct_no_member", 3, "struct \"E\" has no member", kError, nullptr},
        {"struct_extern_type", 7, "extern \"s\" is not a struct \"T\" in the enclosing function", kError, nullptr},
        // Phase 7 (functions): the storage rule for a return and a formal, a write to a formal that is not `output`, a whole struct given to a builtin
        {"struct_storage_return", 4, "a struct variable has no storage of its own: \"f\" (declare the members \"varying\")", kError, nullptr},
        {"struct_storage_formal", 4, "a struct variable has no storage of its own: \"p\" (declare the members \"varying\")", kError, nullptr},
        {"struct_formal_write", 7, "Can not assign to rdonly p->a", kError, nullptr},
        {"struct_builtin_arg", 8, "struct \"S\" cannot be used with \"sin\"", kError, nullptr},
        {"struct_builtin_message", 7, "struct \"S\" cannot be used with \"displacement\"", kError, nullptr},
        // Phase 8 (arrays of structs): a list of the wrong length, an element of the list that is not a call of S, a varying value for a uniform member of an element
        {"struct_array_list2", 6, "the initialiser of \"b\" needs 1 or 3 calls of \"S(...)\"", kError, nullptr},
        {"struct_array_notctor", 7, "the initialiser of \"b\" needs 1 or 3 calls of \"S(...)\"", kError, nullptr},
        {"struct_array_uniform_write", 7, "Can not assign to uniform variable a[i]->k", kError, nullptr},
        // Phase 8, texts added by the maintainer (2026-12-26): a whole array of structs where an element or a struct is needed, and the zero length
        {"struct_array_member_arrow", 6, "\"->\" needs a struct: \"a\" is an array of structs", kError, nullptr},
        {"struct_array_whole_member", 6, "a whole array cannot be used with \"->\": \"a[0]->b\"", kError, nullptr},
        {"struct_array_whole_arg", 7, "a whole array cannot be used with \"f\": \"a\"", kError, nullptr},
        {"struct_array_compare_struct", 7, "cannot compare an array of struct \"S\" with struct \"S\"", kError, nullptr},
        {"struct_array_assign_to_array", 7, "cannot assign struct \"S\" to \"a\" of type array of struct \"S\"", kError, nullptr},
        {"struct_array_assign_to_struct", 7, "cannot assign an array of struct \"S\" to \"c\" of type struct \"S\"", kError, nullptr},
        {"struct_array_zero_length", 6, "Array size for \"d\" is invalid (0)", kError, nullptr},
        // Phase 9 (resizable arrays): the varying-region check (FR-013, language section 7) and the other compile errors of a resizable array. A row of kind kCompiles is
        // the twin that must compile: the same construct where the region is uniform, or the array is declared inside it (M3)
        {"varying_if", 6, "\"push\" on \"a\" is under a varying condition; the length of an array is uniform (declare the loop counter or the condition \"uniform\")", kError, nullptr},
        {"varying_for", 7, "\"push\" on \"a\" is under a varying condition; the length of an array is uniform (declare the loop counter or the condition \"uniform\")", kError, nullptr},
        {"varying_while", 7, "\"push\" on \"a\" is under a varying condition; the length of an array is uniform (declare the loop counter or the condition \"uniform\")", kError, nullptr},
        {"varying_break", 9, "\"push\" on \"a\" is under a varying condition; the length of an array is uniform (declare the loop counter or the condition \"uniform\")", kError, nullptr},
        {"varying_illuminance", 7, "\"pop\" on \"a\" is under a varying condition; the length of an array is uniform (declare the loop counter or the condition \"uniform\")", kError, nullptr},
        {"varying_gather", 7, "\"resize\" on \"a\" is under a varying condition; the length of an array is uniform (declare the loop counter or the condition \"uniform\")", kError, nullptr},
        {"varying_gather_else", 9, "\"reserve\" on \"a\" is under a varying condition; the length of an array is uniform (declare the loop counter or the condition \"uniform\")", kError, nullptr},
        {"varying_assign", 7, "\"=\" on \"a\" is under a varying condition; the length of an array is uniform (declare the loop counter or the condition \"uniform\")", kError, nullptr},
        {"varying_function", 4, "\"push\" on \"v\" is under a varying condition; the length of an array is uniform (declare the loop counter or the condition \"uniform\")", kError, nullptr},
        {"varying_formal", 4, "\"push\" on \"w\" is under a varying condition; the length of an array is uniform (declare the loop counter or the condition \"uniform\")", kError, nullptr},
        {"varying_extern", 5, "\"push\" on \"a\" is under a varying condition; the length of an array is uniform (declare the loop counter or the condition \"uniform\")", kError, nullptr},
        {"varying_local_function", 6, "\"push\" on \"b\" is under a varying condition; the length of an array is uniform (declare the loop counter or the condition \"uniform\")", kError, nullptr},
        {"computed_varying", 4, "the length of \"a\" must be uniform", kError, nullptr},
        {"length_constant", 4, "Array size for \"a\" is invalid (0)", kError, nullptr},
        {"length_constant_negative", 4, "Array size for \"a\" is invalid (-1)", kError, nullptr},
        {"resize_constant_negative", 5, "the length -1 given to \"resize\" is below 0", kError, nullptr},
        {"resize_fixed", 9, "\"resize\" needs a resizable array; \"f\" has the fixed length 3", kError, nullptr},
        {"resize_fixed_push", 9, "\"push\" needs a resizable array; \"f\" has the fixed length 3", kError, nullptr},
        {"fixed_formal_resizable", 8, "\"f\" takes an array of fixed length; \"a\" is resizable", kError, nullptr},
        {"spline_resizable", 9, "\"spline\" does not take a resizable array: \"a\"", kError, nullptr},
        {"message_resizable", 5, "\"surface\" does not take a resizable array: \"a\"", kError, nullptr},
        {"twin_uniform_if", 0, "", kCompiles, nullptr},
        {"twin_uniform_for", 0, "", kCompiles, nullptr},
        {"twin_uniform_while", 0, "", kCompiles, nullptr},
        {"twin_declared_inside", 0, "", kCompiles, nullptr},
        {"twin_local_function_varying_if", 0, "", kCompiles, nullptr},
        {"twin_local_function_illuminance", 0, "", kCompiles, nullptr},
        // Phase 11 (arrays of structs with a computed length, resizable arrays of structs): the compile errors of the contract that no test pinned (a member default of
        // another type, == between arrays of different element types with no second error, "arraylength" of a non-array, a struct or a resizable array in the computation of a
        // parameter's default) and the rows of the new constructs, with the texts that exist for a basic type or an array of structs
        {"struct_default_type", 3, "the default of struct member \"a\" is not of the type of the member", kError, nullptr},
        {"array_compare_type", 8, "cannot compare array \"a\" of type float with \"b\" of type color", kError, nullptr},
        {"array_needs_array", 5, "\"arraylength\" needs an array", kError, nullptr},
        {"default_struct", 5, "a struct cannot be used while the default of a shader parameter is computed", kError, nullptr},
        {"default_resizable", 4, "a resizable array cannot be used while the default of a shader parameter is computed", kError, nullptr},
        {"struct_resizable_varying_push", 8, "\"push\" on \"a\" is under a varying condition; the length of an array is uniform (declare the loop counter or the condition \"uniform\")", kError, nullptr},
        {"struct_resizable_varying_resize", 7, "\"resize\" on \"a\" is under a varying condition; the length of an array is uniform (declare the loop counter or the condition \"uniform\")", kError, nullptr},
        {"struct_resizable_varying_assign", 8, "\"=\" on \"a\" is under a varying condition; the length of an array is uniform (declare the loop counter or the condition \"uniform\")", kError, nullptr},
        {"struct_resizable_computed_varying", 5, "the length of \"a\" must be uniform", kError, nullptr},
        {"struct_resizable_resize_fixed", 6, "\"resize\" needs a resizable array; \"a\" has the fixed length 3", kError, nullptr},
        {"struct_resizable_resize_negative", 6, "the length -1 given to \"resize\" is below 0", kError, nullptr},
        {"struct_resizable_assign_to_array", 7, "cannot assign struct \"S\" to \"a\" of type array of struct \"S\"", kError, nullptr},
        {"struct_resizable_assign_to_struct", 7, "cannot assign an array of struct \"S\" to \"s\" of type struct \"S\"", kError, nullptr},
        {"struct_resizable_compare_struct", 8, "cannot compare an array of struct \"S\" with struct \"S\"", kError, nullptr},
        {"struct_resizable_member_arrow", 6, "\"->\" needs a struct: \"a\" is an array of structs", kError, nullptr},
        {"struct_resizable_whole_arg", 7, "a whole array cannot be used with \"f\": \"a\"", kError, nullptr},
        // GitHub #511: a whole array as the output of a gather() (the header's closing parenthesis is on line 7)
        {"gather_whole_array", 7, "a whole array cannot be used with \"gather\": \"ca\"", kError, nullptr},
        {"struct_resizable_list_notctor", 6, "the initialiser of \"a\" needs calls of \"S(...)\"", kError, nullptr},
        {"twin_struct_resizable", 0, "", kCompiles, nullptr},
    };

    void runCompiles(const SMalformed &m) {
        SResult r = compileFile(probeSource(std::string("malformed/") + m.file + ".sl2"), OR_RSLC_LANGUAGE_RSL2);
        EXPECT_MSG(r.status == OR_STATUS_OK && r.haveObject && r.count(OR_RSLC_SEVERITY_ERROR) == 0, "%s: status %d, object %d (%s)", m.file, (int)r.status, (int)r.haveObject, r.describe().c_str());
    }

    void run(const SMalformed &m) {
        if (m.kind == kCompiles)
            return runCompiles(m);
        SResult r = compileFile(probeSource(std::string("malformed/") + m.file + ".sl2"), OR_RSLC_LANGUAGE_RSL2);
        const OrStatus want = m.kind == kRefusal ? OR_STATUS_UNSUPPORTED : OR_STATUS_ERROR;
        EXPECT_MSG(r.status == want && !r.haveObject, "%s: status %d (want %d), object %d (%s)", m.file, (int)r.status, (int)want, (int)r.haveObject, r.describe().c_str());
        EXPECT_MSG(r.count(OR_RSLC_SEVERITY_ERROR) == 1, "%s: %zu error records (%s)", m.file, r.count(OR_RSLC_SEVERITY_ERROR), r.describe().c_str());
        if (m.kind == kRefusal)
            EXPECT_MSG(r.records.size() == 1, "%s: %zu records, want exactly one (%s)", m.file, r.records.size(), r.describe().c_str());
        bool found = false, language = false;
        for (const SRecord &rec : r.records)
            if (rec.severity == OR_RSLC_SEVERITY_ERROR && contains(rec.message, m.message) && (m.also == nullptr || contains(rec.message, m.also)) && rec.line == m.line && contains(rec.source, std::string(m.file) + ".sl2")) {
                found = true;
                language = rec.category == OR_RSLC_CATEGORY_LANGUAGE;
            }
        EXPECT_MSG(found, "%s: no error '%s' at line %u in the file; got: %s", m.file, m.message, m.line, r.describe().c_str());
        if (m.kind != kError)
            EXPECT_MSG(language, "%s: the record is not of category language", m.file);
    }

    // Phase 10 (T139): the twin of a Phase 9 row through the `.slo` pipeline. The front end and the shared passes (uniform lifting among them: R10) run before the
    // JIT, so the records of a source that does not compile are the same in both formats: same status, no object, and every record equal in severity, category,
    // file, line and text. The 13 rows: the 12 varying-region rows and the constant length
    bool hasSloTwin(const char *file) {
        const std::string f = file;
        return f.compare(0, 8, "varying_") == 0 || f == "length_constant";
    }

    void runSlo(const SMalformed &m) {
        const std::string path = probeSource(std::string("malformed/") + m.file + ".sl2");
        SResult a = compileFile(path, OR_RSLC_LANGUAGE_RSL2);
        SResult b = compileFile(path, OR_RSLC_LANGUAGE_RSL2, OR_RSLC_FORMAT_SLO);
        EXPECT_MSG(a.status == OR_STATUS_ERROR && !a.haveObject, "%s (.rslo): %s", m.file, a.describe().c_str());
        EXPECT_MSG(b.status == a.status && !b.haveObject, "%s (.slo): status %d (the .rslo gives %d), object %d (%s)", m.file, (int)b.status, (int)a.status, (int)b.haveObject, b.describe().c_str());
        EXPECT_MSG(a.records.size() == b.records.size(), "%s: %zu records in the .rslo, %zu in the .slo (%s | %s)", m.file, a.records.size(), b.records.size(), a.describe().c_str(), b.describe().c_str());
        for (size_t i = 0; i < a.records.size() && i < b.records.size(); ++i) {
            const SRecord &x = a.records[i], &y = b.records[i];
            EXPECT_MSG(x.severity == y.severity && x.category == y.category && x.source == y.source && x.line == y.line && x.message == y.message,
                       "%s: record %zu differs: .rslo '%s(%u) %s' against .slo '%s(%u) %s'", m.file, i, x.source.c_str(), x.line, x.message.c_str(), y.source.c_str(), y.line, y.message.c_str());
        }
    }

} // namespace

int main(int argc, char **argv) {
    if (argc < 2) {
        fprintf(stderr, "usage: %s <name> [slo]\n", argv[0]);
        return 2;
    }
    const std::string name = argv[1];
    const bool slo = argc > 2 && std::string(argv[2]) == "slo";
    for (const SMalformed &m : kTable)
        if (name == m.file) {
            if (slo) {
                if (!hasSloTwin(m.file)) {
                    fprintf(stderr, "test_rsl2_malformed: \"%s\" has no .slo twin\n", m.file);
                    return 2;
                }
                runSlo(m);
            }
            else
                run(m);
            if (failures != 0) {
                fprintf(stderr, "%d failure(s)\n", failures);
                return 1;
            }
            printf("%s: ok\n", m.file);
            return 0;
        }
    fprintf(stderr, "test_rsl2_malformed: no case \"%s\"\n", name.c_str());
    return 2;
}
