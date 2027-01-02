/* GitHub #563: RISpec 3.2 Appendix C declares RtVector, RtNormal and RtHpoint in ri.h.
 * Compiled as strict C99 against the public header alone (a C program written against the
 * specification). The types must exist and have the specified shapes:
 *   typedef RtFloat RtVector[3];  typedef RtFloat RtNormal[3];  typedef RtFloat RtHpoint[4]; */
#include <stdio.h>
#include "ri.h"

static int failures = 0;

#define CHECK(cond)                                                                                \
    do {                                                                                           \
        if (!(cond)) {                                                                             \
            printf("FAIL: %s\n", #cond);                                                           \
            ++failures;                                                                            \
        }                                                                                          \
    } while (0)

static RtFloat sum3(RtVector v) { return v[0] + v[1] + v[2]; }
static RtFloat sumn(RtNormal n) { return n[0] + n[1] + n[2]; }
static RtFloat sum4(RtHpoint h) { return h[0] + h[1] + h[2] + h[3]; }

int main(void) {
    RtVector v = {1, 2, 3};
    RtNormal n = {0, 0, 1};
    RtHpoint h = {1, 2, 3, 1};
    RtPoint p = {4, 5, 6};

    CHECK(sizeof(RtVector) == 3 * sizeof(RtFloat));
    CHECK(sizeof(RtNormal) == 3 * sizeof(RtFloat));
    CHECK(sizeof(RtHpoint) == 4 * sizeof(RtFloat));
    CHECK(sizeof(v) == sizeof(RtPoint));
    CHECK(sum3(v) == 6 && sumn(n) == 1 && sum4(h) == 7);
    /* an RtPoint converts to a RtVector parameter, as in the specification's C binding */
    CHECK(sum3(p) == 15);

    if (failures == 0) printf("RtVector, RtNormal and RtHpoint have the RISpec 3.2 shapes\n");
    return failures ? 1 : 0;
}
