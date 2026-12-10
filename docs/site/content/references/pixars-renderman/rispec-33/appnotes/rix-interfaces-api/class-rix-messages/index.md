---
title: "RixMessages Class Reference"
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


An object that can be used to print warnings, errors, or info in a thread safe way from within the renderer.
[More...](#_details)

`#include <RixInterfaces.h>`

Inheritance diagram for RixMessages:

![](classRixMessages.png)

[List of all members.](../class-rix-messages-members/)

<table>
<tr><td></td></tr>
<tr><td colspan="2"><br/><h2>Public Member Functions</h2></td></tr>
<tr><td>virtual void </td><td><a href="#b6fc4725c784466718e147c5c05baaec">Error</a> (const char *format,...)=0</td></tr>
<tr><td> </td><td>Report an error, with printf-style formatting.  <a href="#b6fc4725c784466718e147c5c05baaec"></a><br/></td></tr>
<tr><td>virtual void </td><td><a href="#5147c8f2a4a6ed4d64f75be883290ea5">ErrorAlways</a> (const char *format,...)=0</td></tr>
<tr><td> </td><td>Report an error, with no suppression of duplicate messages.  <a href="#5147c8f2a4a6ed4d64f75be883290ea5"></a><br/></td></tr>
<tr><td>virtual void </td><td><a href="#3bf4f05cfdd18aa54431429fae41f345">Warning</a> (const char *format,...)=0</td></tr>
<tr><td> </td><td>Report a warning, suppressing duplicate messages.  <a href="#3bf4f05cfdd18aa54431429fae41f345"></a><br/></td></tr>
<tr><td>virtual void </td><td><a href="#c9ff5579286fd61075b25e04d35d1de4">WarningAlways</a> (const char *format,...)=0</td></tr>
<tr><td> </td><td>Report a warning, with no suppression of duplicate messages.  <a href="#c9ff5579286fd61075b25e04d35d1de4"></a><br/></td></tr>
<tr><td>virtual void </td><td><a href="#cc5fc4c4f96f053de2f45e2f91f39c58">Info</a> (const char *format,...)=0</td></tr>
<tr><td> </td><td>Report information, suppressing duplicate messages.  <a href="#cc5fc4c4f96f053de2f45e2f91f39c58"></a><br/></td></tr>
<tr><td>virtual void </td><td><a href="#bbf2d3f8b75e4214297279444a8aef32">InfoAlways</a> (const char *format,...)=0</td></tr>
<tr><td> </td><td>Report information, with no suppression of duplicate messages.  <a href="#bbf2d3f8b75e4214297279444a8aef32"></a><br/></td></tr>
<tr><td>virtual int </td><td><a href="../class-rix-interface/#35f7f1383db38be76483c262213a8ebf">GetVersion</a> () const </td></tr>
<tr><td> </td><td>Get the version number of this interface.  <a href="#35f7f1383db38be76483c262213a8ebf"></a><br/></td></tr>
<tr><td colspan="2"><br/><h2>Protected Member Functions</h2></td></tr>
<tr><td> </td><td><a href="#4deb15aee80bbd59b694b46b59c18a80">RixMessages</a> ()</td></tr>
<tr><td> </td><td>Constructor is for internal use only.  <a href="#4deb15aee80bbd59b694b46b59c18a80"></a><br/></td></tr>
<tr><td colspan="2"><br/><h2>Protected Attributes</h2></td></tr>
<tr><td>int </td><td><a href="../class-rix-interface/#c773310038722d26e5ba2d996957853e">m_version</a></td></tr>
<tr><td> </td><td>Version number of this interface.  <a href="#c773310038722d26e5ba2d996957853e"></a><br/></td></tr>
</table>

---

<a id="_details"></a>

## Detailed Description

An object that can be used to print warnings, errors, or info in a thread safe way from within the renderer.

---

## Constructor & Destructor Documentation

<a id="4deb15aee80bbd59b694b46b59c18a80"></a>

RixMessages::RixMessages

(

)

`[inline, protected]`

Constructor is for internal use only.

---

## Member Function Documentation

<a id="b6fc4725c784466718e147c5c05baaec"></a>

<table>
<tr>
<td>
<table>
<tr>
<td>virtual void RixMessages::Error           </td>
<td>( </td>
<td>const char * </td>
<td> <em>format</em>, </td>
</tr>
<tr>
<td></td>
<td></td>
<td> </td>
<td> <em>...</em></td>
</tr>
<tr>
<td></td>
<td>) </td>
<td colspan="2"><code> [pure virtual]</code></td>
</tr>
</table>
</td>
</tr>
</table>

Report an error, with printf-style formatting.

For example:

```
            ReportError("Plugin failed, status %d", status);
```

Duplicate error messages are suppressed.

<a id="5147c8f2a4a6ed4d64f75be883290ea5"></a>

<table>
<tr>
<td>
<table>
<tr>
<td>virtual void RixMessages::ErrorAlways           </td>
<td>( </td>
<td>const char * </td>
<td> <em>format</em>, </td>
</tr>
<tr>
<td></td>
<td></td>
<td> </td>
<td> <em>...</em></td>
</tr>
<tr>
<td></td>
<td>) </td>
<td colspan="2"><code> [pure virtual]</code></td>
</tr>
</table>
</td>
</tr>
</table>

Report an error, with no suppression of duplicate messages.

<a id="35f7f1383db38be76483c262213a8ebf"></a>

virtual int RixInterface::GetVersion

(

)

const `[inline, virtual, inherited]`

Get the version number of this interface.

Different interfaces might have different version numbers in a given release.

<a id="cc5fc4c4f96f053de2f45e2f91f39c58"></a>

<table>
<tr>
<td>
<table>
<tr>
<td>virtual void RixMessages::Info           </td>
<td>( </td>
<td>const char * </td>
<td> <em>format</em>, </td>
</tr>
<tr>
<td></td>
<td></td>
<td> </td>
<td> <em>...</em></td>
</tr>
<tr>
<td></td>
<td>) </td>
<td colspan="2"><code> [pure virtual]</code></td>
</tr>
</table>
</td>
</tr>
</table>

Report information, suppressing duplicate messages.

<a id="bbf2d3f8b75e4214297279444a8aef32"></a>

<table>
<tr>
<td>
<table>
<tr>
<td>virtual void RixMessages::InfoAlways           </td>
<td>( </td>
<td>const char * </td>
<td> <em>format</em>, </td>
</tr>
<tr>
<td></td>
<td></td>
<td> </td>
<td> <em>...</em></td>
</tr>
<tr>
<td></td>
<td>) </td>
<td colspan="2"><code> [pure virtual]</code></td>
</tr>
</table>
</td>
</tr>
</table>

Report information, with no suppression of duplicate messages.

<a id="3bf4f05cfdd18aa54431429fae41f345"></a>

<table>
<tr>
<td>
<table>
<tr>
<td>virtual void RixMessages::Warning           </td>
<td>( </td>
<td>const char * </td>
<td> <em>format</em>, </td>
</tr>
<tr>
<td></td>
<td></td>
<td> </td>
<td> <em>...</em></td>
</tr>
<tr>
<td></td>
<td>) </td>
<td colspan="2"><code> [pure virtual]</code></td>
</tr>
</table>
</td>
</tr>
</table>

Report a warning, suppressing duplicate messages.

<a id="c9ff5579286fd61075b25e04d35d1de4"></a>

<table>
<tr>
<td>
<table>
<tr>
<td>virtual void RixMessages::WarningAlways           </td>
<td>( </td>
<td>const char * </td>
<td> <em>format</em>, </td>
</tr>
<tr>
<td></td>
<td></td>
<td> </td>
<td> <em>...</em></td>
</tr>
<tr>
<td></td>
<td>) </td>
<td colspan="2"><code> [pure virtual]</code></td>
</tr>
</table>
</td>
</tr>
</table>

Report a warning, with no suppression of duplicate messages.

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
