---
title: "Section 14 - Shaders and Functions"
draft: true
sidebar: references
weight: 14
# Pixar's text, reproduced under permission (not built until the permission is signed: draft).
---

[Shaders](#Shaders) \| [Functions](#Functions)

The Shading Language distinguishes between *shaders* and *functions*. Shaders are procedures that are referred to by RenderMan Interface procedures. Functions are procedures that can be called from within the Shading Language. The distinction between shaders and functions is primarily a consequence of different argument passing conventions.

### <span id="Shaders">Shaders</span>

Shaders are introduced by the keywords **light**, **surface**, **volume**, **displacement**, **transformation**, or **imager** and are followed by the name of the shader and the statements that comprise its definition. These keywords indicate the type of RenderMan Interface shader that is being defined. The RenderMan Interface uses the shader type to enforce a type match in subsequent calls to RenderMan Interface procedures. For example, it is illegal to declare a shader to be of type **light** and then instance it using **RiSurface**.

The arguments to a shader are referred to as its *instance variables*. All of these variables are required have default values, and are assumed to be *uniform* unless declared otherwise. Shader instance variables are read-only in the body of the shader. Their values can be changed, however, when a particular shader is instanced from the RenderMan Interface. For example, consider the shader weird:

     surface \
\
     weird( float a=0.5; varying float b=0.25 ) \
\
     {\
\
          Ci = color (**mod**(s,a),  **abs**(sin(a+b)),  **mod**(b,t));\
\
     }

This surface shader may be referenced through the RenderMan Interface with the **RiSurface** command. For example,

     **RiSurface**( "weird", RI_NULL );

instances the above shader with all its defaults.

Shader instance variable values can be changed from their defaults by passing their new values through the RenderMan Interface. This first requires that the type of the variable be declared. The declaration for weird would be:

     **RiDeclare**( "a", "uniform float" );\
\
     **RiDeclare**( "b", "varying float" );

Once this is done, uniform instance variables can be set by passing them in the *parameterlist* of a shader instance.

     **RtFloat** a = 0.3;\
     **RiSurface**( "weird", "a", (**RtPointer**)&a, RI_NULL );

In this example a is redefined while *b* remains equal to its default. It is not legal to assign values to *varying* variables from the RenderMan functions that define shader instances (**RiSurface**, **RiLightSource**, etc.).

Shader variables can also be set in geometric primitives. For example, the weird shader variables could be set when defining a primitive:

     **RtFloat**  a;\
\
     **RtFloat**   bs\[4\];\
\
     **RtPoint**   Ps\[4\];\
     **RiPolygon**(4, "P", Ps, "a", (**RtPointer**)&a, "b", (**RtPointer**)bs, RI_NULL)

*a* is a single float and *b* is an array containing four values, since it is a *varying* variable. The standard variable "P" is predeclared to be of type *varying* point.

If a geometric primitive sets a shader variable that is defined in none of the shaders associated with that primitive, it is ignored. Uniform variables that are set on geometric primitives override the values set by the shader instance.

### <span id="Functions">Functions</span>

Functions are similar to shaders except they can not be instanced from the RenderMan Interface. A procedure definition is assumed to be a function if none of the shader keywords are present or if a type (*float, color or point*) is given. For example, the following defines a function **normalize** that returns a unit vector in the direction `V`:

     point \
\
     **normalize** ( point V ) \
\
     {\
\
        return V/**length**(V);\
\
     }

Function calls use the traditional C syntax. There are two major differences though: function parameters are passed *by reference* (since there are no array or pointer types in the language and functions often must return multiple values); and functions cannot be called recursively.

------------------------------------------------------------------------

------------------------------------------------------------------------

------------------------------------------------------------------------

Copyright © 1998 Pixar. All rights reserved. RenderMan® is a registered trademark of Pixar.\
Pixar Animation Studios, 1001 West Cutting Blvd., Richmond, CA 94804\
\(510\) 236-4000 (voice) (510) 236-0388 (fax)

{{< pixar-permission >}}
