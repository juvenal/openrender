/**
 * Project: openRender
 *
 * File: test_registry_null_hider.cpp
 *
 * Description:
 *   GitHub #553: RISpec 3.2 RiHider defines the type "null": it performs no pixel computation and produces no output.
 *   Registry_NullHider. A frame with Hider "null" and a Display writes no file, reports nothing (no "unavailable"
 *   fallback to reyes) and ends without an error; the world block is still read. Integrator "direct" needs capabilities the
 *   null hider does not provide, so that pair is refused by the pair check, like photon's.
 *
 *   The case to run is the first argument; the working directory receives the scenes.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2027, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#include <cstring>
#include <string>

#include "registry_testing.h"
#include "ri.h"

using namespace regtest;

namespace {

    SSession renderNull(const std::string &integrator, const std::string &output, const std::string &name) {
        removeFile(output);
        SFrame f;
        f.statements = "  Hider \"null\"\n" + (integrator.empty() ? std::string() : "  Integrator \"" + integrator + "\"\n");
        f.image = output;
        return renderRib(frameText(f), name + ".rib");
    }

    void noOutput() {
        const std::string output = "null_hider_none.tif";
        const SSession s = renderNull("", output, "null_hider_none");
        REG_CHECK_MSG(s.frames.count("unavailable") == 0, "the name resolves; got:\n%s", s.frames.text().c_str());
        REG_CHECK_MSG(s.frames.errors() == 0 && s.frames.warnings() == 0, "no report; got:\n%s", s.frames.text().c_str());
        REG_CHECK_MSG(s.lastError == RIE_NOERROR, "RiLastError %d", s.lastError);
        REG_CHECK_MSG(!fileExists(output), "Hider \"null\" writes no image");

        const SSession c = renderNull("classic", output, "null_hider_classic");
        REG_CHECK_MSG(c.frames.errors() == 0 && c.frames.warnings() == 0, "classic: no report; got:\n%s", c.frames.text().c_str());
        REG_CHECK_MSG(!fileExists(output), "Hider \"null\" with classic writes no image");
    }

    void directRefused() {
        const std::string output = "null_hider_direct.tif";
        const SSession s = renderNull("direct", output, "null_hider_direct");
        REG_CHECK_MSG(s.frames.errors() == 1 && s.frames.count("cannot run integrator \"direct\"") == 1, "refused once; got:\n%s", s.frames.text().c_str());
        REG_CHECK_MSG(!fileExists(output), "a refused frame writes nothing");
    }

} // namespace

int main(int argc, char **argv) {
    const std::string which = argc > 1 ? argv[1] : "";
    if (which == "no_output")
        noOutput();
    else if (which == "direct_refused")
        directRefused();
    else {
        std::fprintf(stderr, "usage: %s no_output | direct_refused\n", argv[0]);
        return 2;
    }
    return finish(which == "no_output" ? "Registry_NullHider" : "Registry_NullHiderDirectRefused");
}
