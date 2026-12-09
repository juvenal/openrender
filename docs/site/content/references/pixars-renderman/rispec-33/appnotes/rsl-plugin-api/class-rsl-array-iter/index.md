---
title: "RslArrayIter Class Template Reference"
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


An iterator for array arguments.
[More...](#_details)

`#include <RslPlugin.h>`

[List of all members.](../class-rsl-array-iter-members/)

<table>
<tr><td></td></tr>
<tr><td colspan="2"><br/><h2>Public Member Functions</h2></td></tr>
<tr><td> </td><td><a href="#46c205d9bebae0c158eed4d36bd859d9">RslArrayIter</a> (const <a href="../class-rsl-arg/">RslArg</a> *arg)</td></tr>
<tr><td> </td><td>Construct an array iterator from an argument.  <a href="#46c205d9bebae0c158eed4d36bd859d9"></a><br/></td></tr>
<tr><td> </td><td><a href="#652e9858adcfc9ededa3162c663e7279">RslArrayIter</a> (const T *data, int length, const <a href="../class-rsl-context/">RslContext</a> *ctx)</td></tr>
<tr><td> </td><td>Construct a uniform array iterator for user-provided data.  <a href="#652e9858adcfc9ededa3162c663e7279"></a><br/></td></tr>
<tr><td>T * </td><td><a href="#518670365ddd01790b72a85f80b10fa4">operator *</a> ()</td></tr>
<tr><td> </td><td>Dereference this iterator, yielding a pointer to the start of the array.  <a href="#518670365ddd01790b72a85f80b10fa4"></a><br/></td></tr>
<tr><td>T &amp; </td><td><a href="#8249f5ed31011d4d99076dced9cffd37">operator[]</a> (int x)</td></tr>
<tr><td> </td><td>The array index operator can be used to access individual array members.  <a href="#8249f5ed31011d4d99076dced9cffd37"></a><br/></td></tr>
<tr><td><a href="">RslArrayIter</a>&lt; T &gt; &amp; </td><td><a href="#5791e31ad7d27c846412199e9b6a0e98">operator++</a> ()</td></tr>
<tr><td> </td><td>Increment this iterator to point to the array for the next active point.  <a href="#5791e31ad7d27c846412199e9b6a0e98"></a><br/></td></tr>
<tr><td><a href="">RslArrayIter</a>&lt; T &gt; </td><td><a href="#5a65f7557e0d00294eebd880f8da14f1">operator++</a> (int)</td></tr>
<tr><td> </td><td>Post-increment this iterator.  <a href="#5a65f7557e0d00294eebd880f8da14f1"></a><br/></td></tr>
<tr><td>bool </td><td><a href="#602e4a540f4bfd8f2f613901f9308d61">IsVarying</a> () const </td></tr>
<tr><td> </td><td>Returns true if the iterator is varying.  <a href="#602e4a540f4bfd8f2f613901f9308d61"></a><br/></td></tr>
<tr><td>int </td><td><a href="#27ffefb625ce26298f181360fba31fe1">GetLength</a> () const </td></tr>
<tr><td> </td><td>Returns the array length.  <a href="#27ffefb625ce26298f181360fba31fe1"></a><br/></td></tr>
</table>

---

<a id="_details"></a>

## Detailed Description

### template&lt;typename T> class RslArrayIter< T >

An iterator for array arguments.

... example here ...

---

## Constructor & Destructor Documentation

<a id="46c205d9bebae0c158eed4d36bd859d9"></a>

<table>
<tr>
<td>
<table>
<tr>
<td colspan="4">
template&lt;typename T&gt; </td>
</tr>
<tr>
<td><a href="">RslArrayIter</a>&lt; T &gt;::<a href="">RslArrayIter</a> </td>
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

Construct an array iterator from an argument.

<a id="652e9858adcfc9ededa3162c663e7279"></a>

<table>
<tr>
<td>
<table>
<tr>
<td colspan="4">
template&lt;typename T&gt; </td>
</tr>
<tr>
<td><a href="">RslArrayIter</a>&lt; T &gt;::<a href="">RslArrayIter</a> </td>
<td>( </td>
<td>const T * </td>
<td> <em>data</em>, </td>
</tr>
<tr>
<td></td>
<td></td>
<td>int </td>
<td> <em>length</em>, </td>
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

Construct a uniform array iterator for user-provided data.

This is useful for optional arguments with default values.

---

## Member Function Documentation

<a id="27ffefb625ce26298f181360fba31fe1"></a>

<table>
<tr>
<td>
<table>
<tr>
<td colspan="4">
template&lt;typename T&gt; </td>
</tr>
<tr>
<td>int <a href="">RslArrayIter</a>&lt; T &gt;::GetLength           </td>
<td>( </td>
<td> </td>
<td> ) </td>
<td> const<code> [inline]</code></td>
</tr>
</table>
</td>
</tr>
</table>

Returns the array length.

<a id="602e4a540f4bfd8f2f613901f9308d61"></a>

<table>
<tr>
<td>
<table>
<tr>
<td colspan="4">
template&lt;typename T&gt; </td>
</tr>
<tr>
<td>bool <a href="">RslArrayIter</a>&lt; T &gt;::IsVarying           </td>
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

<a id="518670365ddd01790b72a85f80b10fa4"></a>

<table>
<tr>
<td>
<table>
<tr>
<td colspan="4">
template&lt;typename T&gt; </td>
</tr>
<tr>
<td>T* <a href="">RslArrayIter</a>&lt; T &gt;::operator *           </td>
<td>( </td>
<td> </td>
<td> ) </td>
<td><code> [inline]</code></td>
</tr>
</table>
</td>
</tr>
</table>

Dereference this iterator, yielding a pointer to the start of the array.

<a id="5a65f7557e0d00294eebd880f8da14f1"></a>

<table>
<tr>
<td>
<table>
<tr>
<td colspan="4">
template&lt;typename T&gt; </td>
</tr>
<tr>
<td><a href="">RslArrayIter</a>&lt;T&gt; <a href="">RslArrayIter</a>&lt; T &gt;::operator++           </td>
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

<a id="5791e31ad7d27c846412199e9b6a0e98"></a>

<table>
<tr>
<td>
<table>
<tr>
<td colspan="4">
template&lt;typename T&gt; </td>
</tr>
<tr>
<td><a href="">RslArrayIter</a>&lt;T&gt;&amp; <a href="">RslArrayIter</a>&lt; T &gt;::operator++           </td>
<td>( </td>
<td> </td>
<td> ) </td>
<td><code> [inline]</code></td>
</tr>
</table>
</td>
</tr>
</table>

Increment this iterator to point to the array for the next active point.

An internal acceleration structure makes this a constant-time operation.

<a id="8249f5ed31011d4d99076dced9cffd37"></a>

<table>
<tr>
<td>
<table>
<tr>
<td colspan="4">
template&lt;typename T&gt; </td>
</tr>
<tr>
<td>T&amp; <a href="">RslArrayIter</a>&lt; T &gt;::operator[]           </td>
<td>( </td>
<td>int </td>
<td> <em>x</em> </td>
<td> ) </td>
<td><code> [inline]</code></td>
</tr>
</table>
</td>
</tr>
</table>

The array index operator can be used to access individual array members.

---

The documentation for this class was generated from the following file:

- [RslPlugin.h](../rsl-plugin-8h-source/)

---

Generated on Wed May 10 15:56:09 2006 for PRManHeaders by 
[![doxygen](doxygen.png)](http://www.doxygen.org/index.html) 1.4.6

{{< pixar-permission >}}
