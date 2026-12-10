---
title: "RslArg Class Reference"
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


An array of [RslArg]() pointers is passed to the RSL plugin function.
[More...](#_details)

`#include <RslPlugin.h>`

[List of all members.](../class-rsl-arg-members/)

<table>
<tr><td></td></tr>
<tr><td colspan="2"><br/><h2>Public Member Functions</h2></td></tr>
<tr><td>virtual </td><td><a href="#aee4dc54638efced30233cd1a75665c4">~RslArg</a> ()</td></tr>
<tr><td> </td><td>Virtual destructor.  <a href="#aee4dc54638efced30233cd1a75665c4"></a><br/></td></tr>
<tr><td>virtual bool </td><td><a href="#a99b0573ed9a8017b6a86e79a8a5329e">IsFloat</a> () const =0</td></tr>
<tr><td> </td><td>Returns true if this argument is a float.  <a href="#a99b0573ed9a8017b6a86e79a8a5329e"></a><br/></td></tr>
<tr><td>virtual bool </td><td><a href="#0ea5e0a5924599884a43477b4f68f3b5">IsPoint</a> () const =0</td></tr>
<tr><td> </td><td>Returns true if this argument is a point.  <a href="#0ea5e0a5924599884a43477b4f68f3b5"></a><br/></td></tr>
<tr><td>virtual bool </td><td><a href="#b8722ebba8ac628d3b27e0a60c49519e">IsVector</a> () const =0</td></tr>
<tr><td> </td><td>Returns true if this argument is a vector.  <a href="#b8722ebba8ac628d3b27e0a60c49519e"></a><br/></td></tr>
<tr><td>virtual bool </td><td><a href="#10b6d8078e03f24f468039dd02a195da">IsColor</a> () const =0</td></tr>
<tr><td> </td><td>Returns true if this argument is a color.  <a href="#10b6d8078e03f24f468039dd02a195da"></a><br/></td></tr>
<tr><td>virtual bool </td><td><a href="#528057df57a13e5639d8cbde9eaae28f">IsString</a> () const =0</td></tr>
<tr><td> </td><td>Returns true if this argument is a string.  <a href="#528057df57a13e5639d8cbde9eaae28f"></a><br/></td></tr>
<tr><td>virtual bool </td><td><a href="#4186d3449f8ec1673e7b40f630320cf9">IsMatrix</a> () const =0</td></tr>
<tr><td> </td><td>Returns true if this argument is a matrix.  <a href="#4186d3449f8ec1673e7b40f630320cf9"></a><br/></td></tr>
<tr><td>virtual bool </td><td><a href="#1a3e0871823772d346de315e815b934e">IsArray</a> () const =0</td></tr>
<tr><td> </td><td>Returns true if this argument is an array.  <a href="#1a3e0871823772d346de315e815b934e"></a><br/></td></tr>
<tr><td>virtual bool </td><td><a href="#cd82516f1e434679ad21cdbc32c69b59">IsVarying</a> () const =0</td></tr>
<tr><td> </td><td>Returns true if this argument is varying.  <a href="#cd82516f1e434679ad21cdbc32c69b59"></a><br/></td></tr>
<tr><td>virtual int </td><td><a href="#4b0afb0efe82b251b05fe9a46aa1f3ba">GetArrayLength</a> () const =0</td></tr>
<tr><td> </td><td>Get the length of an array argument.  <a href="#4b0afb0efe82b251b05fe9a46aa1f3ba"></a><br/></td></tr>
<tr><td>virtual unsigned int </td><td><a href="#40cfa4d99c9591a173f9999b7d4fa63d">NumValues</a> () const =0</td></tr>
<tr><td> </td><td>Get the number of values for this argument.  <a href="#40cfa4d99c9591a173f9999b7d4fa63d"></a><br/></td></tr>
<tr><td>virtual void </td><td><a href="#c96efea783087822b3a35eb7218fa5bd">GetData</a> (float **data, int *stride) const =0</td></tr>
<tr><td> </td><td>Get the raw data pointer for this argument from the given context, along with the stride, which specifies how much to increment the pointer on each iteration.  <a href="#c96efea783087822b3a35eb7218fa5bd"></a><br/></td></tr>
<tr><td colspan="2"><br/><h2>Static Public Member Functions</h2></td></tr>
<tr><td>static unsigned int </td><td><a href="#38320a2807678b974d751a5f86c5468a">NumValues</a> (int argc, const <a href="">RslArg</a> **argv)</td></tr>
<tr><td> </td><td>Get the maximum number of values for the given arguments.  <a href="#38320a2807678b974d751a5f86c5468a"></a><br/></td></tr>
<tr><td colspan="2"><br/><h2>Friends</h2></td></tr>
<tr><td><a><a id="86e088d3eb2fd56180854fee27136cef"></a></a>
class </td><td><a href="#86e088d3eb2fd56180854fee27136cef">RslIter</a></td></tr>
<tr><td><a><a id="a2cb72e91f364f642733aab7d1faa64d"></a></a>
class </td><td><a href="#a2cb72e91f364f642733aab7d1faa64d">RslArrayIter</a></td></tr>
</table>

---

<a id="_details"></a>

## Detailed Description

An array of [RslArg]() pointers is passed to the RSL plugin function.

The result parameter is always the first argument.

---

## Constructor & Destructor Documentation

<a id="aee4dc54638efced30233cd1a75665c4"></a>

virtual RslArg::~RslArg

(

)

`[inline, virtual]`

Virtual destructor.

---

## Member Function Documentation

<a id="4b0afb0efe82b251b05fe9a46aa1f3ba"></a>

virtual int RslArg::GetArrayLength

(

)

const `[pure virtual]`

Get the length of an array argument.

The result is undefined if this argument is not an array (call IsArray first).

<a id="c96efea783087822b3a35eb7218fa5bd"></a>

<table>
<tr>
<td>
<table>
<tr>
<td>virtual void RslArg::GetData           </td>
<td>( </td>
<td>float ** </td>
<td> <em>data</em>, </td>
</tr>
<tr>
<td></td>
<td></td>
<td>int * </td>
<td> <em>stride</em></td>
</tr>
<tr>
<td></td>
<td>) </td>
<td colspan="2"> const<code> [pure virtual]</code></td>
</tr>
</table>
</td>
</tr>
</table>

Get the raw data pointer for this argument from the given context, along with the stride, which specifies how much to increment the pointer on each iteration.

(The stride is zero if the argument is uniform.) Use with caution! Do not read or modify values for inactive points. Use RslContext::GetRunflags to determine which points are active.

<a id="1a3e0871823772d346de315e815b934e"></a>

virtual bool RslArg::IsArray

(

)

const `[pure virtual]`

Returns true if this argument is an array.

<a id="10b6d8078e03f24f468039dd02a195da"></a>

virtual bool RslArg::IsColor

(

)

const `[pure virtual]`

Returns true if this argument is a color.

<a id="a99b0573ed9a8017b6a86e79a8a5329e"></a>

virtual bool RslArg::IsFloat

(

)

const `[pure virtual]`

Returns true if this argument is a float.

<a id="4186d3449f8ec1673e7b40f630320cf9"></a>

virtual bool RslArg::IsMatrix

(

)

const `[pure virtual]`

Returns true if this argument is a matrix.

<a id="0ea5e0a5924599884a43477b4f68f3b5"></a>

virtual bool RslArg::IsPoint

(

)

const `[pure virtual]`

Returns true if this argument is a point.

<a id="528057df57a13e5639d8cbde9eaae28f"></a>

virtual bool RslArg::IsString

(

)

const `[pure virtual]`

Returns true if this argument is a string.

<a id="cd82516f1e434679ad21cdbc32c69b59"></a>

virtual bool RslArg::IsVarying

(

)

const `[pure virtual]`

Returns true if this argument is varying.

<a id="b8722ebba8ac628d3b27e0a60c49519e"></a>

virtual bool RslArg::IsVector

(

)

const `[pure virtual]`

Returns true if this argument is a vector.

<a id="38320a2807678b974d751a5f86c5468a"></a>

<table>
<tr>
<td>
<table>
<tr>
<td>static unsigned int RslArg::NumValues           </td>
<td>( </td>
<td>int </td>
<td> <em>argc</em>, </td>
</tr>
<tr>
<td></td>
<td></td>
<td>const <a href="">RslArg</a> ** </td>
<td> <em>argv</em></td>
</tr>
<tr>
<td></td>
<td>) </td>
<td colspan="2"><code> [inline, static]</code></td>
</tr>
</table>
</td>
</tr>
</table>

Get the maximum number of values for the given arguments.

This method should be used to determine the number of iterations when a plugin function returns values via output arguments.

<a id="40cfa4d99c9591a173f9999b7d4fa63d"></a>

virtual unsigned int RslArg::NumValues

(

)

const `[pure virtual]`

Get the number of values for this argument.

Returns 1 if the argument is uniform. Otherwise it returns the number of points in the context.

---

The documentation for this class was generated from the following file:

- [RslPlugin.h](../rsl-plugin-8h-source/)

---

Generated on Wed May 10 15:56:09 2006 for PRManHeaders by 
[![doxygen](doxygen.png)](http://www.doxygen.org/index.html) 1.4.6

{{< pixar-permission >}}
