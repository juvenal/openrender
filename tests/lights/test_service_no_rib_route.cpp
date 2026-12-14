/*
 * Spec 041, Phase 5 (T055), LightService_NoRibRoute (labels light_service, shading): the seam is a test hook with no route from a scene (FR-027, B1;
 * light-service.md "The seam"). Two checks:
 *
 *   Scan    every file under src/ of the tree (the whole directory, not a list of subdirectories, read with the file API and no git) is read; the call
 *           `setSeamLightProvider` appears in no file but lightSeam.h and lightSeam.cpp under src/libshader/lights, and the getter `seamLightProvider(` appears
 *           in no file but those two and src/ri/render/renderer.cpp, the one core site that asks the provider when it builds a frame's LightFrame. The test FAILS
 *           when the scan reads fewer than 500 files or 5 MB, or no file of src/ri, src/libshader, src/python and src/lua, so an unreadable or wrong tree
 *           cannot pass.
 *   Rib     `LightSource "point" 1` in a RIB still fails as it does today: one error, "Failed to find shader" naming `point` (no shader of that name is
 *           shipped), and the session goes on.
 *
 * Green on arrival: nothing of the seam exists before T060, so the scan finds no call and the RIB check is the current behaviour. Its failure capability is
 * the mutation of T067 (a temporary call from a file under src/ri/render).
 */
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "lightHarness.h"
#include "ri.h"

using namespace lighttest;

namespace {

    void scan() {
        namespace fs = std::filesystem;
        const fs::path root = fs::path(LT_SOURCE_DIR) / "src";
        std::error_code ec;
        long files = 0, bytes = 0;
        bool sawRi = false, sawShader = false, sawPython = false, sawLua = false;
        std::vector<std::string> setters, getters;
        for (fs::recursive_directory_iterator it(root, fs::directory_options::skip_permission_denied, ec), end; !ec && it != end; it.increment(ec)) {
            if (!it->is_regular_file(ec))
                continue;
            std::ifstream in(it->path(), std::ios::binary);
            if (!in)
                continue;
            const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            ++files;
            bytes += (long)text.size();
            const std::string rel = fs::relative(it->path(), root, ec).generic_string();
            if (rel.rfind("ri/", 0) == 0)
                sawRi = true;
            if (rel.rfind("libshader/", 0) == 0)
                sawShader = true;
            if (rel.rfind("python/", 0) == 0)
                sawPython = true;
            if (rel.rfind("lua/", 0) == 0)
                sawLua = true;
            if (text.find("setSeamLightProvider") != std::string::npos)
                setters.push_back(rel);
            if (text.find("seamLightProvider(") != std::string::npos)
                getters.push_back(rel);
        }
        LT_CHECK(!ec);
        LT_CHECK(files >= 500 && bytes >= 5000000); // a scan that read nothing passes nothing
        LT_CHECK(sawRi && sawShader && sawPython && sawLua);
        for (const std::string &f : setters)
            if (!(f == "libshader/lights/lightSeam.h" || f == "libshader/lights/lightSeam.cpp"))
                lighttest::fail(__FILE__, __LINE__, "setSeamLightProvider appears in src/" + f + ": the seam has no route from a scene");
        for (const std::string &f : getters)
            if (!(f == "libshader/lights/lightSeam.h" || f == "libshader/lights/lightSeam.cpp" || f == "ri/render/renderer.cpp"))
                lighttest::fail(__FILE__, __LINE__, "seamLightProvider( appears in src/" + f + ": only the core's frame build asks the provider");
        std::printf("  scanned %ld files, %ld bytes; setSeamLightProvider in %zu file(s), seamLightProvider( in %zu\n", files, bytes, setters.size(), getters.size());
    }

    void rib() {
        SessionOptions o;
        o.hider = "reyes";
        o.size = 8;
        o.closureMode = "";
        o.scene = [] {
            RiProjection((RtToken)"orthographic", RI_NULL);
            RiWorldBegin();
            RiLightSource((RtToken)"point", RI_NULL);
            RiWorldEnd();
        };
        const SessionResult r = runSession(o);
        int found = 0;
        for (const std::string &t : r.errorTexts)
            if (t.find("Failed to find shader") != std::string::npos && t.find("point") != std::string::npos)
                ++found;
        LT_CHECK_INT(r.errors, 1);
        LT_CHECK_INT(found, 1);
    }

} // namespace

int main() {
    scan();
    rib();
    return LT_RESULT("LightService_NoRibRoute");
}
