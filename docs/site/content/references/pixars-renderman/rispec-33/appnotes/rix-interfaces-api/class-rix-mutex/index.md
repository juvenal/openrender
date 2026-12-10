---
title: "RixMutex Class Reference"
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


A class that encapsulates a mutual exclusion object.
[More...](#_details)

`#include <RixInterfaces.h>`

[List of all members.](../class-rix-mutex-members/)

<table>
<tr><td></td></tr>
<tr><td colspan="2"><br/><h2>Public Member Functions</h2></td></tr>
<tr><td>virtual </td><td><a href="#2371128e952364fda0f77ec8bd9f67ed">~RixMutex</a> ()</td></tr>
<tr><td> </td><td>Virtual destructor.  <a href="#2371128e952364fda0f77ec8bd9f67ed"></a><br/></td></tr>
<tr><td>virtual void </td><td><a href="#766bddc2c2bfe43e227e5394396a2d27">Lock</a> ()=0</td></tr>
<tr><td> </td><td>Lock access.  <a href="#766bddc2c2bfe43e227e5394396a2d27"></a><br/></td></tr>
<tr><td>virtual void </td><td><a href="#3f71e7006de60d59520095c321ad196b">Unlock</a> ()=0</td></tr>
<tr><td> </td><td>Unlock and allow access.  <a href="#3f71e7006de60d59520095c321ad196b"></a><br/></td></tr>
</table>

---

<a id="_details"></a>

## Detailed Description

A class that encapsulates a mutual exclusion object.

This object can be used to lock access to shared data to prevent contention from multiple threads.

NOTE: This is not a high performance implementation; for best performance one should utilize native platform locks.

---

## Constructor & Destructor Documentation

<a id="2371128e952364fda0f77ec8bd9f67ed"></a>

virtual RixMutex::~RixMutex

(

)

`[inline, virtual]`

Virtual destructor.

---

## Member Function Documentation

<a id="766bddc2c2bfe43e227e5394396a2d27"></a>

virtual void RixMutex::Lock

(

)

`[pure virtual]`

Lock access.

<a id="3f71e7006de60d59520095c321ad196b"></a>

virtual void RixMutex::Unlock

(

)

`[pure virtual]`

Unlock and allow access.

---

The documentation for this class was generated from the following file:

- [RixInterfaces.h](../rix-interfaces-8h-source/)

---

Generated on Wed May 10 11:00:40 2006 for PRManHeaders by 
[![doxygen](doxygen.png)](http://www.doxygen.org/index.html) 1.4.6

{{< pixar-permission >}}
