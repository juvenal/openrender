/* Spec 052, Phase 11 (US3; T146, T148): a C17 consumer of the INSTALLED RSLCompile.h and RSLShade.h. It compiles a shader from memory, loads it into a library
 * session, answers an attribute, a named coordinate system and a texture through the host table, runs a 16 x 16 grid and prints the results as text (one line per
 * point: Ci and Oi, %.9g, so equal bits are equal text). It writes no file (SC-001). It also checks the API-version behaviour (SC-010): the version it was built
 * against is accepted, one MINOR newer is accepted with a warning record, a different MAJOR is refused with OR_STATUS_VERSION.
 * usage: consume_c <rslo|slo> */
#include <RSLCompile.h>
#include <RSLShade.h>

#include <stdio.h>
#include <string.h>

static const char kSource[] =
    "surface consume_probe(string name = \"\";\n"
    "                      output varying float seen = 0;\n"
    "                      output varying point where = point(0, 0, 0);\n"
    "                      output varying color texel = color(0, 0, 0))\n"
    "{\n"
    "    float f = 0;\n"
    "    float ok = attribute(\"f\", f);\n"
    "    point q = transform(\"myspace\", \"current\", P);\n"
    "    color tx = texture(name, s, t);\n"
    "    seen = f;\n"
    "    where = q;\n"
    "    texel = tx;\n"
    "    Ci = tx * f + color(comp(q, 0), comp(q, 1), comp(q, 2));\n"
    "    Oi = color(1, 1, 1);\n"
    "    if (ok == 0)\n"
    "        Oi = color(0, 0, 0);\n"
    "}\n";

#define SIDE 16

static float g_attribute = 2.5f;

static void getAttribute(void *user, OrRslsScope scope, const char *name, OrRslsValueType expected, OrRslsValue *out) {
    (void)user;
    out->status = OR_RSLS_NOT_FOUND;
    if (scope == OR_RSLS_SCOPE_ATTRIBUTE && strcmp(name, "f") == 0) {
        if (expected != OR_RSLS_VALUE_FLOAT) {
            out->status = OR_RSLS_TYPE_MISMATCH;
            return;
        }
        out->status = OR_RSLS_FOUND;
        out->type = OR_RSLS_VALUE_FLOAT;
        out->count = 1;
        out->floats = &g_attribute;
    }
}

static void getMatrix(void *user, const char *name, OrRslsMatrixAnswer *out) {
    int i;
    (void)user;
    out->status = OR_RSLS_NOT_FOUND;
    if (strcmp(name, "myspace") != 0)
        return;
    /* scale by 2, translate by (1, 2, 3); column-major, with the inverse */
    memset(out->from, 0, sizeof out->from);
    memset(out->to, 0, sizeof out->to);
    for (i = 0; i < 3; ++i) {
        out->from[i * 5] = 2.0f;
        out->to[i * 5] = 0.5f;
    }
    out->from[15] = 1.0f;
    out->to[15] = 1.0f;
    out->from[12] = 1.0f;
    out->from[13] = 2.0f;
    out->from[14] = 3.0f;
    out->to[12] = -0.5f;
    out->to[13] = -1.0f;
    out->to[14] = -1.5f;
    out->hasShutterClose = 0;
    out->status = OR_RSLS_FOUND;
}

static int32_t describeImage(void *user, const char *name, OrRslsImageInfo *out) {
    (void)user;
    if (strcmp(name, "tex") != 0)
        return 0;
    out->width = 4;
    out->height = 4;
    out->channels = 3;
    out->sampleType = OR_RSLS_SAMPLE_U8;
    return 1;
}

static int32_t readImage(void *user, const char *name, void *dest, size_t rowStride) {
    unsigned x, y, c;
    unsigned char *rows = (unsigned char *)dest;
    (void)user;
    if (strcmp(name, "tex") != 0)
        return 0;
    for (y = 0; y < 4; ++y)
        for (x = 0; x < 4; ++x)
            for (c = 0; c < 3; ++c)
                rows[y * rowStride + x * 3 + c] = (unsigned char)(((x + 1) * 40 + (y + 1) * 20 + c * 30) % 256);
    return 1;
}

static int fail(const char *what) {
    fprintf(stderr, "consume_c: %s\n", what);
    return 1;
}

static float absf(float v) {
    return v < 0.0f ? -v : v;
}

/* The run must mean something: with the attribute not found, the texture's substitute and no "myspace" the reference and the installed run would agree on
 * nothing at all. So the program fails by itself unless, at EVERY point, Oi is 1 (the attribute "f" was found), the attribute's value arrived (2.5), the named
 * system's matrix was used (where = (2x + 1, 2y + 2, 5), hand computed from scale 2 and translation (1, 2, 3) of the point (x, y, 1)), Ci is the value the
 * shader's own formula gives from them, and the texture is the host's image and not the engine's substitute (a texel in [0, 1] that varies across the grid). */
