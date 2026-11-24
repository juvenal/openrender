/**
 * tests/link/static_compiler_colink_main.cpp
 *
 * Spec 043 (Link_CompilerStaticCoLink, FR-026, tasks.md T028): a program that links the compiler's STATIC archive and the shared
 * libRSLRuntime (the shading engine). Both used to define the same 37 flex/bison "rslo*" globals, so the program defined them
 * twice; the compiler's parser is "rslc*" now. The program compiles a probe shader to a scratch .rslo with the static archive and
 * loads it through the runtime (ShadingSystem::find, the .rslo backend). Exit 0 only if both worked.
 *
 *   static_compiler_colink <probe.sl> <out.rslo>
 *
 * The probe has no comments and no #include: the compiler parses PREPROCESSED text (oshader runs the preprocessor first).
 */
#include <cstdio>
#include <cstring>

#include "test_support.h" // tests/shading_system: the harness, the resolver double

bool colinkCompile(const char *sourcePath, char *outPath); // static_compiler_colink_compile.cpp

using namespace sstest;

int main(int argc, char **argv) {
    if (argc != 3) {
        fprintf(stderr, "usage: static_compiler_colink <probe.sl> <out.rslo>\n");
        return 2;
    }
    char out[1024];
    snprintf(out, sizeof(out), "%s", argv[2]);
    if (!colinkCompile(argv[1], out)) {
        fprintf(stderr, "static_compiler_colink: the static archive did not compile %s\n", argv[1]);
        return 1;
    }
    CContractServices svc;
    CHarness h(svc, 4);
    {
        ShadingSystem system;
        CMapResolver resolver;
        resolver.add("colinkprobe", "rslo", out);
        CShader *s = system.find({"colinkprobe", SL_SURFACE, "rslo", nullptr, &resolver});
        CT_EXPECT(s != nullptr && strcmp(s->backend->key(), "rslo") == 0);
    }
    return contract_test::finish();
}
