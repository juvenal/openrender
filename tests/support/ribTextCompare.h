// Helper for tests that compare two RIB files written by the RIB writer (GitHub #284).
//
// The writer's header carries the wall-clock time to the second ("##CreationDate Wed Dec  2 22:13:30 2026", ribOut.cpp), so
// two writes of the same scene that straddle a second boundary differ in that one line. A test that checks "the writer's
// output is stable" compares the two texts through ribTextWithoutCreationDate(), which drops that line and nothing else:
// every other byte, the other header comments included, is still compared exactly.
//
// Header-only and free of project includes, so any test can include it by a relative path.
#pragma once

#include <string>

inline std::string ribTextWithoutCreationDate(const std::string &text) {
    static const std::string kTag = "##CreationDate";
    std::string kept;
    kept.reserve(text.size());
    std::string::size_type pos = 0;
    while (pos < text.size()) {
        std::string::size_type end = text.find('\n', pos);
        const std::string::size_type next = (end == std::string::npos) ? text.size() : end + 1;
        if (text.compare(pos, kTag.size(), kTag) != 0)
            kept.append(text, pos, next - pos);
        pos = next;
    }
    return kept;
}
