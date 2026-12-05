/**
 * tests/shading_contract/origin_classification_main.cpp
 *
 * The entry point of test_shading_contract_origin_classification (spec 058): the classify-only test of ShadingContract_OriginClassification. It
 * links no renderer; it is its own executable so that its compile failure on the starting tree (no BatchOrigin) does not hide the runtime red of
 * the other tests of the spec.
 */
#include "cases_029.h"

int main() {
    return caseOriginClassification();
}
