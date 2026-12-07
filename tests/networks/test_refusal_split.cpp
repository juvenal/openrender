/*
 * Spec 034, Phase 3 (T041), labels networks, scene_interface: the split of a parameter list into literals and references and the refusals it makes
 * (contracts/reference-parameters.md "Split", rows 1 to 5, O-5; contracts/pattern-statement.md steps 2 and 3). The same malformed reference is given to
 * all four statements that take one (Pattern, Surface, Displacement, Bxdf); each case asserts the diagnostic, that the previous binding is unchanged and
 * that the instance keys of the following statements are those of a run that read nothing. One program, one section per ctest (argv[1]).
 *
 *   Type            Network_Refusal_Split_Type         row 1: a type outside float, color, point, vector, normal, matrix (CODE_BADTOKEN)
 *   Array           Network_Refusal_Split_Array        row 2: an array
 *   OneString       Network_Refusal_Split_OneString    row 3: a value that is not exactly one string (two strings, a number): refused by the RIB reader,
 *                                                      which is the only layer that knows how many values a parameter was given
 *   Form            Network_Refusal_Split_Form         row 4: no colon, an empty handle, an empty output (split at the last colon)
 *   Twice           Network_Refusal_Split_Twice        row 5 and O-5: the same parameter as two references, or as a reference and a literal
 *   EmptyHandle     Network_Refusal_EmptyHandle        Pattern "x" "" (the handle could never be named)
 *   BadHandle       Network_Refusal_BadHandle          F3: a handle that is not a valid name (white space, a type keyword): the statement
 *                                                      `Pattern "checker" "float frequency" [8]` reaches the core as the handle "float frequency"
 *   MissingName     Network_Refusal_MissingName        Pattern "" "h"
 *
 * Red on the starting code: the core ignores Pattern and does not look at a reference of the other three.
 */
#include "nw_support.h"

using namespace nwt;

namespace {

    struct Four {
            std::string pattern, surface, displacement, bxdf;
    };
    // The four statements, each with the parameter list `list(name)` (name is the consumer's own parameter)
    template <class F>
    Four four(F list) {
        return {"Pattern \"nw_scale\" \"n1\" " + list("x") + "\n", "Surface \"nw_surface_f\" " + list("Kd") + "\n", "Displacement \"nw_displace\" " + list("amount") + "\n",
                "Bxdf \"diffuse\" " + list("x") + "\n"};
    }
    // The prelude of every case: a node the references could name
    const char *kPrelude = "Pattern \"nw_s\" \"a\"\n";

    template <class F>
    void allFour(const char *what, F list, const std::string &fragment, int code = RIE_BADTOKEN) {
        const Four f = four(list);
        expectRefused((std::string(what) + " Pattern").c_str(), kPrelude, f.pattern, fragment, code, "n1");
        expectRefused((std::string(what) + " Surface").c_str(), kPrelude, f.surface, fragment, code);
        expectRefused((std::string(what) + " Displacement").c_str(), kPrelude, f.displacement, fragment, code);
        expectRefused((std::string(what) + " Bxdf").c_str(), kPrelude, f.bxdf, fragment, code);
    }

