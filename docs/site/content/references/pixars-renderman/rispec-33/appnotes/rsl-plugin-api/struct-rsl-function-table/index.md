---
title: "RslFunctionTable Struct Reference"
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


Each plugin should define an [RslFunctionTable]() called "RslPublicFunctions".
[More...](#_details)

`#include <RslPlugin.h>`

[List of all members.](../struct-rsl-function-table-members/)

<table>
<tr><td></td></tr>
<tr><td colspan="2"><br/><h2>Public Member Functions</h2></td></tr>
<tr><td> </td><td><a href="#c1adcf00312f00a2cc8f04bb29053997">RslFunctionTable</a> (const <a href="../struct-rsl-function/">RslFunction</a> *functions, <a href="../rsl-plugin-8h/#86e92f71ea764f47357ea6bd8ac43408">RslVoidFunc</a> init=NULL, <a href="../rsl-plugin-8h/#86e92f71ea764f47357ea6bd8ac43408">RslVoidFunc</a> cleanup=NULL)</td></tr>
<tr><td> </td><td>Constructor.  <a href="#c1adcf00312f00a2cc8f04bb29053997"></a><br/></td></tr>
<tr><td colspan="2"><br/><h2>Public Attributes</h2></td></tr>
<tr><td>const <a href="../struct-rsl-function/">RslFunction</a> * </td><td><a href="#cab393ae5613c2394f1349e9d6d08fdc">m_functions</a></td></tr>
<tr><td> </td><td>The function table.  <a href="#cab393ae5613c2394f1349e9d6d08fdc"></a><br/></td></tr>
<tr><td>const char </td><td><a href="#e27df6464ee89ce36638798e4a2ac8f6">m_version</a></td></tr>
<tr><td> </td><td>Plugin API version number (for internal use only).  <a href="#e27df6464ee89ce36638798e4a2ac8f6"></a><br/></td></tr>
<tr><td><a href="../rsl-plugin-8h/#86e92f71ea764f47357ea6bd8ac43408">RslVoidFunc</a> </td><td><a href="#1883c3ec032f7f9135db61f314b9b00e">m_initFunc</a></td></tr>
<tr><td> </td><td>Per-frame initialization function (possibly NULL).  <a href="#1883c3ec032f7f9135db61f314b9b00e"></a><br/></td></tr>
<tr><td><a href="../rsl-plugin-8h/#86e92f71ea764f47357ea6bd8ac43408">RslVoidFunc</a> </td><td><a href="#44effe19ccdfbc7bc0f9851f1e765ebd">m_cleanupFunc</a></td></tr>
<tr><td> </td><td>Per-frame cleanup function (possibly NULL).  <a href="#44effe19ccdfbc7bc0f9851f1e765ebd"></a><br/></td></tr>
</table>

---

<a id="_details"></a>

## Detailed Description

Each plugin should define an [RslFunctionTable]() called "RslPublicFunctions".

**See also:**
:   [RslFunction](../struct-rsl-function/)

---

## Constructor & Destructor Documentation

<a id="c1adcf00312f00a2cc8f04bb29053997"></a>

<table>
<tr>
<td>
<table>
<tr>
<td>RslFunctionTable::RslFunctionTable           </td>
<td>( </td>
<td>const <a href="../struct-rsl-function/">RslFunction</a> * </td>
<td> <em>functions</em>, </td>
</tr>
<tr>
<td></td>
<td></td>
<td><a href="../rsl-plugin-8h/#86e92f71ea764f47357ea6bd8ac43408">RslVoidFunc</a> </td>
<td> <em>init</em> = <code>NULL</code>, </td>
</tr>
<tr>
<td></td>
<td></td>
<td><a href="../rsl-plugin-8h/#86e92f71ea764f47357ea6bd8ac43408">RslVoidFunc</a> </td>
<td> <em>cleanup</em> = <code>NULL</code></td>
</tr>
<tr>
<td></td>
<td>) </td>
<td colspan="2"><code> [inline]</code></td>
</tr>
</table>
</td>
</tr>
</table>

Constructor.

---

## Member Data Documentation

<a id="44effe19ccdfbc7bc0f9851f1e765ebd"></a>

[RslVoidFunc](../rsl-plugin-8h/#86e92f71ea764f47357ea6bd8ac43408) [RslFunctionTable::m\_cleanupFunc](#44effe19ccdfbc7bc0f9851f1e765ebd)

Per-frame cleanup function (possibly NULL).

<a id="cab393ae5613c2394f1349e9d6d08fdc"></a>

const [RslFunction](../struct-rsl-function/)\* [RslFunctionTable::m\_functions](#cab393ae5613c2394f1349e9d6d08fdc)

The function table.

<a id="1883c3ec032f7f9135db61f314b9b00e"></a>

[RslVoidFunc](../rsl-plugin-8h/#86e92f71ea764f47357ea6bd8ac43408) [RslFunctionTable::m\_initFunc](#1883c3ec032f7f9135db61f314b9b00e)

Per-frame initialization function (possibly NULL).

<a id="e27df6464ee89ce36638798e4a2ac8f6"></a>

const char [RslFunctionTable::m\_version](#e27df6464ee89ce36638798e4a2ac8f6)

Plugin API version number (for internal use only).

---

The documentation for this struct was generated from the following file:

- [RslPlugin.h](../rsl-plugin-8h-source/)

---

Generated on Wed May 10 15:56:09 2006 for PRManHeaders by 
[![doxygen](doxygen.png)](http://www.doxygen.org/index.html) 1.4.6

{{< pixar-permission >}}
