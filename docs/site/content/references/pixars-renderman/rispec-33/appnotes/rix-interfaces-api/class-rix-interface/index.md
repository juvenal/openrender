---
title: "RixInterface Class Reference"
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


Base class for all Rix interfaces.
[More...](#_details)

`#include <RixInterfaces.h>`

Inheritance diagram for RixInterface:

![](classRixInterface.png)

[List of all members.](../class-rix-interface-members/)

<table>
<tr><td></td></tr>
<tr><td colspan="2"><br/><h2>Public Member Functions</h2></td></tr>
<tr><td>virtual int </td><td><a href="#35f7f1383db38be76483c262213a8ebf">GetVersion</a> () const </td></tr>
<tr><td> </td><td>Get the version number of this interface.  <a href="#35f7f1383db38be76483c262213a8ebf"></a><br/></td></tr>
<tr><td colspan="2"><br/><h2>Protected Member Functions</h2></td></tr>
<tr><td> </td><td><a href="#227f3d452f7aafc908bc60d8e67c1437">RixInterface</a> (int version)</td></tr>
<tr><td> </td><td>Interfaces should not be constructed by users.  <a href="#227f3d452f7aafc908bc60d8e67c1437"></a><br/></td></tr>
<tr><td>virtual </td><td><a href="#c3e46042fa25a346fbdf9ffe552aadac">~RixInterface</a> ()</td></tr>
<tr><td> </td><td>Interfaces should not be deleted by users.  <a href="#c3e46042fa25a346fbdf9ffe552aadac"></a><br/></td></tr>
<tr><td colspan="2"><br/><h2>Protected Attributes</h2></td></tr>
<tr><td>int </td><td><a href="#c773310038722d26e5ba2d996957853e">m_version</a></td></tr>
<tr><td> </td><td>Version number of this interface.  <a href="#c773310038722d26e5ba2d996957853e"></a><br/></td></tr>
</table>

---

<a id="_details"></a>

## Detailed Description

Base class for all Rix interfaces.

Interfaces should never be deleted. Most interfaces are thread safe and can be used indefinitely, but some interfaces can be used only in the context from which they were obtained.

---

## Constructor & Destructor Documentation

<a id="227f3d452f7aafc908bc60d8e67c1437"></a>

RixInterface::RixInterface

(

int

*version*

)

`[inline, protected]`

Interfaces should not be constructed by users.

<a id="c3e46042fa25a346fbdf9ffe552aadac"></a>

virtual RixInterface::~RixInterface

(

)

`[inline, protected, virtual]`

Interfaces should not be deleted by users.

---

## Member Function Documentation

<a id="35f7f1383db38be76483c262213a8ebf"></a>

virtual int RixInterface::GetVersion

(

)

const `[inline, virtual]`

Get the version number of this interface.

Different interfaces might have different version numbers in a given release.

---

## Member Data Documentation

<a id="c773310038722d26e5ba2d996957853e"></a>

int [RixInterface::m\_version](#c773310038722d26e5ba2d996957853e) `[protected]`

Version number of this interface.

---

The documentation for this class was generated from the following file:

- [RixInterfaces.h](../rix-interfaces-8h-source/)

---

Generated on Wed May 10 11:00:40 2006 for PRManHeaders by 
[![doxygen](doxygen.png)](http://www.doxygen.org/index.html) 1.4.6

{{< pixar-permission >}}
