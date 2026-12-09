// Spec 043, Phase 6 (US3): a C++20 consumer of the installed RSLCompile.hpp. compileFileToFile and compileMemory (to memory); the two objects must be equal.
// usage: consume_cpp <source.sl> <outdir> <rslo|slo>
#include <RSLCompile.hpp>

#include <cstdio>
#include <fstream>
#include <iterator>
#include <sstream>
#include <string>
#include <vector>

int main(int argc, char **argv) {
    if (argc < 4) {
        std::fprintf(stderr, "usage: consume_cpp <source.sl> <outdir> <rslo|slo>\n");
        return 2;
    }
    using namespace openrender::rslc;
    const std::string ext = argv[3];
    Options options;
    options.format = ext == "slo" ? OR_RSLC_FORMAT_SLO : OR_RSLC_FORMAT_RSLO;
    if ((capabilities().formats & (1u << options.format)) == 0) {
        std::fprintf(stderr, "consume_cpp: this library cannot produce %s\n", ext.c_str());
        return 3;
    }
    std::ifstream in(argv[1], std::ios::binary);
    std::stringstream text;
    text << in.rdbuf();
    if (!in) {
        std::fprintf(stderr, "consume_cpp: cannot read %s\n", argv[1]);
        return 1;
    }

    Session session = Session::create(options);
    if (session.status() != OR_STATUS_OK) {
        std::fprintf(stderr, "consume_cpp: session create failed\n");
        return 1;
    }
    const std::string filePath = std::string(argv[2]) + "/cpp-file." + ext, memPath = std::string(argv[2]) + "/cpp-mem." + ext;
    Result toFile = session.compileFileToFile(argv[1], filePath);
    if (toFile.status() != OR_STATUS_OK) {
        std::fprintf(stderr, "consume_cpp: compileFileToFile failed\n");
        return 1;
    }
    Result memory = session.compileMemory(text.str(), argv[1]);
    const std::vector<std::byte> bytes = memory.objectCopy();
    if (memory.status() != OR_STATUS_OK || bytes.empty()) {
        std::fprintf(stderr, "consume_cpp: compileMemory failed\n");
        return 1;
    }
    {
        std::ofstream out(memPath, std::ios::binary);
        out.write(reinterpret_cast<const char *>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        if (!out) {
            std::fprintf(stderr, "consume_cpp: cannot write %s\n", memPath.c_str());
            return 1;
        }
    }
    std::ifstream back(filePath, std::ios::binary);
    const std::vector<char> fromFile((std::istreambuf_iterator<char>(back)), std::istreambuf_iterator<char>());
    if (fromFile.size() != bytes.size() || !std::equal(fromFile.begin(), fromFile.end(), reinterpret_cast<const char *>(bytes.data()))) {
        std::fprintf(stderr, "consume_cpp: the file object and the memory object differ\n");
        return 1;
    }
    std::printf("consume_cpp: %s, %zu bytes\n", ext.c_str(), bytes.size());
    return 0;
}
