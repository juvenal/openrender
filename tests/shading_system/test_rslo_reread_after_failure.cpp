/**
 * GitHub #442: the inspection reader (libRSLInfo, rsloGet) reads the next file correctly after one it gave up on.
 *
 * rsloGet() now returns no shader when the parse fails, and the parse stops partway through the file. The reader's flex
 * scanner and bison parser are process-wide, so the file after a failed one must start clean: the same answer as a read in a
 * process that never failed. Usage: test_shading_system_rslo_reread <good.rslo> <scratch dir>
 */
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>

#include "libshader/include/openrender/ShaderMetadata.h"

using namespace openrender::shading;

static int failures = 0;

static void check(bool ok, const std::string &what) {
    if (!ok) {
        fprintf(stderr, "FAIL: %s\n", what.c_str());
        failures++;
    }
}

static std::string describe(const ShaderMetadata &m) {
    std::ostringstream o;
    o << static_cast<int>(m.status) << '|' << m.typeName << '|' << m.name << '|' << m.parameters.size();
    for (const ShaderParameterMetadata &p : m.parameters) {
        o << '|' << p.name << ':' << p.typeName << ':' << p.arraySize << ':' << p.defaultFloats.size();
        for (float f : p.defaultFloats)
            o << ',' << f;
    }
    return o.str();
}

static ShaderMetadata read(const std::string &path) {
    return describeShaderFile(path.c_str(), "rslo", ".");
}

int main(int argc, char **argv) {
    if (argc < 3) {
        fprintf(stderr, "usage: %s <good.rslo> <scratch dir>\n", argv[0]);
        return 2;
    }
    const std::string good = argv[1], dir = argv[2];

    std::ifstream in(good);
    std::stringstream ss;
    ss << in.rdbuf();
    const std::string text = ss.str();
    const size_t mid = text.find('\n', text.size() / 2);
    if (text.empty() || mid == std::string::npos) {
        fprintf(stderr, "FAIL: fixture %s unreadable\n", good.c_str());
        return 2;
    }

    // Three files that fail partway: a syntax error (the parse stops), a stray character (the parse runs on and is
    // reported failed at the end) and a version this reader does not read.
    const std::string syntaxPath = dir + "/syntax.rslo", strayPath = dir + "/stray.rslo", newerPath = dir + "/newer.rslo";
    std::ofstream(syntaxPath) << text.substr(0, mid) << "\n ) ) ] ]\n" << text.substr(mid);
    std::ofstream(strayPath) << text.substr(0, mid) << "\n @\n" << text.substr(mid);
    std::string newer = text;
    const size_t v = newer.find("#!version 2.0.0");
    if (v != std::string::npos)
        newer.replace(v, 15, "#!version 99.0.0");
    else
        check(false, "the fixture has no #!version 2.0.0 line");
    std::ofstream(newerPath) << newer;

    const ShaderMetadata firstRead = read(good);
    const std::string first = describe(firstRead);
    check(firstRead.status == EMetadataStatus::Found && !firstRead.parameters.empty(), "the good file is found");

    for (const std::string &bad : {syntaxPath, strayPath, newerPath}) {
        const ShaderMetadata m = read(bad);
        check(m.status == EMetadataStatus::NotFound, bad + " is not found");
        const std::string again = describe(read(good));
        check(again == first, "the good file reads the same after " + bad + "\n  first: " + first.substr(0, 120) + "\n  again: " + again.substr(0, 120));
    }
    // two failures in a row, then the good file
    read(syntaxPath);
    read(strayPath);
    check(describe(read(good)) == first, "the good file reads the same after two failures in a row");

    if (failures == 0)
        printf("PASS\n");
    return failures == 0 ? 0 : 1;
}
