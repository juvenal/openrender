/**
 * api/session.cpp
 *
 * Spec 043, Phase 1: the one exported function of libRSLCompile so far, a STUB. The public header (RSLCompile.h), the session and the
 * rest of the C API arrive in Phase 2, which replaces this file's content; until then the export list (exports.txt) must hold at
 * least one symbol so that Compiler_SymbolTable's "exports only orRslc*, and not nothing" rule holds from this phase on.
 */
#include <cstdint>

#include "orplugin.h"

// The compiler API's version (1.0.0, FR-009); the final declaration is in RSLCompile.h
OR_EXTERN_C OR_VISIBLE uint32_t orRslcApiVersion(void);

OR_EXTERN_C OR_VISIBLE uint32_t orRslcApiVersion(void) {
    return OR_ABI_VERSION(1, 0, 0);
}
