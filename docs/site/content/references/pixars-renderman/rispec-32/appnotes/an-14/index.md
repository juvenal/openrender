---
title: "Application Note #14 — Interrogating PhotoRealistic RenderMan Shaders and Pixar Looks"
draft: true
sidebar: references
weight: 14
# Pixar's text, reproduced under permission (not built until the permission is signed: draft).
---

**PhotoRealistic RenderMan\
Application Note \#14**

\

##### November, 1990

This document describes the software available from Pixar that can be used by application programs to interrogate the parameters of PhotoRealistic RenderMan shaders and Pixar Looks.

#### MOTIVATION

PhotoRealistic RenderMan allows small procedures to be written in the RenderMan Shading Language\[1\] to allow user extensible shading features to be added to the rendering algorithm. These procedures are known as shaders, and provide one of the most powerful concepts and features of the RenderMan Interface. Pixar has extended the concept of shaders to Pixar Looks, which are shaders that have standardized parameters and additional information also provided for each shader.

Many modeling applications that support the RenderMan Interface wish to present information about shaders to their users, including which shaders are available, the parameters for each shader, and the default values for each shader parameter. Since source code to shaders may not be available for shaders that a user may wish to apply to his model (and source code to Pixar Looks certainly won't be available), an alternate means for interrogating shaders is provided.

#### THE SLOARGS LIBRARY

A library of procedures (sloargs) is available\[3\] to interrogate the parameters of a shader. This library is available for each platform that Pixar has produced a RenderMan product. Attached to this Application Note **???** is the reference documentation for the sloargs library for each platform supported. Also attached is a sample program that demonstrates the use of the sloargs library to interrogate a shader, printing the shader parameter names and default values.

#### SUMMARY

Use of the sloargs library will ensure that shaders are interrogated in a simple and consistent fashion by all applications. Future versions of sloargs will extend the interrogation facilities to include access to the additional information (such as valid ranges of shader parameters) available in Pixar Looks.

**References**

1.  The RenderMan Interface V3.1,September 1989
2.  A Look At Looks, Pixar, October 1990
3.  RenderMan Toolkit, Pixar

------------------------------------------------------------------------

------------------------------------------------------------------------

Copyright © 1998 Pixar. All rights reserved. RenderMan® is a registered trademark of Pixar.\
Pixar Animation Studios, 1001 West Cutting Blvd., Richmond, CA 94804\
\(510\) 236-4000 (voice) (510) 236-0388 (fax)

{{< pixar-permission >}}
