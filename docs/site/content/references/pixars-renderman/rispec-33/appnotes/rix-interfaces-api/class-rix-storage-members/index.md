---
title: "RixStorage Member List"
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


This is the complete list of members for [RixStorage](../class-rix-storage/), including all inherited members.

| Clear (const char *key)=0 | RixStorage | [pure virtual] |
| --- | --- | --- |
| Get (const char *key)=0 | RixStorage | [pure virtual] |
| GetVersion () const | RixInterface | [inline, virtual] |
| Lock ()=0 | RixStorage | [pure virtual] |
| m_version | RixInterface | [protected] |
| RixInterface (int version) | RixInterface | [inline, protected] |
| RixStorage () | RixStorage | [inline, protected] |
| Set (const char *key, void *data, RixCleanupFunc cleanup=NULL)=0 | RixStorage | [pure virtual] |
| Unlock ()=0 | RixStorage | [pure virtual] |
| ~RixInterface () | RixInterface | [inline, protected, virtual] |

---

Generated on Wed May 10 11:00:40 2006 for PRManHeaders by 
[![doxygen](doxygen.png)](http://www.doxygen.org/index.html) 1.4.6

{{< pixar-permission >}}
