---
title: "Section 13 - Language Constructs"
draft: true
sidebar: references
weight: 13
# Pixar's text, reproduced under permission (not built until the permission is signed: draft).
---

### <span id="Expressions">13.1 Expressions</span>

Expressions are built from arithmetic operators, function calls, and variables. The language supports the common arithmetic operators (+, -, \*, and /) plus the vector operators ^ (cross product) and . (dot product), and the C conditional expression (*binary relation ? expr1 : expr2*).

When operating on points, vectors, normals, or colors, an arithmetic operation is performed in parallel on each component. If a binary operator involves a float and a multi-component type (such as a point, vector, normal, matrix, or color), the float is promoted to the appropriate type by duplicating its value into each component. It is illegal to perform a binary operation between a point and a color. Cross products only apply to vectors; dot products apply to both vectors and colors. Two points, two colors, or two strings can be compared using == and !=. Points cannot be compared to colors.

The usual common-sense mathematical rules apply to point/vector/normal arithmetic. For example, a vector added to a point yields a point, a vector added to a vector yields a vector, and a point subtracted from a point yields a vector. Mixing the types of vectors, normals, and points (for example, taking a cross product of two points, rather than two vectors) is allowed, but is discouraged. A particular implementation may choose to issue a compiler warning in such cases. Note that vectors and normals may be used nearly interchangably in arithmetic expressions, but care should be taken to distinguish between them when performing coordinate system transformations.

Matrix variables can be tested for equality and inequality with the == and != boolean operators. The \* operator between matrices denotes matrix multiplication, while m1 / m2 denotes multiplying m1 by the inverse of matrix m2. Thus, a matrix can be inverted by writing 1/m.

### <span id="Standard.control">13.2 Standard Control Flow Constructs</span>

The basic explicit control flow constructs are:

- block-structured statement grouping,
- conditional execution,
- loops, and
- function calls.

These constructs are all modeled after C. Statement grouping allows a single statement to be replaced with a sequence of statements.

```
{
    stmt;
    ...
    stmt;
}
```

Any variables declared within such a brace-delimited series of statements are only visible within that block. In other words, variables follow the same local scoping rules as in the C language.

Conditional execution is controlled by

```
if ( boolean expression ) stmt else stmt
```

There are two loop statements,

```
while ( boolean expression ) stmt
```

and

```
for ( expr ; boolean expression ; expr ) stmt
```

A boolean expression is an expression involving a relational operator, one of: \<, \>, \<=, \>=, ==, and !=. It is not legal to use an arbitrary *float*, *point* or *color* expression directly as a boolean expression to control execution. A boolean expression can not be used as a floating point expression.

The

```
break [n]
```

and

```
continue [n]
```

statements cause either the **for** or the **while** loop at level *n* to be exited or to begin the next iteration. The default value for *n* is 1 and refers to the immediately enclosing loop.

Built-in and user-progrmamed functions are called just as in C. The

```
return expr
```

statement is used to return a value to the caller. Any functions that do not return a value should be declared as **void**, just as in ANSI C, and should not contain a **return** statement.

### <span id="Illuminance">13.3 Illuminance and Illuminate Statements</span>

The Shading Language contains three new block statement constructs: **illuminance**, **illuminate**, and **solar**. **illuminance** is used to control the integration of incoming light over a hemisphere centered on a surface in a surface shader. **illuminate** and **solar** are used to specify the directional properties of light sources in light shaders. If a light source does not have an **illuminate** or **solar** statement, it is a non-directional ambient light source.

Unlike other control statements, **illuminance**, **illuminate**, and **solar** statements cannot be nested. However, multiple **illuminance**, **illuminate**, or **solar** statements may be given sequentially within a single shader.

The **illuminance** statement controls integration of a procedural reflectance model over the incoming light. Inside the **illuminance** block two additional variables are defined: `Cl` or light color, and `L` or light direction. The vector `L` points towards the light source, but may not be normalized (see [Figure 12.2](../section-12/#Figure.12.2)). The arguments to the **illuminance** statement specify a three-dimensional solid cone. The two forms of an **illuminance** statement are:

```
illuminance( [string category,] point position )
    statements

illuminance( [string category,] point position, vector axis, float angle )
    statements
```

The first form specifies that the integral extends over the entire sphere centered at *position*. The second form integrates over a cone whose apex is on the surface at *position*. This cone is specified by giving its centerline, and the angle between the side and the axis in radians. If *angle* is PI, the cone extends to cover the entire sphere and these forms are the same as the first form. If *angle* is PI/2, the cone subtends a hemisphere with the north pole in the direction *axis*. Finally, if *angle* is 0, the cone reduces to an infinitesimally thin ray.

Light shaders can specify "categories" to which they belong by declaring a string parameter named `__category` (this name has two underscores), whose value is a comma-separated list of categories into which the light shader falls. When the **illuminance** statement contains an optional string parameter *category*, the loop will only consider lights for which the *category* is among those listed in its comma-separated `__category` list. If the **illuminance** *category* begins with a - character, then only lights *not* containing that category will be considered.

When the optional *category* string is omitted, an **illuminance** loop will execute its body for every nonambient light source.

A Lambertian shading model is expressed simply using the **illuminance** statement:

```
Nn = normalize(N);
illuminance( P, Nn, PI/2 ) {
    Ln = normalize(L);
    Ci += Cs * Cl * Ln.Nn;
}
```

This example integrates over a hemisphere centered at the point on the surface with its north pole in the direction of the normal. Since the integral extends only over the upper hemisphere, it is not necessary to use the customary *max*`(0,Ln.Nn)` to exclude lights that are locally occluded by the surface element.

The **illuminate** and **solar** statements are inverses of the **illuminance** statement. They control the casting of light in different directions. The point variable `L` corresponding to a particular light direction is available inside this block. This vector points outward from the light source. The color variable `Cl` corresponds to the color in this direction and should be set. Like the **illuminance** statements, **illuminate** and **solar** statements cannot be nested.

The **illuminate** statement is used to specify light cast by local light sources. The arguments to the **illuminate** statement specify a three-dimensional solid cone. The general forms are:

```
illuminate( position ) stmt
illuminate( position, axis, angle ) stmt
```

The first form specifies that light is cast in all directions. The second form specifies that light is cast only inside the given cone. The length of `L` inside an **illuminate** statement is equal to the distance between the light source and the surface currently being shaded.

The **solar** statement is used to specify light cast by distant light sources. The arguments to the **solar** statement specify a three-dimensional cone. Light is cast from distant directions inside this cone. Since this cone specifies only directions, its apex need not be given. The general forms of the **solar** statement are:

```
solar( ) stmt
solar( axis, angle ) stmt
```

The first form specifies that light is being cast from all points at infinity (e.g., an illumination map). The second form specifies that light is being cast from only directions inside a cone.

An example of the **solar** statement is the specification of a distant light source:

```
solar( D, 0 )
    Cl = intensity * lightcolor;
```

This defines a light source at infinity that sends light in the direction `D`. Since the angle of the cone is 0, all rays from this light are parallel.

An example of the **illuminate** statement is the specification of a standard point light source:

```
illuminate( P )
    Cl = (intensity * lightcolor) / (L.L)
```

This defines a light source at position `P` that casts light in all directions. The `1/L.L` term indicates an inverse square law fall off.

------------------------------------------------------------------------

------------------------------------------------------------------------

------------------------------------------------------------------------

Copyright © 2005 Pixar. All rights reserved. RenderMan® is a registered trademark of Pixar.

{{< pixar-permission >}}
