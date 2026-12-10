---
title: "RslPlugin.h File Reference"
draft: true
sidebar: references
weight: 100
# Pixar's text, reproduced under permission (not built until the permission is signed: draft).
---

- [Main Page](../)
- [Classes](../annotated/)
- [Files](../files/)
- [Related Pages](../pages/)

- [File List](../files/)
- [File Members](../globals/)


`#include "ri.h"`
`#include "RixInterfaces.h"`

[Go to the source code of this file.](../rsl-plugin-8h-source/)

<table>
<tr><td></td></tr>
<tr><td colspan="2"><br/><h2>Classes</h2></td></tr>
<tr><td>class  </td><td><a href="../class-rsl-context/">RslContext</a></td></tr>
<tr><td> </td><td><a href="../class-rsl-context/">RslContext</a> contains the grid data required to execute a shadeop.  <a href="../class-rsl-context/#_details">More...</a><br/></td></tr>
<tr><td>class  </td><td><a href="../class-rsl-arg/">RslArg</a></td></tr>
<tr><td> </td><td>An array of <a href="../class-rsl-arg/">RslArg</a> pointers is passed to the RSL plugin function.  <a href="../class-rsl-arg/#_details">More...</a><br/></td></tr>
<tr><td>class  </td><td><a href="../class-rsl-iter/">RslIter&lt; T &gt;</a></td></tr>
<tr><td> </td><td>An iterator is used to access grid data.  <a href="../class-rsl-iter/#_details">More...</a><br/></td></tr>
<tr><td>class  </td><td><a href="../class-rsl-array-iter/">RslArrayIter&lt; T &gt;</a></td></tr>
<tr><td> </td><td>An iterator for array arguments.  <a href="../class-rsl-array-iter/#_details">More...</a><br/></td></tr>
<tr><td>struct  </td><td><a href="../struct-rsl-function/">RslFunction</a></td></tr>
<tr><td> </td><td>Each plugin must define an RSL function table, which requires two steps.  <a href="../struct-rsl-function/#_details">More...</a><br/></td></tr>
<tr><td>struct  </td><td><a href="../struct-rsl-function-table/">RslFunctionTable</a></td></tr>
<tr><td> </td><td>Each plugin should define an <a href="../struct-rsl-function-table/">RslFunctionTable</a> called "RslPublicFunctions".  <a href="../struct-rsl-function-table/#_details">More...</a><br/></td></tr>
<tr><td colspan="2"><br/><h2>Defines</h2></td></tr>
<tr><td>#define </td><td><a href="#d059652366bc2660cc47d17b01182601">RSL_PLUGIN_VERSION</a>   2</td></tr>
<tr><td> </td><td>Plugin API version number.  <a href="#d059652366bc2660cc47d17b01182601"></a><br/></td></tr>
<tr><td>#define </td><td><a href="#8b3e2288a69124fb7d589516da6b6246">RSLEXPORT</a></td></tr>
<tr><td> </td><td>Under Windows, the plugin table must be declared with RSLEXPORT.  <a href="#8b3e2288a69124fb7d589516da6b6246"></a><br/></td></tr>
<tr><td colspan="2"><br/><h2>Typedefs</h2></td></tr>
<tr><td>typedef unsigned int </td><td><a href="#ee0248ac86e6307b0a570730e5bfe886">RslRunFlag</a></td></tr>
<tr><td> </td><td>Most shadeops should use iterators to access data, but those that don't use runflags to determine which grid points are active.  <a href="#ee0248ac86e6307b0a570730e5bfe886"></a><br/></td></tr>
<tr><td>typedef unsigned int </td><td><a href="#965fcf693f6bee89610cea4949bf6ffc">RslIncrType</a></td></tr>
<tr><td> </td><td>Iterators use an accelaration structure involving small increments.  <a href="#965fcf693f6bee89610cea4949bf6ffc"></a><br/></td></tr>
<tr><td>typedef int(* </td><td><a href="#31fcec94fbf92aeff8dd5a1fb8f2e653">RslEntryFunc</a> )(class <a href="../class-rsl-context/">RslContext</a> *ctx, int argc, const class <a href="../class-rsl-arg/">RslArg</a> **argv)</td></tr>
<tr><td> </td><td>An RSL plugin function takes a context, number of arguments, and an array of arguments.  <a href="#31fcec94fbf92aeff8dd5a1fb8f2e653"></a><br/></td></tr>
<tr><td>typedef <a href="../class-rsl-iter/">RslIter</a>&lt; RtFloat &gt; </td><td><a href="#c16ddfaf80006385edbaecaa112e8137">RslFloatIter</a></td></tr>
<tr><td> </td><td>Float iterator.  <a href="#c16ddfaf80006385edbaecaa112e8137"></a><br/></td></tr>
<tr><td>typedef <a href="../class-rsl-iter/">RslIter</a>&lt; RtString &gt; </td><td><a href="#67bd231a04c3d75b5e9d5cfff07b65f9">RslStringIter</a></td></tr>
<tr><td> </td><td>String iterator.  <a href="#67bd231a04c3d75b5e9d5cfff07b65f9"></a><br/></td></tr>
<tr><td>typedef <a href="../class-rsl-iter/">RslIter</a>&lt; RtColor &gt; </td><td><a href="#9cdd5104de44c6bead57a3526e7cefc8">RslColorIter</a></td></tr>
<tr><td> </td><td>Color iterator.  <a href="#9cdd5104de44c6bead57a3526e7cefc8"></a><br/></td></tr>
<tr><td>typedef <a href="../class-rsl-iter/">RslIter</a>&lt; RtVector &gt; </td><td><a href="#2d46dd2f2e2770e25e5bbbf033e7ceef">RslVectorIter</a></td></tr>
<tr><td> </td><td>Vector iterator.  <a href="#2d46dd2f2e2770e25e5bbbf033e7ceef"></a><br/></td></tr>
<tr><td>typedef <a href="../class-rsl-iter/">RslIter</a>&lt; RtNormal &gt; </td><td><a href="#2ef53d2df1da074637f13427c6219c36">RslNormalIter</a></td></tr>
<tr><td> </td><td>Normal iterator.  <a href="#2ef53d2df1da074637f13427c6219c36"></a><br/></td></tr>
<tr><td>typedef <a href="../class-rsl-iter/">RslIter</a>&lt; RtPoint &gt; </td><td><a href="#eb6ddae7f22a63a92fefd5db7bf8a6df">RslPointIter</a></td></tr>
<tr><td> </td><td>Point iterator.  <a href="#eb6ddae7f22a63a92fefd5db7bf8a6df"></a><br/></td></tr>
<tr><td>typedef <a href="../class-rsl-iter/">RslIter</a>&lt; RtMatrix &gt; </td><td><a href="#7cafb891b77f18feba2446af62f22287">RslMatrixIter</a></td></tr>
<tr><td> </td><td>Matrix iterator.  <a href="#7cafb891b77f18feba2446af62f22287"></a><br/></td></tr>
<tr><td>typedef <a href="../class-rsl-array-iter/">RslArrayIter</a>&lt; RtFloat &gt; </td><td><a href="#7225a81a7efde0c13a80b1a3afb74cd5">RslFloatArrayIter</a></td></tr>
<tr><td> </td><td>Float array iterator.  <a href="#7225a81a7efde0c13a80b1a3afb74cd5"></a><br/></td></tr>
<tr><td>typedef <a href="../class-rsl-array-iter/">RslArrayIter</a>&lt; RtString &gt; </td><td><a href="#8c4f3e5e2a82de8377d4563f6f88d620">RslStringArrayIter</a></td></tr>
<tr><td> </td><td>String array iterator.  <a href="#8c4f3e5e2a82de8377d4563f6f88d620"></a><br/></td></tr>
<tr><td>typedef <a href="../class-rsl-array-iter/">RslArrayIter</a>&lt; RtColor &gt; </td><td><a href="#5e19170bdca86a40c3db2f56c9530aad">RslColorArrayIter</a></td></tr>
<tr><td> </td><td>Color array iterator.  <a href="#5e19170bdca86a40c3db2f56c9530aad"></a><br/></td></tr>
<tr><td>typedef <a href="../class-rsl-array-iter/">RslArrayIter</a>&lt; RtVector &gt; </td><td><a href="#89ef8b989984b91ab3ab1fbb8cbb5c3e">RslVectorArrayIter</a></td></tr>
<tr><td> </td><td>Vector array iterator.  <a href="#89ef8b989984b91ab3ab1fbb8cbb5c3e"></a><br/></td></tr>
<tr><td>typedef <a href="../class-rsl-array-iter/">RslArrayIter</a>&lt; RtNormal &gt; </td><td><a href="#1abe57ff983833f4724c81b4076497e1">RslNormalArrayIter</a></td></tr>
<tr><td> </td><td>Normal array iterator.  <a href="#1abe57ff983833f4724c81b4076497e1"></a><br/></td></tr>
<tr><td>typedef <a href="../class-rsl-array-iter/">RslArrayIter</a>&lt; RtPoint &gt; </td><td><a href="#7f606536d672cafeb178b1189d073002">RslPointArrayIter</a></td></tr>
<tr><td> </td><td>Point array iterator.  <a href="#7f606536d672cafeb178b1189d073002"></a><br/></td></tr>
<tr><td>typedef <a href="../class-rsl-array-iter/">RslArrayIter</a>&lt; RtMatrix &gt; </td><td><a href="#08467f13dd7a321e5e44def97be95734">RslMatrixArrayIter</a></td></tr>
<tr><td> </td><td>Matrix array iterator.  <a href="#08467f13dd7a321e5e44def97be95734"></a><br/></td></tr>
<tr><td>typedef void(* </td><td><a href="#86e92f71ea764f47357ea6bd8ac43408">RslVoidFunc</a> )(RixContext *context)</td></tr>
<tr><td> </td><td>A per-frame init/cleanup function takes an RixContext, which allows it to obtain interfaces for reporting errors, accessing global RixStorage, etc.  <a href="#86e92f71ea764f47357ea6bd8ac43408"></a><br/></td></tr>
</table>

