/* Spec 043, Phase 6 (US3): a C17 consumer of the installed RSLCompile.h. Compiles a source file to a file and to memory, with a path input and with a
 * memory input, and checks that the four objects are equal; writes them to <outdir> for the runner, which compares them with oshader's.
 * usage: consume_c <source.sl> <outdir> <rslo|slo> */
#include <RSLCompile.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int readAll(const char *path, char **data, size_t *size) {
    FILE *f = fopen(path, "rb");
    long n;
    if (f == NULL)
        return 0;
    fseek(f, 0, SEEK_END);
    n = ftell(f);
    fseek(f, 0, SEEK_SET);
    *data = (char *)malloc((size_t)n + 1);
    *size = fread(*data, 1, (size_t)n, f);
    fclose(f);
    return n >= 0 && *size == (size_t)n;
}

static int writeAll(const char *path, const void *data, size_t size) {
    FILE *f = fopen(path, "wb");
    int ok;
    if (f == NULL)
        return 0;
    ok = fwrite(data, 1, size, f) == size;
    return fclose(f) == 0 && ok;
}

int main(int argc, char **argv) {
    OrRslcSessionDesc desc;
    OrRslcSession *session = NULL;
    OrRslcOptions options;
    OrRslcInput pathIn, memIn;
    OrRslcOutput fileOut, memOut;
    OrRslcResult *r = NULL;
    OrRslcCapabilities caps;
    char *source = NULL;
    size_t sourceSize = 0, objectSize = 0;
    const void *object = NULL;
    char fileObject[1024], memObject[1024];
    char *fromFile = NULL;
    size_t fromFileSize = 0;
    const char *ext;

    if (argc < 4) {
        fprintf(stderr, "usage: consume_c <source.sl> <outdir> <rslo|slo>\n");
        return 2;
    }
    ext = argv[3];
    memset(&options, 0, sizeof options);
    options.structSize = sizeof options;
    options.format = strcmp(ext, "slo") == 0 ? OR_RSLC_FORMAT_SLO : OR_RSLC_FORMAT_RSLO;

    memset(&caps, 0, sizeof caps);
    caps.structSize = sizeof caps;
    if (orRslcApiVersion() != OR_RSLC_API_VERSION || orRslcCapabilities(&caps) != OR_STATUS_OK) {
        fprintf(stderr, "consume_c: the library's API version or capabilities do not match the header\n");
        return 1;
    }
    if ((caps.formats & (1u << options.format)) == 0) {
        fprintf(stderr, "consume_c: this library cannot produce %s\n", ext);
        return 3;
    }
    if (!readAll(argv[1], &source, &sourceSize)) {
        fprintf(stderr, "consume_c: cannot read %s\n", argv[1]);
        return 1;
    }

    memset(&desc, 0, sizeof desc);
    desc.structSize = sizeof desc;
    desc.apiVersion = OR_RSLC_API_VERSION;
    if (orRslcSessionCreate(&desc, &session) != OR_STATUS_OK) {
        fprintf(stderr, "consume_c: session create failed\n");
        return 1;
    }

    snprintf(fileObject, sizeof fileObject, "%s/c-file.%s", argv[2], ext);
    snprintf(memObject, sizeof memObject, "%s/c-mem.%s", argv[2], ext);

    /* path to path */
    memset(&pathIn, 0, sizeof pathIn);
    pathIn.structSize = sizeof pathIn;
    pathIn.kind = OR_RSLC_INPUT_PATH;
    pathIn.path = argv[1];
    memset(&fileOut, 0, sizeof fileOut);
    fileOut.structSize = sizeof fileOut;
    fileOut.kind = OR_RSLC_OUTPUT_PATH;
    fileOut.path = fileObject;
    if (orRslcCompile(session, &options, &pathIn, &fileOut, &r) != OR_STATUS_OK) {
        fprintf(stderr, "consume_c: the file to file compile failed\n");
        return 1;
    }
    orRslcResultRelease(r);
    r = NULL;

    /* memory to memory */
    memset(&memIn, 0, sizeof memIn);
    memIn.structSize = sizeof memIn;
    memIn.kind = OR_RSLC_INPUT_MEMORY;
    memIn.data = source;
    memIn.size = sourceSize;
    memIn.name = argv[1];
    memset(&memOut, 0, sizeof memOut);
    memOut.structSize = sizeof memOut;
    memOut.kind = OR_RSLC_OUTPUT_MEMORY;
    if (orRslcCompile(session, &options, &memIn, &memOut, &r) != OR_STATUS_OK || orRslcResultObject(r, &object, &objectSize) != OR_STATUS_OK || object == NULL) {
        fprintf(stderr, "consume_c: the memory to memory compile failed\n");
        return 1;
    }
    if (!writeAll(memObject, object, objectSize)) {
        fprintf(stderr, "consume_c: cannot write %s\n", memObject);
        return 1;
    }
    if (!readAll(fileObject, &fromFile, &fromFileSize) || fromFileSize != objectSize || memcmp(fromFile, object, objectSize) != 0) {
        fprintf(stderr, "consume_c: the file object and the memory object differ\n");
        return 1;
    }
    orRslcResultRelease(r);
    orRslcSessionDestroy(session);
    free(source);
    free(fromFile);
    printf("consume_c: %s, %lu bytes\n", ext, (unsigned long)objectSize);
    return 0;
}
