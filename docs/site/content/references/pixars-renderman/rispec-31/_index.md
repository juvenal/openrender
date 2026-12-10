---
title: "The RenderMan Interface Specification"
draft: true
sidebar: references
linkTitle: "RISpec 3.1 (Pixar)"
cascade:
  draft: true
  sidebar: references
# Pixar's text, reproduced under permission (not built until the permission is signed: draft).
---

## Version 3.1

**September 1989**\
(with typographical corrections through May 1995)

This document is version 3.1 of the RenderMan Interface Specification of September, 1989. It supercedes version 3.0, originally published in May, 1988. Version 3.1 corrects various typographical and syntactic errors, and a small number of semantic errors present in version 3.0; however, there are no fundamental changes to the structure, concepts or compliance requirements. In addition, version 3.1 introduces a second binding for the RenderMan Interface: the RenderMan Interface Bytestream Protocol (RIB). RIB provides both an archive file format and a network transport protocol for a sequence of RenderMan Interface library calls.

This document is the official technical specification for the RenderMan Interface. It is quite terse and requires substantial prior knowledge of computer graphics in general and photorealistic image synthesis in particular. For a more casual reference to the RenderMan Interface, the reader is directed to *The RenderMan Companion: A Programmer's Guide to Realistic Computer Graphics* (Steve Upstill 1989). The first and second printings of *The RenderMan Companion* (August 1989) corresponds (except for minor errata) to version 3.1 of the RenderMan Interface Specification.

\

**Part I - The RenderMan Interface**

- [Section 1 - Introduction](section-1/)
- [Section 2 - Language Binding Summary](section-2/)
- [Section 3 - Relationship to the RenderMan Shading Language](section-3/)
- [Section 4 - Graphics State](section-4/)
- [Section 5 - Geometric Primitives](section-5/)
- [Section 6 - Motion](section-6/)
- [Section 7 - External Resources](section-7/)

\

**Part II - The RenderMan Shading Language**

- [Section 8 - Introduction to the Shading Language](section-8/)
- [Section 9 -Overview of the Shading Process](section-9/)
- [Section 10 - Relationship to the RenderMan Interface](section-10/)
- [Section 11 - Types](section-11/)
- [Section 12 - Shader Execution Environment](section-12/)
- [Section 13 - Language Constructs](section-13/)
- [Section 14 - Shaders and Functions](section-14/)
- [Section 15 - Built-In Functions](section-15/)
- [Section 16 - Example Shaders](section-16/)

**Appendices**

- [Appendix A - Standard RenderMan Interface Shaders](appendix-a/)
- [Appendix B - RenderMan Shading Language Syntax Summary](appendix-b/)
- [Appendix C - Language Binding Details](appendix-c/)
- [Appendix D - RenderMan Interface Bytestream Conventions](appendix-d/)
- [Appendix E - RenderMan Interface Quick Reference](appendix-e/)
- [Appendix F - List of RenderMan Interface Procedures](appendix-f/)

**Illustrations**

- [Figure 4.1 Camera-to-raster projection geometry](section-4/#Figure.4.1)
- [Figure 4.2 Imaging pipeline](section-4/#Figure.4.2)
- [Figure 5.1 Bicubic patch vertex ordering](section-5/#Figure.5.1)
- [Figure 5.2 Patch meshes](section-5/#Figure.5.2)
- [Figure 5.3 Quadric surface primitives](section-5/#Figure.5.3)
- [Figure 5.3 Quadric surface primitives (continued)](section-5/#Figure.5.3c)
- [Figure 9.1 The ray tracing paradigm](section-9/#Figure.9.1)
- [Figure 9.2 Shader evaluation pipeline](section-9/#Figure.9.2)
- [Figure 12.1 Surface shader state](section-12/#Figure.12.1)
- [Figure 12.2 Light source shader state](section-12/#Figure.12.2)
- [Figure C Example encoded RIB byte stream](appendix-c/#Figure.C1)

**Tables**

- [Table 4.1 Camera Options](section-4/#Table.4.1)
- [Table 4.2 Point Coordinate Systems](section-4/#Table.4.2)
- [Table 4.3 Display Options](section-4/#Table.4.3)
- [Table 4.4 Additional RenderMan Interface Options](section-4/#Table.4.4)
- [Table 4.5 Shading Attributes](section-4/#Table.4.5)
- [Table 4.6 Standard Light Source Shader Parameters](section-4/#Table.4.6)
- [Table 4.7 Standard Surface Shader Parameters](section-4/#Table.4.7)
- [Table 4.8 Standard Volume Shader Parameters](section-4/#Table.4.8)
- [Table 4.9 Geometry Attributes](section-4/#Table.4.9)
- [Table 5.1 Standard Geometric Primitive Variables](section-5/#Table.5.1)
- [Table 6.2 Moving Commands](section-6/#Table.6.2)
- [Table 10.1 Standard Shaders](section-10/#Table.10.1)
- [Table 11.1 Color Coordinate Systems](section-11/#Table.11.1)
- [Table 11.2 Point Coordinate Systems](section-11/#Table.11.2)
- [Table 12.1 Predefined Surface Shader Variables](section-12/#Table.12.1)
- [Table 12.2 Predefined Light Source Variables](section-12/#Table.12.2)
- [Table 12.3 Predefined Volume Shader Variables](section-12/#Table.12.3)
- [Table 12.4 Predefined Displacement Shader Variables](section-12/#Table.12.4)
- [Table 12.5 Predefined Transformation Shader Variables](section-12/#Table.12.5)
- [Table 12.6 Predefined Imager Shader Variables](section-12/#Table.12.6)
- [Table 15.1 Texture Access Parameters](section-15/#Table.15.1)
- [Table C1 Binary Encoding](appendix-c/#Table.C1)
- [Table C2 RIB Errors](appendix-c/#Table.C2)

------------------------------------------------------------------------

------------------------------------------------------------------------

Copyright © 1998 Pixar. All rights reserved. RenderMan® is a registered trademark of Pixar.\
Pixar Animation Studios, 1001 West Cutting Blvd., Richmond, CA 94804\
\(510\) 236-4000 (voice) (510) 236-0388 (fax)

No part of this publication may be reproduced, stored in a retrieval system, or transmitted, in any form or by any means, electronic, mechanical, photocopying, recording, or otherwise, without the prior written permission of Pixar. The information in this publication is furnished for informational use only, is subject to change without notice, and should not be construed as a commitment by Pixar. Pixar assumes no responsibility or liability for any errors or inaccuracies that may appear in this publication.

{{< pixar-permission >}}
