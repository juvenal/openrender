---
title: "RixThreadUtils Class Reference"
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


This object is used to obtain an [RixMutex](../class-rix-mutex/) object that can be used for locking access to shared global memory.
[More...](#_details)

`#include <RixInterfaces.h>`

Inheritance diagram for RixThreadUtils:

![](https://hradec.com/ebooks/CGI/RPS_13.5/prman_technical_rendering/AppNotes/RixInterfacesApi/classRixThreadUtils.png)

[List of all members.](../class-rix-thread-utils-members/)

<table>
<tr><td></td></tr>
<tr><td colspan="2"><br/><h2>Public Member Functions</h2></td></tr>
<tr><td>virtual <a href="../class-rix-mutex/">RixMutex</a> * </td><td><a href="#713c6a65a445b69d78b59848f14a28cb">NewMutex</a> () const =0</td></tr>
<tr><td> </td><td>Get a new <a href="../class-rix-mutex/">RixMutex</a> object. NOTE: It must be deleted.  <a href="#713c6a65a445b69d78b59848f14a28cb"></a><br/></td></tr>
<tr><td>virtual int </td><td><a href="../class-rix-interface/#35f7f1383db38be76483c262213a8ebf">GetVersion</a> () const </td></tr>
<tr><td> </td><td>Get the version number of this interface.  <a href="#35f7f1383db38be76483c262213a8ebf"></a><br/></td></tr>
<tr><td colspan="2"><br/><h2>Protected Member Functions</h2></td></tr>
<tr><td> </td><td><a href="#9d71af1449a44e68176db8d773e0f942">RixThreadUtils</a> ()</td></tr>
<tr><td> </td><td>Constructor is for internal use only.  <a href="#9d71af1449a44e68176db8d773e0f942"></a><br/></td></tr>
<tr><td colspan="2"><br/><h2>Protected Attributes</h2></td></tr>
<tr><td>int </td><td><a href="../class-rix-interface/#c773310038722d26e5ba2d996957853e">m_version</a></td></tr>
<tr><td> </td><td>Version number of this interface.  <a href="#c773310038722d26e5ba2d996957853e"></a><br/></td></tr>
</table>

---

<a id="_details"></a>

## Detailed Description

This object is used to obtain an [RixMutex](../class-rix-mutex/) object that can be used for locking access to shared global memory.

---

## Constructor & Destructor Documentation

<a id="9d71af1449a44e68176db8d773e0f942"></a>

RixThreadUtils::RixThreadUtils

(

)

`[inline, protected]`

Constructor is for internal use only.

---

## Member Function Documentation

<a id="35f7f1383db38be76483c262213a8ebf"></a>

virtual int RixInterface::GetVersion

(

)

const `[inline, virtual, inherited]`

Get the version number of this interface.

Different interfaces might have different version numbers in a given release.

<a id="713c6a65a445b69d78b59848f14a28cb"></a>

virtual [RixMutex](../class-rix-mutex/)\* RixThreadUtils::NewMutex

(

)

const `[pure virtual]`

Get a new [RixMutex](../class-rix-mutex/) object. NOTE: It must be deleted.

---

## Member Data Documentation

<a id="c773310038722d26e5ba2d996957853e"></a>

int [RixInterface::m\_version](../class-rix-interface/#c773310038722d26e5ba2d996957853e) `[protected, inherited]`

Version number of this interface.

---

The documentation for this class was generated from the following file:

- [RixInterfaces.h](../rix-interfaces-8h-source/)

---

Generated on Wed May 10 11:00:40 2006 for PRManHeaders by 
[![doxygen](doxygen.png)](http://www.doxygen.org/index.html) 1.4.6

{{< pixar-permission >}}
