// Spec 052 (libRSLShade) Phase 10, E12: the engine-text sink of src/common/diagnostics.{h,cpp}. The renderer installs no THREAD sink, so with none every site writes where it always
// wrote, byte for byte (Shade_EngineText_NoSink); a thread sink that takes the text keeps it out of the fallback stream (Shade_EngineText_Taken); a sink that
// declines (the default of CDiagnosticSink, which every sink of the renderer inherits) leaves the fallback as it was (Shade_EngineText_Declined); the PROCESS sink is
// never asked, so a renderer that installed one prints what it printed (Shade_EngineText_ProcessSinkIgnored). The fallback stream here is a tmpfile, so the bytes
// can be compared.
#include <cstdio>
#include <string>

#include "common/diagnostics.h"
#include "p10_support.h"

namespace {

    std::string slurp(FILE *f) {
        std::fflush(f);
        std::rewind(f);
        std::string s;
        char buf[256];
        size_t n;
        while ((n = std::fread(buf, 1, sizeof(buf), f)) > 0)
            s.append(buf, n);
        return s;
    }

    struct SSink : CDiagnosticSink {
            bool take = false;
            int asked = 0;
            std::string got;
            void report(EErrorCode, EDiagnosticSeverity, const char *) override {}
            bool engineText(EEngineText, const char *text, size_t length) override {
                ++asked;
                if (take)
                    got.append(text, length);
                return take;
            }
    };

} // namespace

int main(int argc, char **argv) {
    rslstest::initFailStream();
    const std::string mode = argc > 1 ? argv[1] : "";
    FILE *out = std::tmpfile();
    if (out == nullptr)
        return 2;
    const std::string text = "line one\nsecond % line \\ \x01\n";
    if (mode == "nosink") {
        engineText(ENGINE_TEXT_PRINTF, text.data(), text.size(), out);
        EXPECT_MSG(slurp(out) == text, "with no thread sink the text is not written to the fallback stream byte for byte");
    }
    else if (mode == "taken") {
        SSink sink;
        sink.take = true;
        CDiagnosticSink *previous = installThreadDiagnosticSink(&sink);
        engineText(ENGINE_TEXT_DEBUG, text.data(), text.size(), out);
        installThreadDiagnosticSink(previous);
        EXPECT_MSG(sink.got == text && slurp(out).empty(), "a sink that takes the text must get it whole and leave the fallback stream empty");
        EXPECT_MSG(rslsp10::threadSinkClean(), "the thread's sink was not restored");
    }
    else if (mode == "declined") {
        SSink sink; // take = false
        CDiagnosticSink *previous = installThreadDiagnosticSink(&sink);
        engineText(ENGINE_TEXT_SCANNER, text.data(), text.size(), out);
        installThreadDiagnosticSink(previous);
        EXPECT_MSG(sink.asked == 1 && slurp(out) == text, "a sink that declines must be asked once and leave the fallback with the text");
    }
    else if (mode == "processsink") {
        SSink process;
        process.take = true;
        CDiagnosticSink *previous = installDiagnosticSink(&process);
        engineText(ENGINE_TEXT_PRINTF, text.data(), text.size(), out);
        installDiagnosticSink(previous);
        EXPECT_MSG(process.asked == 0 && slurp(out) == text, "the process sink must never be asked for engine text (the renderer's output is what it was)");
    }
    else {
        std::fprintf(stderr, "usage: rslshade_test_engine_text <nosink|taken|declined|processsink>\n");
        return 2;
    }
    std::fclose(out);
    return rslstest::finish(mode.c_str());
}
