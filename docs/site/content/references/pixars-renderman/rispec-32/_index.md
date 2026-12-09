---
title: "The RenderMan Interface"
draft: true
sidebar: references
linkTitle: "RISpec 3.2.1 (Pixar)"
cascade:
  draft: true
  sidebar: references
# Pixar's text, reproduced under permission (not built until the permission is signed: draft).
---

## Version 3.2.1

**November, 2005**

\

**Table of Contents**

- [List of Figures](#Figures)
- [List of Tables](#Tables)
- [Preface](#Preface)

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
- [Section 9 - Overview of the Shading Process](section-9/)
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
- [Appendix E - Standard Built-in Filters](appendix-e/)
- [Appendix F - Standard Basis Matrices](appendix-f/)
- [Appendix G - RenderMan Interface Quick Reference](appendix-g/)
- [Appendix H - List of RenderMan Interface Procedures](appendix-h/)
- [Appendix I - Differences Between Version 3.2.1 and 3.1](appendix-i/)
- [Appendix J - Statement About Pixar's Copyright and Trademark Rights for the RenderMan 3-D Scene Description Interface](appendix-j/)

**Application Notes**

- [PhotoRealistic RenderMan Application Notes](appnotes/)

**<span id="Figures">List of Figures</span>**

- [Figure 4.1 Camera-to-Raster Projection Geometry](section-4/#Figure.4.1)
- [Figure 4.2 Imaging pipeline](section-4/#Figure.4.2)
- [Figure 5.1 Bicubic patch vertex ordering](section-5/#Figure.5.1)
- [Figure 5.2 Patch Meshes](section-5/#Figure.5.2)
- [Figure 5.3 Quadric Surface Primitives](section-5/#Figure.5.3)
- [Figure 5.4 Quadric Surface Primitives (continued)](section-5/#Figure.5.4)
- [Figure 9.1 The ray tracing paradigm](section-9/#Figure.9.1)
- [Figure 9.2 Shader evaluation pipeline](section-9/#Figure.9.2)
- [Figure 12.1 Surface shader state](section-12/#Figure.12.1)
- [Figure 12.2 Light Source Shader State](section-12/#Figure.12.2)
- [Figure C.1 Example encoded RIB byte stream](appendix-c/#Figure.C1)

**<span id="Tables">List of Tables</span>**

- [Table 4.1 Camera Options](section-4/#Table.4.1)
- [Table 4.2 Point Coordinate Systems](section-4/#Table.4.2)
- [Table 4.3 Display Options](section-4/#Table.4.3)
- [Table 4.4 Additional Options](section-4/#Table.4.4)
- [Table 4.5 Typical implementation-specific options](section-4/#Table.4.5)
- [Table 4.6 Shading Attributes](section-4/#Table.4.6)
- [Table 4.7 Standard Light Source Shader Parameters](section-4/#Table.4.7)
- [Table 4.8 Standard Surface Shader Parameters](section-4/#Table.4.8)
- [Table 4.9 Standard Displacement Shader Parameters](section-4/#Table.4.9)
- [Table 4.10 Standard Volume Shader Parameters](section-4/#Table.4.10)
- [Table 4.11 Geometry Attributes](section-4/#Table.4.11)
- [Table 4.12 Typical implementation-specific attributes](section-4/#Table.4.12)
- [Table 5.1 Standard Geometric Primitive Variables](section-5/#Table.5.1)
- [Table 5.2 RiBlobby opcodes for primitive fields.](section-5/#Table.5.2)
- [Table 5.3 RiBlobby opcodes for combining fields.](section-5/#Table.5.3)
- [Table 6.1 Moving Commands](section-6/#Table.6.1)
- [Table 10.1 Standard Shaders](section-10/#Table.10.1)
- [Table 11.1 Color Coordinate Systems.](section-11/#Table.11.1)
- [Table 11.2 Point coordinate systems.](section-11/#Table11.2)
- [Table 12.1 Predefined Surface Shader Variables](section-12/#Table.12.1)
- [Table 12.2 Predefined Light Source Variables](section-12/#Table.12.2)
- [Table 12.3 Predefined Volume Shader Variables](section-12/#Table.12.3)
- [Table 12.4 Predefined Displacement Shader Variables](section-12/#Table.12.4)
- [Table 12.5 Predefined Imager Shader Variables](section-12/#Table.12.5)
- [Table 15.1 Texture and Environment Map Access Parameters](section-15/#Table.15.1)
- [Table 15.2 Shadow Map Access Parameters](section-15/#Table.15.2)
- [Table 15.3 Data names known to the textureinfo function.](section-15/#Table.15.3)
- [Table 15.4 Data names known to the attribute function.](section-15/#Table.15.4)
- [Table 15.5 Data names known to the option function.](section-15/#Table.15.5)
- [Table 15.6 Data names known to the rendererinfo function.](section-15/#Table.15.6)
- [Table C.1 Binary Encoding](appendix-c/#Table.C1)
- [Table C.2 RIB Errors](appendix-c/#Table.C2)

### <span id="Preface">Preface</span>

This document is version 3.2 of the RenderMan Interface Specification, issued July, 2000. It supercedes version 3.1, originally published in September, 1989 and revised in July, 1995, and version 3.0, originally published in May, 1988.

Version 3.2 makes fundamental changes to version 3.1, including the addition of many new features, corrections of unclear or ambiguous material, and deletion of API calls that have been depricated over the years.

This document is the official technical specification for the RenderMan Interface. It is quite terse and requires substantial prior knowledge of computer graphics in general and photorealistic image synthesis in particular. For a more casual reference to the RenderMan Interface, the reader is directed to *Advanced RenderMan: Creating CGI for Motion Pictures* (Anthony Apodaca and Larry Gritz, 1999). The first and second printings of *Advanced RenderMan* correspond (except for minor errata) to version 3.2 of the RenderMan Interface Specification. Readers are also directed to *The RenderMan Companion: A Programmer's Guide to Realistic Computer Graphics* (Steve Upstill 1989), which corresponds (except for minor errata) to version 3.1 of the RenderMan Interface Specification.

[Appendix I](appendix-i/) gives an overview of what has changed between version 3.1 and 3.2 of the RenderMan Interface Specification.

No part of this publication may be reproduced, stored in a retrieval system, or transmitted, in any form or by any means, electronic, mechanical, photocopying, recording, or otherwise, without the prior written permission of Pixar. The information in this publication is furnished for informational use only, is subject to change without notice, and should not be construed as a commitment by Pixar. Pixar assumes no responsibility or liability for any errors or inaccuracies that may appear in this publication.

------------------------------------------------------------------------

------------------------------------------------------------------------

------------------------------------------------------------------------

Copyright © 2005 Pixar. All rights reserved. RenderMan® is a registered trademark of Pixar.

No part of this publication may be reproduced, stored in a retrieval system, or transmitted, in any form or by any means, electronic, mechanical, photocopying, recording, or otherwise, without the prior permission of Pixar.

The information in this publication is furnished for informational use only, is subject to change without notice, and should not be construed as a commitment by Pixar. Pixar assumes no responsibility or liability for any errors or inaccuracies that may appear in this publication.

{{< pixar-permission >}}
