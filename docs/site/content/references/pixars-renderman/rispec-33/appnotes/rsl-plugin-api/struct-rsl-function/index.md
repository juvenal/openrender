---
title: "RslFunction Struct Reference"
draft: true
sidebar: references
weight: 100
# Pixar's text, reproduced under permission (not built until the permission is signed: draft).
---

- [Main Page](../)
- [Classes](../annotated/)
- [Files](../files/)
- [Related Pages](../pages/)

- [Class List](../annotated/)
- [Class Hierarchy](../hierarchy/)
- [Class Members](../functions/)


Each plugin must define an RSL function table, which requires two steps.
[More...](#_details)

`#include <RslPlugin.h>`

[List of all members.](../struct-rsl-function-members/)

<table>
<tr><td></td></tr>
<tr><td colspan="2"><br/><h2>Public Attributes</h2></td></tr>
<tr><td>const char * </td><td><a href="#522649bc87bbedd22620805839547e68">m_prototype</a></td></tr>
<tr><td> </td><td>RSL function prototype.  <a href="#522649bc87bbedd22620805839547e68"></a><br/></td></tr>
<tr><td><a href="../rsl-plugin-8h/#31fcec94fbf92aeff8dd5a1fb8f2e653">RslEntryFunc</a> </td><td><a href="#0896a7c045977649c2e6ae66d469873c">m_entry</a></td></tr>
<tr><td> </td><td>Pointer to entry function.  <a href="#0896a7c045977649c2e6ae66d469873c"></a><br/></td></tr>
<tr><td><a href="../rsl-plugin-8h/#86e92f71ea764f47357ea6bd8ac43408">RslVoidFunc</a> </td><td><a href="#6e0f679732ab61ed3c8a9773369ca758">m_initFunc</a></td></tr>
<tr><td> </td><td>Per-frame initialization function (possibly NULL).  <a href="#6e0f679732ab61ed3c8a9773369ca758"></a><br/></td></tr>
<tr><td><a href="../rsl-plugin-8h/#86e92f71ea764f47357ea6bd8ac43408">RslVoidFunc</a> </td><td><a href="#364fbb3453e2e772078b88c2f8a6fabb">m_cleanupFunc</a></td></tr>
<tr><td> </td><td>Per-frame cleanup function (possibly NULL).  <a href="#364fbb3453e2e772078b88c2f8a6fabb"></a><br/></td></tr>
</table>

---

<a id="_details"></a>

## Detailed Description

Each plugin must define an RSL function table, which requires two steps.

First, a array of [RslFunction]() structs is defined:

```
        static RslFunction myfunctions[] = {
            { "float sqr(float)", sqr_f, NULL, NULL },
            { "color sqr(color)", sqr_c, NULL, NULL },
            { "point mynoise(point)", mynoise, noiseinit, noisedelete },
            NULL
        };
```

Each [RslFunction]() specifies the prototype(s) of a shadeop, along a pointer to its entry function. Overloaded shadeops have multiple entries with different prototypes (which might share the same entry point since colors, points, and vectors have the same representation). The last entry of the array should be NULL.

Each [RslFunction]() can also have an optional associated init and cleanup function. The init function is called once per frame in a thread safe way for EACH function it is associated with. Likewise each cleanup function is called once at the end of frame for EACH associated function. The cleanup function will ONLY be called for a function with an associated init function.

Next, the [RslFunctionTable](../struct-rsl-function-table/) is constructed. It must be called "RslPublicFunctions" and it should be exported. In addition to specifying the array of entry functions, an optional initialization and cleanup function may be provided.

```
        RSLEXPORT RslFunctionTable RslPublicFunctions(myfunctions, myinit, mycleanup);
```

The initialization function is executed the first time any function in the pluginis called in a given frame, and the cleanup function is called at the end of the frame.

Note that the plugin table must be declared with RSLEXPORT under Windows. This declaration has no effect on other platforms, so it's a good idea to always include it for portability.

---

## Member Data Documentation

<a id="364fbb3453e2e772078b88c2f8a6fabb"></a>

[RslVoidFunc](../rsl-plugin-8h/#86e92f71ea764f47357ea6bd8ac43408) [RslFunction::m\_cleanupFunc](#364fbb3453e2e772078b88c2f8a6fabb)

Per-frame cleanup function (possibly NULL).

<a id="0896a7c045977649c2e6ae66d469873c"></a>

[RslEntryFunc](../rsl-plugin-8h/#31fcec94fbf92aeff8dd5a1fb8f2e653) [RslFunction::m\_entry](#0896a7c045977649c2e6ae66d469873c)

Pointer to entry function.

<a id="6e0f679732ab61ed3c8a9773369ca758"></a>

[RslVoidFunc](../rsl-plugin-8h/#86e92f71ea764f47357ea6bd8ac43408) [RslFunction::m\_initFunc](#6e0f679732ab61ed3c8a9773369ca758)

Per-frame initialization function (possibly NULL).

<a id="522649bc87bbedd22620805839547e68"></a>

const char\* [RslFunction::m\_prototype](#522649bc87bbedd22620805839547e68)

RSL function prototype.

---

The documentation for this struct was generated from the following file:

- [RslPlugin.h](../rsl-plugin-8h-source/)

---

Generated on Wed May 10 15:56:09 2006 for PRManHeaders by 
[![doxygen](doxygen.png)](http://www.doxygen.org/index.html) 1.4.6

{{< pixar-permission >}}
