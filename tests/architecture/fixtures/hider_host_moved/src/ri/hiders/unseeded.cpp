// Fixture of HiderHost_MovedNames_Fixture: lines that must NOT be reported; the driver requires that this file has no VIOLATION line.
// A bare word in prose: commit the bucket, netClient, dispatchJob and sampleOrder are words here and not reads.
// CRenderer::worldToNDC is a member that stays, CRenderer::commitAll and CRenderer::pixelFilterKernels are other identifiers
// that begin with a moved name, and CRendererContext::commit is another class.
// An include of another header: #include "renderer_services.h"
#include "hiderHost.h"

const float *ndc() {
    return CRenderer::worldToNDC + CRendererContext::commit;
}
