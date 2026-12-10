---
title: "Appendix E - Standard Built-in Filters"
draft: true
sidebar: references
weight: 21
# Pixar's text, reproduced under permission (not built until the permission is signed: draft).
---

[Box](#Box) \| [Triangle](#Triangle) \| [CatmullRom](#CatmullRom) \| [Gaussian](#Gaussian) \| [Sinc](#Sinc)

\

In this section the required RenderMan Interface filters are defined. Keep in mind that the filter implementations may assume that they will never be passed (*x, y*) values that are outside the (\[−*xwidth*/2, *xwidth*/2\], \[−*ywidth*/2, *ywidth*/2\]) range.

### <span id="Box">E.1 Box Filter</span>

\
    **RtFloat**\
    **<span id="RiBoxFilter">RiBoxFilter</span>** (**RtFloat** x, **RtFloat** y, **RtFloat** xwidth, **RtFloat** ywidth)\
    {\
        return 1.0;\
    }

### <span id="Triangle">E.2 Triangle Filter</span>

\
    **RtFloat**\
    **<span id="RiTriangleFilter">RiTriangleFilter</span>** (**RtFloat** x, **RtFloat** y, **RtFloat** xwidth, **RtFloat** ywidth)\
    {\
        return ( (1.0 - fabs(x)) / (xwidth\*0.5) )\
                \* ( (1.0 - fabs(y)) / (ywidth\*0.5) ) ;\
    }

### <span id="CatmullRom">E.3 CatmullRom Filter</span>

\
    **RtFloat**\
    **<span id="RiCatmullRomFilter">RiCatmullRomFilter</span>** (**RtFloat** x, **RtFloat** y, **RtFloat** xwidth, **RtFloat** ywidth)\
    {\
        **RtFloat** r2 = (x\*x + y\*y);\
        **RtFloat** r = sqrt(r2);\
        return (r >= 2.0) ? 0.0 :\
                (r \< 1.0) ? (3.0\*r\*r2 - 5.0\*r2 + 2.0) : (-r\*r2 + 5.0\*r2 - 8.0\*r + 4.0);\
    }

### <span id="Gaussian">E.4 Gaussian Filter</span>

\
    **RtFloat**\
    **<span id="RiGaussianFilter">RiGaussianFilter</span>** (**RtFloat** x, **RtFloat** y, **RtFloat** xwidth, **RtFloat** ywidth)\
    {\
        x \*= 2.0 / xwidth;\
        y \*= 2.0 / ywidth;\
        return exp(-2.0 \* (x\*x + y\*y));\
    }

### <span id="Sinc">E.5 Sinc Filter</span>

\
    **RtFloat**\
    **<span id="RiSincFilter">RiSincFilter</span>** (**RtFloat** x, **RtFloat** y, **RtFloat** xwidth, **RtFloat** ywidth)\
    {\
        **RtFloat** s, t;\
        if (x > -0.001 && x \< 0.001)\
            s = 1.0;\
        else\
            s = sin(x)/x;\
        if (y > -0.001 && y \< 0.001)\
            t = 1.0;\
        else\
            t = sin(y)/y;\
        return s\*t;\
    }

------------------------------------------------------------------------

------------------------------------------------------------------------

------------------------------------------------------------------------

Copyright © 2005 Pixar. All rights reserved. RenderMan® is a registered trademark of Pixar.

{{< pixar-permission >}}