static int verify(const float *ci, const float *oi, const float *seen, const float *where, const float *texel) {
    unsigned k, c;
    float lo = 2.0f, hi = -1.0f;
    for (k = 0; k < SIDE * SIDE; ++k) {
        const float x = (float)(k % SIDE) / (SIDE - 1), y = (float)(k / SIDE) / (SIDE - 1);
        const float expect[3] = {2.0f * x + 1.0f, 2.0f * y + 2.0f, 5.0f};
        if (oi[3 * k] != 1.0f || oi[3 * k + 1] != 1.0f || oi[3 * k + 2] != 1.0f)
            return fail("Oi is not 1: the host's attribute was not found");
        if (absf(seen[k] - 2.5f) > 1e-6f)
            return fail("the host's attribute value did not arrive (not 2.5)");
        for (c = 0; c < 3; ++c) {
            if (absf(where[3 * k + c] - expect[c]) > 1e-4f)
                return fail("the host's named matrix was not used (where is not (2x + 1, 2y + 2, 5))");
            if (texel[3 * k + c] < 0.0f || texel[3 * k + c] > 1.0f)
                return fail("a texel outside [0, 1]");
            if (absf(ci[3 * k + c] - (texel[3 * k + c] * 2.5f + where[3 * k + c])) > 1e-4f)
                return fail("Ci is not the shader's formula of the attribute, the matrix and the texel");
        }
        if (texel[3 * k] < lo)
            lo = texel[3 * k];
        if (texel[3 * k] > hi)
            hi = texel[3 * k];
    }
    if (hi - lo < 0.05f)
        return fail("the texel does not vary across the grid: the host's image was not used (the engine's substitute is constant)");
    return 0;
}

