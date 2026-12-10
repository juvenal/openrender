---
title: "RslIter Class Template Reference"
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


An iterator is used to access grid data.
[More...](#_details)

`#include <RslPlugin.h>`

[List of all members.](../class-rsl-iter-members/)

<table>
<tr><td></td></tr>
<tr><td colspan="2"><br/><h2>Public Member Functions</h2></td></tr>
<tr><td> </td><td><a href="#e5c6921660729934446ee87afb8d1bed">RslIter</a> (const <a href="../class-rsl-arg/">RslArg</a> *arg)</td></tr>
<tr><td> </td><td>Construct an iterator from an argument.  <a href="#e5c6921660729934446ee87afb8d1bed"></a><br/></td></tr>
<tr><td> </td><td><a href="#8fbcaf48fd8d038d07b780889ddb885f">RslIter</a> (const T *data, const <a href="../class-rsl-context/">RslContext</a> *ctx)</td></tr>
<tr><td> </td><td>Construct a uniform iterator for user-provided data.  <a href="#8fbcaf48fd8d038d07b780889ddb885f"></a><br/></td></tr>
<tr><td>T &amp; </td><td><a href="#c61c1ab323d6984a2454a61e538cc78c">operator *</a> ()</td></tr>
<tr><td> </td><td>Dereference this iterator, yielding a non-const reference.  <a href="#c61c1ab323d6984a2454a61e538cc78c"></a><br/></td></tr>
<tr><td>const T &amp; </td><td><a href="#c2d3c478e9cb313d805544b06089bf4a">operator *</a> () const </td></tr>
<tr><td> </td><td>Get a const reference to the data pointed to by this iterator.  <a href="#c2d3c478e9cb313d805544b06089bf4a"></a><br/></td></tr>
<tr><td><a href="">RslIter</a>&lt; T &gt; &amp; </td><td><a href="#2c58ba9a8951317d4d41619ce5895923">operator++</a> ()</td></tr>
<tr><td> </td><td>Increment this iterator to point to the data for the next active point.  <a href="#2c58ba9a8951317d4d41619ce5895923"></a><br/></td></tr>
<tr><td><a href="">RslIter</a>&lt; T &gt; </td><td><a href="#5c758f44f76d93f5485d66a0ac7102c2">operator++</a> (int)</td></tr>
<tr><td> </td><td>Post-increment this iterator.  <a href="#5c758f44f76d93f5485d66a0ac7102c2"></a><br/></td></tr>
<tr><td>bool </td><td><a href="#9489063c2c890387b6b4b90b9f106675">IsVarying</a> () const </td></tr>
<tr><td> </td><td>Returns true if the iterator is varying.  <a href="#9489063c2c890387b6b4b90b9f106675"></a><br/></td></tr>
</table>

---

<a id="_details"></a>

## Detailed Description

### template&lt;typename T> class RslIter< T >

An iterator is used to access grid data.

Incrementing an iterator skips over inactive grid points. An iterator is constructed from an [RslArg](../class-rsl-arg/) and used as follows:

```
    RslFloatIter a(argv[0]);
    RslFloatIter b(argv[1]);
    RslFloatIter c(argv[2]);

    int n = argv[0]->NumValues();
    for (int i = 0; i < n; ++i) {
        *a = *b + *c;
        ++a; ++b; ++c;
    }
```

---

## Constructor & Destructor Documentation

<a id="e5c6921660729934446ee87afb8d1bed"></a>

<table>
<tr>
<td>
<table>
<tr>
<td colspan="4">
template&lt;typename T&gt; </td>
</tr>
<tr>
<td><a href="">RslIter</a>&lt; T &gt;::<a href="">RslIter</a> </td>
<td>( </td>
<td>const <a href="../class-rsl-arg/">RslArg</a> * </td>
<td> <em>arg</em> </td>
<td> ) </td>
<td><code> [inline]</code></td>
</tr>
</table>
</td>
</tr>
</table>

Construct an iterator from an argument.

<a id="8fbcaf48fd8d038d07b780889ddb885f"></a>

<table>
<tr>
<td>
<table>
<tr>
<td colspan="4">
template&lt;typename T&gt; </td>
</tr>
<tr>
<td><a href="">RslIter</a>&lt; T &gt;::<a href="">RslIter</a> </td>
<td>( </td>
<td>const T * </td>
<td> <em>data</em>, </td>
</tr>
<tr>
<td></td>
<td></td>
<td>const <a href="../class-rsl-context/">RslContext</a> * </td>
<td> <em>ctx</em></td>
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

Construct a uniform iterator for user-provided data.

This is useful for optional arguments with default values.

---

## Member Function Documentation

<a id="9489063c2c890387b6b4b90b9f106675"></a>

<table>
<tr>
<td>
<table>
<tr>
<td colspan="4">
template&lt;typename T&gt; </td>
</tr>
<tr>
<td>bool <a href="">RslIter</a>&lt; T &gt;::IsVarying           </td>
<td>( </td>
<td> </td>
<td> ) </td>
<td> const<code> [inline]</code></td>
</tr>
</table>
</td>
</tr>
</table>

Returns true if the iterator is varying.

Note that uniform iterators need not be incremented (although it does no harm).

<a id="c2d3c478e9cb313d805544b06089bf4a"></a>

<table>
<tr>
<td>
<table>
<tr>
<td colspan="4">
template&lt;typename T&gt; </td>
</tr>
<tr>
<td>const T&amp; <a href="">RslIter</a>&lt; T &gt;::operator *           </td>
<td>( </td>
<td> </td>
<td> ) </td>
<td> const<code> [inline]</code></td>
</tr>
</table>
</td>
</tr>
</table>

Get a const reference to the data pointed to by this iterator.

This method is automatically selected by the compiler when appropriate.

<a id="c61c1ab323d6984a2454a61e538cc78c"></a>

<table>
<tr>
<td>
<table>
<tr>
<td colspan="4">
template&lt;typename T&gt; </td>
</tr>
<tr>
<td>T&amp; <a href="">RslIter</a>&lt; T &gt;::operator *           </td>
<td>( </td>
<td> </td>
<td> ) </td>
<td><code> [inline]</code></td>
</tr>
</table>
</td>
</tr>
</table>

Dereference this iterator, yielding a non-const reference.

This method is automatically selected when a dereferenced iterator is the target of an assignment, such as "\*a = 0".

<a id="5c758f44f76d93f5485d66a0ac7102c2"></a>

<table>
<tr>
<td>
<table>
<tr>
<td colspan="4">
template&lt;typename T&gt; </td>
</tr>
<tr>
<td><a href="">RslIter</a>&lt;T&gt; <a href="">RslIter</a>&lt; T &gt;::operator++           </td>
<td>( </td>
<td>int </td>
<td> </td>
<td> ) </td>
<td><code> [inline]</code></td>
</tr>
</table>
</td>
</tr>
</table>

Post-increment this iterator.

Returns a copy of the iterator prior to incrementing, so it's not terribly efficient. The dummy integer argument is the standard C++ way of distinguishing between pre- and post-increment operators.

<a id="2c58ba9a8951317d4d41619ce5895923"></a>

<table>
<tr>
<td>
<table>
<tr>
<td colspan="4">
template&lt;typename T&gt; </td>
</tr>
<tr>
<td><a href="">RslIter</a>&lt;T&gt;&amp; <a href="">RslIter</a>&lt; T &gt;::operator++           </td>
<td>( </td>
<td> </td>
<td> ) </td>
<td><code> [inline]</code></td>
</tr>
</table>
</td>
</tr>
</table>

Increment this iterator to point to the data for the next active point.

An internal acceleration structure makes this a constant-time operation.

---

The documentation for this class was generated from the following file:

- [RslPlugin.h](../rsl-plugin-8h-source/)

---

Generated on Wed May 10 15:56:09 2006 for PRManHeaders by 
[![doxygen](doxygen.png)](http://www.doxygen.org/index.html) 1.4.6

{{< pixar-permission >}}
