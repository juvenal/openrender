---
title: "RixXmlFile Class Reference"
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


An XML file handle, which is passed to a statistics reporter (see [RixStats::AddReporter](../class-rix-stats/#66fe72ae0b70ff3407ce6828895268e2)).
[More...](#_details)

`#include <RixInterfaces.h>`

[List of all members.](../class-rix-xml-file-members/)

<table>
<tr><td></td></tr>
<tr><td colspan="2"><br/><h2>Public Member Functions</h2></td></tr>
<tr><td>virtual void </td><td><a href="#d38c454bcaffe5b0039e3b7960f9e658">WriteXml</a> (const char *format,...)=0</td></tr>
<tr><td> </td><td>Write arbitrary XML.  <a href="#d38c454bcaffe5b0039e3b7960f9e658"></a><br/></td></tr>
<tr><td>virtual void </td><td><a href="#ddc293209fdd4539f77313e2a1bce3c3">WriteText</a> (const char *format,...)=0</td></tr>
<tr><td> </td><td>Write arbitrary text to XML file, encoding special characters like "&amp;lt".  <a href="#ddc293209fdd4539f77313e2a1bce3c3"></a><br/></td></tr>
</table>

---

<a id="_details"></a>

## Detailed Description

An XML file handle, which is passed to a statistics reporter (see [RixStats::AddReporter](../class-rix-stats/#66fe72ae0b70ff3407ce6828895268e2)).

---

## Member Function Documentation

<a id="ddc293209fdd4539f77313e2a1bce3c3"></a>

<table>
<tr>
<td>
<table>
<tr>
<td>virtual void RixXmlFile::WriteText           </td>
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

Write arbitrary text to XML file, encoding special characters like "&lt".

<a id="d38c454bcaffe5b0039e3b7960f9e658"></a>

<table>
<tr>
<td>
<table>
<tr>
<td>virtual void RixXmlFile::WriteXml           </td>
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

Write arbitrary XML.

No encoding is performed, so be careful to avoid the use of special characters (e.g. the less-than symbol). Users are encouraged to generate XML that matches the RenderMan statistics XML schema (e.g. to enable use of the default XML stylesheet). See Application Note #43 (Using XML Frame Statistics) for details.

---

The documentation for this class was generated from the following file:

- [RixInterfaces.h](../rix-interfaces-8h-source/)

---

Generated on Wed May 10 11:00:40 2006 for PRManHeaders by 
[![doxygen](doxygen.png)](http://www.doxygen.org/index.html) 1.4.6

{{< pixar-permission >}}
