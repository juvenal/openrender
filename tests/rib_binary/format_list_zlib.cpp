// Spec 073, T039: ribOutFormats.h compiled with HAVE_ZLIB defined (see test_format_list.cpp)
#ifndef HAVE_ZLIB
#define HAVE_ZLIB 1
#endif
#include "ribOutFormats.h"

#include <string>
#include <vector>

// which: 0 the formats, 1 the compressions, 2 the ascii styles
std::vector<std::string> ribFormatsWithZlib(int which) {
    std::vector<std::string> list;
    if (which == 0)
        for (int i = 0; i < openrender::ribout::kNumFormats; ++i)
            list.push_back(openrender::ribout::kFormats[i]);
    else if (which == 1)
        for (int i = 0; i < openrender::ribout::kNumCompressions; ++i)
            list.push_back(openrender::ribout::kCompressions[i]);
    else
        for (int i = 0; i < openrender::ribout::kNumAsciiStyles; ++i)
            list.push_back(openrender::ribout::kAsciiStyles[i]);
    return list;
}