int main(int argc, char **argv) {
    OrRslcSessionDesc cdesc;
    OrRslcSession *compiler = NULL;
    OrRslcOptions options;
    OrRslcInput in;
    OrRslcOutput out;
    OrRslcResult *cr = NULL;
    const void *object = NULL;
    size_t objectSize = 0;
    OrRslsHostServices host;
    OrRslsSessionDesc desc;
    OrRslsSession *session = NULL, *probeSession = NULL;
    OrRslsShader *shader = NULL;
    OrRslsInstance *instance = NULL;
    OrRslsResult *r = NULL;
    OrRslsCapabilities caps;
    static float P[SIDE * SIDE * 3], Ci[SIDE * SIDE * 3], Oi[SIDE * SIDE * 3], Seen[SIDE * SIDE], Where[SIDE * SIDE * 3], Texel[SIDE * SIDE * 3];
    OrRslsOutput extra[3];
    OrRslsBatch batch;
    OrRslsOutputs outputs;
    OrRslsEvaluation what;
    const char *name = "tex";
    const char *ext;
    OrStatus st;
    unsigned i, j;

    if (argc < 2)
        return fail("usage: consume_c <rslo|slo>");
    ext = argv[1];
    memset(&options, 0, sizeof options);
    options.structSize = sizeof options;
    options.format = strcmp(ext, "slo") == 0 ? OR_RSLC_FORMAT_SLO : OR_RSLC_FORMAT_RSLO;

    /* the library's version and capabilities match the header */
    memset(&caps, 0, sizeof caps);
    caps.structSize = sizeof caps;
    if (orRslsApiVersion() != OR_RSLS_API_VERSION || orRslsCapabilities(&caps) != OR_STATUS_OK)
        return fail("the library's API version or capabilities do not match the header");
    if ((caps.formats & (unsigned)(options.format == OR_RSLC_FORMAT_SLO ? OR_RSLS_FORMAT_SLO : OR_RSLS_FORMAT_RSLO)) == 0)
        return 3; /* this library cannot run that format (a build without the JIT): the runner skips it */

    /* compile from memory */
    memset(&cdesc, 0, sizeof cdesc);
    cdesc.structSize = sizeof cdesc;
    cdesc.apiVersion = OR_RSLC_API_VERSION;
    if (orRslcSessionCreate(&cdesc, &compiler) != OR_STATUS_OK)
        return fail("the compiler session failed");
    memset(&in, 0, sizeof in);
    in.structSize = sizeof in;
    in.kind = OR_RSLC_INPUT_MEMORY;
    in.data = kSource;
    in.size = sizeof kSource - 1;
    in.name = "consume_probe.sl";
    memset(&out, 0, sizeof out);
    out.structSize = sizeof out;
    out.kind = OR_RSLC_OUTPUT_MEMORY;
    if (orRslcCompile(compiler, &options, &in, &out, &cr) != OR_STATUS_OK || orRslcResultObject(cr, &object, &objectSize) != OR_STATUS_OK || object == NULL)
        return fail("the shader did not compile");

    /* the library session, with the host's answers */
    memset(&host, 0, sizeof host);
    host.structSize = sizeof host;
    host.getAttribute = getAttribute;
    host.getMatrix = getMatrix;
    host.describeImage = describeImage;
    host.readImage = readImage;
    memset(&desc, 0, sizeof desc);
    desc.structSize = sizeof desc;
    desc.apiVersion = OR_RSLS_API_VERSION;
    desc.host = &host;
    if (orRslsSessionCreate(&desc, &session, &r) != OR_STATUS_OK)
        return fail("the session failed");
    orRslsResultRelease(r);
    r = NULL;

    /* the version behaviour (SC-010): a newer MINOR is accepted with a warning, a different MAJOR is refused */
    desc.host = NULL;
    desc.apiVersion = OR_ABI_VERSION(OR_RSLS_API_VERSION_MAJOR, OR_RSLS_API_VERSION_MINOR + 1, 0);
    st = orRslsSessionCreate(&desc, &probeSession, &r);
    printf("newer minor: status %d, records %lu\n", (int)st, (unsigned long)orRslsResultDiagnosticCount(r));
    if (st != OR_STATUS_OK || orRslsResultDiagnosticCount(r) < 1)
        return fail("a newer MINOR was not accepted with a warning record");
    orRslsResultRelease(r);
    r = NULL;
    orRslsSessionDestroy(probeSession);
    probeSession = NULL;
    desc.apiVersion = OR_ABI_VERSION(OR_RSLS_API_VERSION_MAJOR + 1, 0, 0);
    st = orRslsSessionCreate(&desc, &probeSession, &r);
    printf("other major: status %d, session %s\n", (int)st, probeSession == NULL ? "none" : "made");
    if (st != OR_STATUS_VERSION || probeSession != NULL)
        return fail("a different MAJOR was not refused with OR_STATUS_VERSION");
    orRslsResultRelease(r);
    r = NULL;

    /* load, instantiate, set, evaluate */
    if (orRslsShaderLoadMemory(session, "consume_probe", object, objectSize, OR_RSLS_FORMAT_AUTO, &shader, &r) != OR_STATUS_OK)
        return fail("the shader did not load");
    orRslsResultRelease(r);
    r = NULL;
    if (orRslsInstanceCreate(shader, OR_RSLS_ROLE_SURFACE, NULL, &instance, &r) != OR_STATUS_OK)
        return fail("the shader did not bind");
    orRslsResultRelease(r);
    r = NULL;
    if (orRslsInstanceSetStrings(instance, "name", 0, &name, &r) != OR_STATUS_OK)
        return fail("the parameter was refused");
    orRslsResultRelease(r);
    r = NULL;

    for (j = 0; j < SIDE; ++j)
        for (i = 0; i < SIDE; ++i) {
            float *p = P + 3 * (j * SIDE + i);
            p[0] = (float)i / (SIDE - 1);
            p[1] = (float)j / (SIDE - 1);
            p[2] = 1.0f;
        }
    memset(&batch, 0, sizeof batch);
    batch.structSize = sizeof batch;
    batch.shape = OR_RSLS_SHAPE_GRID;
    batch.numPoints = SIDE * SIDE;
    batch.gridU = SIDE;
    batch.gridV = SIDE;
    batch.P.data = P;
    batch.P.stride = 3;
    memset(&outputs, 0, sizeof outputs);
    outputs.structSize = sizeof outputs;
    outputs.Ci = Ci;
    outputs.Oi = Oi;
    extra[0].name = "seen";
    extra[0].dest = Seen;
    extra[0].floatsPerPoint = 1;
    extra[1].name = "where";
    extra[1].dest = Where;
    extra[1].floatsPerPoint = 3;
    extra[2].name = "texel";
    extra[2].dest = Texel;
    extra[2].floatsPerPoint = 3;
    outputs.extra = extra;
    outputs.numExtra = 3;
    memset(&what, 0, sizeof what);
    what.structSize = sizeof what;
    what.surface = instance;
    if (orRslsEvaluate(session, &what, &batch, &outputs, &r) != OR_STATUS_OK)
        return fail("the evaluation failed");
    orRslsResultRelease(r);
    if (verify(Ci, Oi, Seen, Where, Texel) != 0)
        return 1;

    printf("consume_c %s: %u points\n", ext, (unsigned)(SIDE * SIDE));
    for (i = 0; i < SIDE * SIDE; ++i)
        printf("%u %.9g %.9g %.9g %.9g %.9g %.9g\n", i, Ci[3 * i], Ci[3 * i + 1], Ci[3 * i + 2], Oi[3 * i], Oi[3 * i + 1], Oi[3 * i + 2]);

    orRslsInstanceRelease(instance);
    orRslsShaderRelease(shader);
    orRslsSessionDestroy(session);
    orRslcResultRelease(cr);
    orRslcSessionDestroy(compiler);
    return 0;
}
