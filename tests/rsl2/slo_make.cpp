/**
 * tests/rsl2/slo_make.cpp
 *
 * Spec 044, Phase 3: builds the three .slo modules of Rsl2_FormatVersions_Shade_Slo into a directory (argv[1]): l0_ok (2.0.0, no language), l1_ok (2.3.0,
 * the marker node and a resizable variable), v22_format (2.2.0 with the marker node, which a 2.2.0 module must not have), l1_nomarker (2.3.0 with a resizable variable and no marker) and l1_format3 (2.3.0 whose marker says 3.0). Each is the real output of
 * `oshader --jit` with its named metadata edited (slo_builder.h). It is a separate program because the consumer links libRSLShade, which has its own
 * copy of LLVM.
 */

#include <cstdio>
#include <string>

#include "slo_builder.h"

int main(int argc, char **argv) {
    if (argc != 2) {
        fprintf(stderr, "usage: rsl2_slo_make <directory>\n");
        return 2;
    }
    using namespace rsl2fmt;
    const std::string dir = argv[1];
    SSloSpec plain; // a module of before GitHub #405: 2.0.0 and no marker node
    plain.minor = 0;
    plain.noMarker = true;
    SSloSpec l1;
    l1.minor = 3;
    l1.formatNode = "2.0";
    l1.resizableVar = true;
    SSloSpec old;
    old.minor = 2;
    old.formatNode = "2.0";
    SSloSpec nomarker;
    nomarker.minor = 3;
    nomarker.noMarker = true;
    nomarker.resizableVar = true;
    SSloSpec three;
    three.minor = 3;
    three.formatNode = "3.0";
    if (buildSlo(dir, "l1_nomarker", nomarker).empty() || buildSlo(dir, "l1_format3", three).empty() || buildSlo(dir, "l0_ok", plain).empty() || buildSlo(dir, "l1_ok", l1).empty() || buildSlo(dir, "v22_format", old).empty()) {
        fprintf(stderr, "oshader --jit could not build the modules (OSHADER_BIN)\n");
        return 1;
    }
    return 0;
}
