/**
 * tests/shading_contract/nested_shadow_main.cpp
 *
 * The entry point of test_shading_contract_nested_shadow (spec 060, T025, GitHub #148): ShadingContract_NestedTransmission and
 * ShadingContract_NestedShadow, one argument each ("transmission" or "shadow"); the hidden "scene <name>" form renders one scene.
 */
int caseNestedShadow(int argc, char **argv);

int main(int argc, char **argv) {
    return caseNestedShadow(argc, argv);
}
