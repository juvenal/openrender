---
title: "Patterns and connected parameters"
date: 2026-12-05
---

# Patterns and connected parameters

A **pattern** is a small shader that computes a value, such as a checker, a noise or a gradient, and hands it to another shader. The `Pattern` statement
defines one under a name. A **`reference`** parameter of a later `Surface`, `Displacement` or `Bxdf` (or of another `Pattern`) then takes its value from the
pattern's output instead of from a number you type. The spellings are those of RenderMan's RIS pipeline: `Pattern` and `"reference <type> <name>"`.

A scene that uses neither `Pattern` nor `reference` renders exactly as before.

## A first network

```rib
WorldBegin
    AttributeBegin
        Pattern "nw_s" "a"                                                     # a pattern; "a" is its handle
        Pattern "nw_scale" "b" "uniform float k" [ 2 ] "reference float x" [ "a:f" ]
        Surface "nw_surface_f" "reference float Kd" [ "b:f" ]
        Patch "bilinear" "P" [ 0 0 2  1 0 2  0 1 2  1 1 2 ]
    AttributeEnd
WorldEnd
```

`nw_s` writes its output `f = s` and `nw_scale` multiplies its input `x` by `k`, so the surface's `Kd` is `2 s` at every point. The three shaders are the test
shaders in `tests/networks/shaders/`, and the scene is `examples/rib/tests/network-chain3-raytrace.rib`. A pattern is a surface shader whose parameters declared `output` are
its results; anything else it computes is thrown away.

## The statement

`Pattern "shader" "handle" <parameters>` needs the handle: it is the name a reference uses. A parameter list is ordinary literals and references.

`"reference <type> <name>" [ "handle:output" ]` says: the parameter `<name>` of the shader being bound is the output `output` of the pattern `handle`. The value is one string, split at the last
colon. The type is `float`, `color`, `point`, `vector`, `normal` or `matrix`, and it must be the parameter's own type. An output and a parameter of the same type connect; a `color` output
may feed a `point`, `vector` or `normal` parameter, and the other way round, with a warning (the three numbers are copied as they are). A `varying` output cannot feed a parameter declared
`uniform`, which is the default of an RSL parameter: declare the parameter `varying`. A `uniform` output feeding a `varying` parameter gives the same value at every point.

## Where a name is visible

A reference is looked up **when its own statement is read**, in the attribute block it is in and the blocks around it:

- a pattern defined later, or in a block that has ended, is not found;
- defining a handle again in the same block replaces it for the statements that follow; a `Surface` bound earlier keeps the pattern it used;
- a `Surface` that has been bound keeps working after the block that defined its patterns ends.

`Pattern` is not allowed inside `ObjectBegin` and `ObjectEnd`, as no shader assignment is. Because a reference can only name something that already exists, a pattern cannot read itself.

## What is refused

Every refusal prints one message that names the statement, the parameter, the handle and the reason, leaves the previous shader in place, defines no handle and changes nothing
else in the scene (not even the random numbers of the shaders that follow). The reasons are: an unknown handle, an unknown output (the message lists the pattern's outputs), an unknown
parameter, a type that does not match, a varying output into a uniform parameter, an array or a `string` parameter, a parameter given twice, a `Pattern` that names a light, displacement,
atmosphere or imager shader, a pattern parameter that has the name and type of a declared AOV, and a handle that is empty or looks like a type name. A `reference` given to a light,
`Atmosphere`, `Interior`, `Exterior` or `Imager` shader is refused too: only `Surface`, `Displacement`, `Bxdf` and `Pattern` take references.

## What runs

Only the patterns a shader reads are run, once for each batch of points, in the order of their dependencies, and every pattern runs over every point the shader will see. A pattern works on
a private copy of the shading globals, so what it writes to `Ci`, `N`, `P` and the rest does not leak into the shader that reads it or into the next pattern, and its own `illuminance`, `diffuse`
and `ambient` calls see no light. A primitive variable (a value given on the geometry) fills the parameters of the shader of the statement, never those of a pattern, and a connection wins over a
primitive variable of the same name. The `.rslo` and `.slo` forms of a shader can be mixed in one network, and the images are identical under every camera hider.

A parameter default written in a named space, such as `point "world" (0, 0, 0)`, follows that space over the shutter in a pattern just as it does in any shader.

## Connecting a Bxdf

A Bxdf takes references for its `float` and `color` parameters:

```rib
Pattern "nw_s" "a"
Pattern "nw_color" "c"
Bxdf "plastic" "reference float Kd" [ "a:f" ] "reference color specularcolor" [ "c:c" ]
```

The tree of each point is built from that point's values. A value outside the parameter's range is clamped, as a number you type would be, and openRender gives one warning for the
parameter in each frame. `ior` is the exception that proves the rule: a typed `ior` out of range refuses the statement, but a connected one is clamped at each point, so a frame is never refused, and a
`dielectric` `ior` of 0 or less becomes the smallest number above 0. `ColorSamples` converts a color you type; a color a pattern computes is used as it is. The patterns of a Bxdf run
only when a renderer that wants the trees is installed; without one the object renders as the `Bxdf` page describes, and no pattern runs. See [Closures, Bxdf and closuremode](../closures/).

## Not yet

Reading another shader's values by name across the layers of a network (`getmessage` and `setmessage`), a `pattern` shader type of RSL 2.0, a `reference bxdf` and connections between structures are
not available.

The Python and Lua helpers write the same statements (`ri.Pattern("scale", "sc", {"reference color Kd": "chk:Cout"})`).