    void sectionType() {
        allFour("row 1", [](const std::string &n) { return "\"reference string " + n + "\" [\"a:f\"]"; }, "has type string; accepted: float, color, point, vector, normal, matrix");
        allFour("row 1 int", [](const std::string &n) { return "\"reference int " + n + "\" [\"a:f\"]"; }, "has type integer; accepted: float, color, point, vector, normal, matrix");
    }
    void sectionArray() {
        allFour("row 2", [](const std::string &n) { return "\"reference float[2] " + n + "\" [\"a:f\"]"; }, "is an array; arrays cannot be connected");
    }
    void sectionOneString() {
        allFour("row 3 two strings", [](const std::string &n) { return "\"reference float " + n + "\" [\"a:f\" \"b:g\"]"; }, "takes one string \"handle:output\"");
        allFour("row 3 a number", [](const std::string &n) { return "\"reference float " + n + "\" [1]"; }, "takes one string \"handle:output\"");
    }
    void sectionForm() {
        allFour("row 4 no colon", [](const std::string &n) { return "\"reference float " + n + "\" [\"nocolon\"]"; }, "\"nocolon\" is not of the form handle:output");
        allFour("row 4 empty handle", [](const std::string &n) { return "\"reference float " + n + "\" [\":f\"]"; }, "\":f\" is not of the form handle:output");
        allFour("row 4 empty output", [](const std::string &n) { return "\"reference float " + n + "\" [\"a:\"]"; }, "\"a:\" is not of the form handle:output");
    }
    void sectionTwice() {
        allFour("row 5 two references", [](const std::string &n) { return "\"reference float " + n + "\" [\"a:f\"] \"reference float " + n + "\" [\"a:f\"]"; }, "is given twice");
        allFour("row 5 reference and literal", [](const std::string &n) { return "\"uniform float " + n + "\" [1] \"reference float " + n + "\" [\"a:f\"]"; }, "is given twice");
        allFour("row 5 literal and reference", [](const std::string &n) { return "\"reference float " + n + "\" [\"a:f\"] \"uniform float " + n + "\" [1]"; }, "is given twice");
    }
    void sectionEmptyHandle() {
        expectRefused("empty handle", kPrelude, "Pattern \"nw_s\" \"\"\n", "the handle is empty", RIE_BADTOKEN);
    }
    void sectionBadHandle() {
        // F3 (maintainer decision): not a valid name = empty, white space, or a type keyword. One error, no node, no key.
        expectRefused("white space", kPrelude, "Pattern \"nw_s\" \"two words\"\n", "is not a valid name", RIE_BADTOKEN, "two words");
        expectRefused("type keyword", kPrelude, "Pattern \"nw_s\" \"color\"\n", "is not a valid name", RIE_BADTOKEN, "color");
        expectRefused("reference keyword", kPrelude, "Pattern \"nw_s\" \"reference\"\n", "is not a valid name", RIE_BADTOKEN, "reference");
        // the statement of Phase 2's finding: the second string is taken as the handle and `[8]` is a syntax error at the parser; the core refuses the handle
        // "float frequency" (white space, and it starts with a type keyword), so no node is defined under it and no key is taken
        const Run control = run(kPrelude, "", "float frequency");
        const Run r = run(kPrelude, "Pattern \"checker\" \"float frequency\" [8]\n", "float frequency");
        NW_CHECK(has(r.diag, "is not a valid name"));
        NW_CHECK(has(r.diag, "RIB Parse error")); // and the parser still reports the syntax error at [8]
        NW_CHECK(!r.handleDefined);
        NW_CHECK(r.nodes == control.nodes);
        NW_CHECK(r.nextKey == control.nextKey);
        // handles that are valid names, among them one that merely starts like a keyword and one with colons, define their node
        Session s;
        RiPattern("nw_s", "colorramp", RI_NULL);
        RiPattern("nw_s", "float_1", RI_NULL);
        RiPattern("nw_s", "a:b:c", RI_NULL);
        NW_CHECK(node("colorramp") != nullptr && node("float_1") != nullptr && node("a:b:c") != nullptr);
        NW_CHECK(diags().empty());
    }
    void sectionMissingName() {
        expectRefused("missing name", kPrelude, "Pattern \"\" \"h\"\n", "the shader name is missing", RIE_BADTOKEN, "h");
    }

} // namespace

int main(int argc, char **argv) {
    const std::string which = argc > 1 ? argv[1] : "";
    std::string name = "Network_Refusal_Split_" + which;
    if (which == "Type")
        sectionType();
    else if (which == "Array")
        sectionArray();
    else if (which == "OneString")
        sectionOneString();
    else if (which == "Form")
        sectionForm();
    else if (which == "Twice")
        sectionTwice();
    else if (which == "EmptyHandle") {
        sectionEmptyHandle();
        name = "Network_Refusal_EmptyHandle";
    }
    else if (which == "BadHandle") {
        sectionBadHandle();
        name = "Network_Refusal_BadHandle";
    }
    else if (which == "MissingName") {
        sectionMissingName();
        name = "Network_Refusal_MissingName";
    }
    else {
        std::printf("usage: test_refusal_split <Type|Array|OneString|Form|Twice|EmptyHandle|BadHandle|MissingName>\n");
        return 2;
    }
    if (failures() != 0) {
        std::printf("%s: FAILED (%d)\n", name.c_str(), failures());
        return 1;
    }
    std::printf("%s: ok\n", name.c_str());
    return 0;
}
