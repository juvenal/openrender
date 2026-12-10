---
title: "Appendix F - Standard Basis Matrices"
draft: true
sidebar: references
weight: 22
# Pixar's text, reproduced under permission (not built until the permission is signed: draft).
---

In this section the required RenderMan Interface basis matrices (used for bicubic patches).


```
                         ⎡ −1   3  −3   1 ⎤
                         ⎢  3  −6   3   0 ⎥
    RiBezierBasis    =   ⎢ −3   3   0   0 ⎥
                         ⎣  1   0   0   0 ⎦

                         ⎡ −1   3  −3   1 ⎤
                       1 ⎢  3  −6   3   0 ⎥
    RiBSplineBasis   =   ⎢ −3   0   3   0 ⎥
                       6 ⎣  1   4   1   0 ⎦

                         ⎡ −1   3  −3   1 ⎤
                       1 ⎢  2  −5   4  −1 ⎥
    RiCatmullRomBasis =  ⎢ −1   0   1   0 ⎥
                       2 ⎣  0   2   0   0 ⎦

                         ⎡  2   1  −2   1 ⎤
                         ⎢ −3  −2   3  −1 ⎥
    RiHermiteBasis   =   ⎢  0   1   0   0 ⎥
                         ⎣  1   0   0   0 ⎦

                         ⎡ 1  0  0  0 ⎤
                         ⎢ 0  1  0  0 ⎥
    RiPowerBasis     =   ⎢ 0  0  1  0 ⎥
                         ⎣ 0  0  0  1 ⎦
```

------------------------------------------------------------------------

------------------------------------------------------------------------

------------------------------------------------------------------------

Copyright © 2005 Pixar. All rights reserved. RenderMan® is a registered trademark of Pixar.

{{< pixar-permission >}}
