// Fixture of HiderFrame_MovedNames_Fixture: lines that must NOT be reported. `worldToNDC` is a member that stays in
// CRenderer and whose name begins with the moved name `world`; the driver requires that this file has no VIOLATION line.
#include "hiderFrameValue.h"

const float *ndc() {
    return CRenderer::worldToNDC;
}
