---
title: "RixContext Class Reference"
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


Rix interfaces are obtained from an [RixContext]().
[More...](#_details)

`#include <RixInterfaces.h>`

[List of all members.](../class-rix-context-members/)

<table>
<tr><td></td></tr>
<tr><td colspan="2"><br/><h2>Public Member Functions</h2></td></tr>
<tr><td>virtual <a href="../class-rix-interface/">RixInterface</a> * </td><td><a href="#bd1ad23c5211f4ebe14087a2e65422fe">GetRixInterface</a> (<a href="../rix-interfaces-8h/#09e10b6cafbc713b661b62872c2fc653">RixInterfaceId</a> id) const </td></tr>
<tr><td> </td><td>Get the specified interface from this context.  <a href="#bd1ad23c5211f4ebe14087a2e65422fe"></a><br/></td></tr>
<tr><td>virtual </td><td><a href="#c881476d053dd5ba99eef93671cf76bd">~RixContext</a> ()</td></tr>
<tr><td> </td><td>Destructor is for internal use only.  <a href="#c881476d053dd5ba99eef93671cf76bd"></a><br/></td></tr>
</table>

---

<a id="_details"></a>

## Detailed Description

Rix interfaces are obtained from an [RixContext]().

Not all interfaces are available from a given [RixContext](). For example, a global [RixContext]() does not permit access to per-thread data.

---

## Constructor & Destructor Documentation

<a id="c881476d053dd5ba99eef93671cf76bd"></a>

virtual RixContext::~RixContext

(

)

`[virtual]`

Destructor is for internal use only.

---

## Member Function Documentation

<a id="bd1ad23c5211f4ebe14087a2e65422fe"></a>

virtual [RixInterface](../class-rix-interface/)\* RixContext::GetRixInterface

(

[RixInterfaceId](../rix-interfaces-8h/#09e10b6cafbc713b661b62872c2fc653)

*id*

)

const `[virtual]`

Get the specified interface from this context.

The generic interface that is returned must be cast to the appropriate type before use.

---

The documentation for this class was generated from the following file:

- [RixInterfaces.h](../rix-interfaces-8h-source/)

---

Generated on Wed May 10 11:00:40 2006 for PRManHeaders by 
[![doxygen](doxygen.png)](http://www.doxygen.org/index.html) 1.4.6

{{< pixar-permission >}}
