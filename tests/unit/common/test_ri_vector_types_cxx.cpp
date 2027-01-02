// GitHub #563: ri.h and common/riVocabulary.h each keep the Rt typedef block; both must declare
// RtVector, RtNormal and RtHpoint with the same shapes (an identical repeat is legal in C++).
#include <cstdio>
#include <type_traits>

#include "common/riVocabulary.h"
#include "ri/parse/ri.h"

static_assert(std::is_same_v<RtVector, RtFloat[3]>);
static_assert(std::is_same_v<RtNormal, RtFloat[3]>);
static_assert(std::is_same_v<RtHpoint, RtFloat[4]>);

int main() {
    std::puts("RtVector, RtNormal and RtHpoint agree in ri.h and riVocabulary.h");
    return 0;
}
