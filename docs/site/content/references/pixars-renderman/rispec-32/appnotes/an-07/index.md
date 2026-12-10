---
title: "Application Note #7 — Reserved RenderMan Parameter Names"
draft: true
sidebar: references
weight: 7
# Pixar's text, reproduced under permission (not built until the permission is signed: draft).
---

**PhotoRealistic RenderMan\
Application Note \#7**

\

##### May, 1990

#### THE PROBLEM

The Renderer currently uses a flat name space and a single symbol table for both its internal definitions and user declared parameters (shader arguments, vertex variables). This can cause problems when a shader argument has the same name as an internal renderer symbol, for example, "origin" as used in the Display command, and "origin" as used as a shader parameter. An **RiDeclare** can be inserted to change the type of "origin" to the type expected by the shader, but this will cause problems if a subsequent Display command is issued with the parameter "option" specified.

Certain names have been defined as parameters for the standard shaders and the appropriate **RiDeclare** issued for them. It is strongly recommended that the type of these shader parameters NOT be changed in order to preserve some degree of compatibility with the standard shaders.

#### PREDEFINED RENDERER SYMBOLS

The following names are reserved for the renderer and must never be used as the names for shader parameters:

**GENERAL RI PARAMETERS**

|           |              |            |            |               |
|-----------|--------------|------------|------------|---------------|
| Cs        | az           | epsilon2   | nearhither | subwindow     |
| N         | bias0        | eyesplits  | origin     | t             |
| Ng        | bias1        | flatness   | print      | texture       |
| Np        | binary       | fov        | rgb        | texturememory |
| Os        | bucketsize   | gridarea   | rgba       | trimdeviation |
| P         | bucketstride | gridsize   | rgbaz      | z             |
| Pw        | displacement | interleave | rgbz       |               |
| Pz        | dynamic      | jitter     | s          |               |
| a         | endofframe   | merge      | shader     |               |
| algorithm | epsilon1     | name       | st         |               |

#### PREDEFINED SHADER PARAMETERS

The following shader parameters are pre-defined in the renderer and their types should not be changed:

**SHADER PARAMETERS**

|     |                  |                |             |               |
|-----|------------------|----------------|-------------|---------------|
| Ka  | amplitude        | conedeltaangle | lightcolor  | specularcolor |
| Kd  | background       | distance       | maxdistance | texturename   |
| Kr  | beamdistribution | from           | mindistance | to            |
| Ks  | coneangle        | intensity      | roughness   |               |

------------------------------------------------------------------------

------------------------------------------------------------------------

Copyright © 1998 Pixar. All rights reserved. RenderMan® is a registered trademark of Pixar.\
Pixar Animation Studios, 1001 West Cutting Blvd., Richmond, CA 94804\
\(510\) 236-4000 (voice) (510) 236-0388 (fax)

{{< pixar-permission >}}
