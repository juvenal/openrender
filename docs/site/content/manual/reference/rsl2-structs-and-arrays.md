---
title: "Structs and resizable arrays (RSL 2.0)"
date: 2026-12-30
---

openRender compiles the first part of RSL 2.0: **structs**, which group values under one name, and **resizable arrays**, whose
length changes while the shader runs. Both work in every shader type (surface, displacement, light, volume, imager and pattern
nodes), in `.rslo` and `.slo`, on every hider. The rest of RSL 2.0, such as class shaders and co-shaders, is not compiled yet (see
[What is not compiled yet](#what-is-not-compiled-yet)). What Pixar's RSL 2.0 is, and where its documents are, is on the
[RSL 2.0](/references/pixars-renderman/rsl-2) reference page.

A shader that uses none of this compiles as it always did.

## Compiling

`oshader` finds out by itself which level a shader needs. When the source defines a struct or declares a resizable array, it
is compiled as RSL 2.0, otherwise as RSL 1. You can force the level: `oshader -std=rsl2` always compiles as RSL 2.0, and
`oshader -std=rsl1` compiles as RSL 1, where a struct or a resizable array is a syntax error.

`struct` is a keyword, and `->` an operator, only at the RSL 2.0 level, so an RSL 1 shader that has a variable named `struct`
still compiles. `.` is the dot product at both levels.

Every compiled shader records its language level: `1.0` for a shader that stays within RISpec 3.2 and `2.0` for one that
goes beyond it. `sloinfo` prints it:

```
$ sloinfo layers.rslo
surface "layers"
	language "2.0"
```

openRender 1.4 and older refuse these shaders with a version-mismatch error: compile your shaders with the `oshader` of the
openRender that renders them (see [Version management](/manual/reference/version-management)).

## Structs

A struct is a type made of named members. Every member has a default value, and is uniform unless you declare it `varying`:

```
struct Layer {
    uniform float weight = 1;
    uniform color tint = color(1, 1, 1);
    varying float mask = 0;
};

Layer blend(Layer a; Layer b)
{
    return Layer("weight", a->weight + b->weight,
                 "tint", (a->tint + b->tint) / 2,
                 "mask", max(a->mask, b->mask));
}

surface layers()
{
    Layer base = Layer("weight", 2, "mask", s);
    Layer top = Layer("tint", color(1, 0, 0), "mask", t);
    Layer both = blend(base, top);
    Ci = both->tint * both->mask;
    Oi = Os;
}
```

- **Defining one.** Each member needs a constant default; an expression of constants such as `2 * PI` is fine. A member of a
  struct type takes that struct's defaults, and you cannot give it others. The semicolon after the closing brace is optional.
- **Where.** A struct can be defined wherever a function can: at the top of a file, in an included header, or inside a function,
  where it is known only in that function. Define it before you use it. Defining the same struct twice in the same way is allowed;
  two different definitions with one name in the same scope are an error.
- **Building a value.** The struct's name is also its constructor. It takes name and value pairs in any order, and a member you
  leave out keeps its default: `Layer("tint", color(1, 0, 0))`. The names must be written as strings in the call, and a
  misspelt name is a compile error. Write a local as `Layer x = Layer("weight", 2);`.
- **Members.** `x->weight` reads or writes a member. `->` binds tighter than any other operator, so `-x->weight` is
  `-(x->weight)`. It reaches into nested structs and arrays: `a->b->c`, `list[i]->tint`, `blend(p, q)->mask`.
- **Starting values.** A struct variable starts at its defaults every time its declaration runs, so one declared inside a loop
  starts again at each pass.
- **Assigning and comparing.** `=` copies the whole struct. `==` and `!=` compare it member by member; the result is varying
  when a member is varying.
- **Functions.** A struct can be a function parameter or the value a function returns. An `output` struct parameter changes
  the caller's variable.
- **Arrays of structs.** `Layer stack[3];` holds three layers at their defaults. `Layer stack[3] = { Layer("weight", 2) };`
  fills all three from one value, and a list of three values sets each one.

A struct has no storage class of its own: `uniform Layer x;` and `varying Layer x;` are errors. Write `uniform` or `varying`
on the members instead.

These are not accepted with structs:

- a struct as a shader parameter or a shader output;
- a struct in a DSO shadeop, as an argument or in the prototype;
- a struct in `surface()`, `displacement()` and the other message-passing calls;
- a resizable array as a member of a struct;
- `?:` with struct values.

## Resizable arrays

A local array declared with no length, or with a length that is not a constant, is resizable:

```
float a[];                 // empty
float b[n];                // n elements, all 0; n must be uniform
float c[] = {1, 2, 3};     // three elements
Layer d[];                 // a resizable array of structs
```

Only local variables can be resizable. A shader parameter never is, and an array whose length is a constant, `float e[6]` or
`float f[2 * 3]`, stays fixed. A function parameter declared `float v[]` accepts a fixed array as well as a resizable one.

Six built-in functions work with them:

| Function | What it does |
|---|---|
| `arraylength(a)` | the number of elements |
| `capacity(a)` | how many elements `a` can hold before it has to grow |
| `resize(a, n)` | sets the length to `n`; new elements are 0, `""` or the struct's defaults |
| `reserve(a, n)` | makes room for `n` elements without changing the length |
| `push(a, v)` | adds `v` at the end |
| `pop(a)` | removes the last element and returns it |

A function of your own with one of these names is called in place of the built-in one.

This shader collects values in a loop and adds them up:

```
surface stack(uniform float n = 5)
{
    uniform float samples[];
    uniform float i;
    for (i = 0; i < n; i += 1)
        push(samples, i * 0.25);
    uniform float sum = 0;
    for (i = 0; i < arraylength(samples); i += 1)
        sum += samples[i];
    Ci = sum / 2.5;
    Oi = Os;
}
```

`=` on two whole arrays copies every element, and a resizable array takes the other's length. `==` and `!=` compare every
element, and arrays of different lengths are never equal. This also works in an RSL 1 shader, where it makes the shader's
language `2.0`. Anywhere else, a whole array cannot stand for one value: assigning a single value to a whole array or
a whole array to a single value, arithmetic such as `a + 1` or `a += b`, a condition, a cast such as `color(a)`,
`return a` from a function that returns one value, and an array given to a single-value parameter are compile errors,
at both levels:

```
plus.sl(4) Error: a whole array cannot be used with "+": "a"
```

### The length is the same at every point

An array has one length for all the points being shaded, even when its elements are varying. Its length cannot change in code
that only some of the points run: the branches of an `if` whose condition is varying, a loop whose condition is varying, and
the bodies of `illuminance`, `illuminate`, `solar` and `gather`. This shader does not compile:

```
surface varpush()
{
    float a[];
    if (s > 0.5)
        push(a, s);
    Ci = arraylength(a);
}
```

```
varpush.sl(5) Error: "push" on "a" is under a varying condition; the length of an array is uniform (declare the loop counter or the condition "uniform")
```

A loop that pushes needs a `uniform` counter, as in `stack` above. An array declared inside such a region may change length
there, because only the points that run the region can see it.

### Limit and memory

A resizable array holds at most 4096 elements. Each array starts empty every time the shader runs, and its memory is given back
when the shader finishes, so nothing is kept from one point, grid or frame to the next.

## Checked access

In a shader compiled as RSL 2.0, every array access is checked. A bad access does not stop the render: it reports one message
for each shader and each kind of problem, and the shader goes on with a safe value.

| Problem | Message | What happens |
|---|---|---|
| An index outside the array | `<shader>: array index <i> is outside [0, <n>)` | a read gives 0 or `""`; a write is dropped |
| `pop` of an empty array | `<shader>: pop of an empty array` | it returns 0 or `""` |
| A negative or invalid length | `<shader>: array length <n> is not valid` | the array is left as it was |
| A length over 4096 | `<shader>: array length <n> is over the limit of 4096` | the array is left as it was |
| Copying a resizable array into a fixed array of another length | `<shader>: cannot copy an array of length <n> to one of length <m>` | the destination is left as it was |

For example, `float a[] = {1, 2, 3};` followed by a read of `a[5]` prints, once:

```
oob: array index 5 is outside [0, 3)
```

When several threads render, the index a message names can differ between runs; the number of messages and the image do not.

Arrays in a shader compiled as RSL 1 are not checked: an index outside the array still reads or writes memory next to it.

### Guarding an index

RSL has no short-circuit `&&` or `||`: both sides are always evaluated. So `i < arraylength(a) && a[i] != 0` still reads
`a[i]` when `i` is too large, and reports it. Use nested `if` statements:

```
if (k < arraylength(a)) {
    if (a[k] != 0)
        v = a[k];
}
```

## What is not compiled yet

`oshader` refuses the rest of RSL 2.0 by name, with one error that says which construct it found, for example:

```
plastic2.sl(1) Error: not supported by this library version yet: a class shader (planned for spec 045)
```

The constructs refused this way are class shaders, shader methods, struct member functions, struct inheritance, `this`, scope
resolution (`::`) and private struct members. Co-shaders and the rest of RSL 2.0 come later; the [Roadmap](/roadmap) has the
order.

Two more limits:

- Shaders compiled separately are not checked against each other's struct definitions. Keep one definition per struct, in a
  header that every shader includes.
- Resizable arrays cannot yet be used with `spline`, the message-passing calls, DSO shadeops or `getlights`.

See also: [Shading language functions](/manual/reference/sl-functions), [the compiler library](/manual/reference/compiler-library)
and [the RSL 2.0 reference page](/references/pixars-renderman/rsl-2).