---

<a id="_details"></a>

## Detailed Description

---

## Define Documentation

<a id="d059652366bc2660cc47d17b01182601"></a>

#define RSL\_PLUGIN\_VERSION   2

Plugin API version number.

<a id="8b3e2288a69124fb7d589516da6b6246"></a>

#define RSLEXPORT

Under Windows, the plugin table must be declared with RSLEXPORT.

For example:

```
       RSLEXPORT RslFunction RslPublicFunctions = ...
```

This declaration has no effect on other platforms, so it's a good idea to always include it for portability.

---

## Typedef Documentation

<a id="5e19170bdca86a40c3db2f56c9530aad"></a>

typedef [RslArrayIter](../class-rsl-array-iter/)&lt;RtColor> [RslColorArrayIter](../class-rsl-array-iter/)

Color array iterator.

<a id="9cdd5104de44c6bead57a3526e7cefc8"></a>

typedef [RslIter](../class-rsl-iter/)&lt;RtColor> [RslColorIter](../class-rsl-iter/)

Color iterator.

<a id="31fcec94fbf92aeff8dd5a1fb8f2e653"></a>

typedef int(\* [RslEntryFunc](#31fcec94fbf92aeff8dd5a1fb8f2e653))(class [RslContext](../class-rsl-context/) \*ctx, int argc, const class [RslArg](../class-rsl-arg/) \*\*argv)

An RSL plugin function takes a context, number of arguments, and an array of arguments.

A non-zero return value indicates an error.

<a id="7225a81a7efde0c13a80b1a3afb74cd5"></a>

typedef [RslArrayIter](../class-rsl-array-iter/)&lt;RtFloat> [RslFloatArrayIter](../class-rsl-array-iter/)

Float array iterator.

<a id="c16ddfaf80006385edbaecaa112e8137"></a>

typedef [RslIter](../class-rsl-iter/)&lt;RtFloat> [RslFloatIter](../class-rsl-iter/)

Float iterator.

<a id="965fcf693f6bee89610cea4949bf6ffc"></a>

typedef unsigned int [RslIncrType](#965fcf693f6bee89610cea4949bf6ffc)

Iterators use an accelaration structure involving small increments.

<a id="08467f13dd7a321e5e44def97be95734"></a>

typedef [RslArrayIter](../class-rsl-array-iter/)&lt;RtMatrix> [RslMatrixArrayIter](../class-rsl-array-iter/)

Matrix array iterator.

<a id="7cafb891b77f18feba2446af62f22287"></a>

typedef [RslIter](../class-rsl-iter/)&lt;RtMatrix> [RslMatrixIter](../class-rsl-iter/)

Matrix iterator.

<a id="1abe57ff983833f4724c81b4076497e1"></a>

typedef [RslArrayIter](../class-rsl-array-iter/)&lt;RtNormal> [RslNormalArrayIter](../class-rsl-array-iter/)

Normal array iterator.

<a id="2ef53d2df1da074637f13427c6219c36"></a>

typedef [RslIter](../class-rsl-iter/)&lt;RtNormal> [RslNormalIter](../class-rsl-iter/)

Normal iterator.

<a id="7f606536d672cafeb178b1189d073002"></a>

typedef [RslArrayIter](../class-rsl-array-iter/)&lt;RtPoint> [RslPointArrayIter](../class-rsl-array-iter/)

Point array iterator.

<a id="eb6ddae7f22a63a92fefd5db7bf8a6df"></a>

typedef [RslIter](../class-rsl-iter/)&lt;RtPoint> [RslPointIter](../class-rsl-iter/)

Point iterator.

<a id="ee0248ac86e6307b0a570730e5bfe886"></a>

typedef unsigned int [RslRunFlag](#ee0248ac86e6307b0a570730e5bfe886)

Most shadeops should use iterators to access data, but those that don't use runflags to determine which grid points are active.

<a id="8c4f3e5e2a82de8377d4563f6f88d620"></a>

typedef [RslArrayIter](../class-rsl-array-iter/)&lt;RtString> [RslStringArrayIter](../class-rsl-array-iter/)

String array iterator.

<a id="67bd231a04c3d75b5e9d5cfff07b65f9"></a>

typedef [RslIter](../class-rsl-iter/)&lt;RtString> [RslStringIter](../class-rsl-iter/)

String iterator.

<a id="89ef8b989984b91ab3ab1fbb8cbb5c3e"></a>

typedef [RslArrayIter](../class-rsl-array-iter/)&lt;RtVector> [RslVectorArrayIter](../class-rsl-array-iter/)

Vector array iterator.

<a id="2d46dd2f2e2770e25e5bbbf033e7ceef"></a>

typedef [RslIter](../class-rsl-iter/)&lt;RtVector> [RslVectorIter](../class-rsl-iter/)

Vector iterator.

<a id="86e92f71ea764f47357ea6bd8ac43408"></a>

typedef void(\* [RslVoidFunc](#86e92f71ea764f47357ea6bd8ac43408))(RixContext \*context)

A per-frame init/cleanup function takes an RixContext, which allows it to obtain interfaces for reporting errors, accessing global RixStorage, etc.

---

Generated on Wed May 10 15:56:09 2006 for PRManHeaders by 
[![doxygen](doxygen.png)](http://www.doxygen.org/index.html) 1.4.6

{{< pixar-permission >}}
