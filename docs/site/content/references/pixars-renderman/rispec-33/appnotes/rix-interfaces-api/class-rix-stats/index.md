---
title: "RixStats Class Reference"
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


Interface for including user statistics in XML file.
[More...](#_details)

`#include <RixInterfaces.h>`

Inheritance diagram for RixStats:

![](classRixStats.png)

[List of all members.](../class-rix-stats-members/)

<table>
<tr><td></td></tr>
<tr><td colspan="2"><br/><h2>Public Types</h2></td></tr>
<tr><td>typedef void(* </td><td><a href="#152cec51dbff421cf315b9c9c1eb058f">Reporter</a> )(class <a href="../class-rix-xml-file/">RixXmlFile</a> *file)</td></tr>
<tr><td> </td><td>A reporting function takes a <a href="../class-rix-xml-file/">RixXmlFile</a> and writes to it using WriteXml and WriteText.  <a href="#152cec51dbff421cf315b9c9c1eb058f"></a><br/></td></tr>
<tr><td colspan="2"><br/><h2>Public Member Functions</h2></td></tr>
<tr><td>virtual void </td><td><a href="#8a772b941c7d9a4602e19bd8bdb101a2">AddTimerStat</a> (float *seconds, const char *name, const char *description)=0</td></tr>
<tr><td> </td><td>Add a timer statistic, which is simply a pointer to a float into which the plugin has accumulated timing information (in seconds).  <a href="#8a772b941c7d9a4602e19bd8bdb101a2"></a><br/></td></tr>
<tr><td>virtual void </td><td><a href="#eb163bbcd5c153eee85fb92824881bdc">AddMemoryStat</a> (size_t *bytes, const char *name, const char *description)=0</td></tr>
<tr><td> </td><td>Add a memory statistic, which is simply a pointer to a size_t into which the plugin has accumulated memory usage information (in bytes).  <a href="#eb163bbcd5c153eee85fb92824881bdc"></a><br/></td></tr>
<tr><td>virtual void </td><td><a href="#66fe72ae0b70ff3407ce6828895268e2">AddReporter</a> (<a href="#152cec51dbff421cf315b9c9c1eb058f">Reporter</a> func)=0</td></tr>
<tr><td> </td><td>Register a statistics reporter, which is called at the end of each frame after built-in statistics are reported (if statistics are enabled).  <a href="#66fe72ae0b70ff3407ce6828895268e2"></a><br/></td></tr>
<tr><td>virtual int </td><td><a href="../class-rix-interface/#35f7f1383db38be76483c262213a8ebf">GetVersion</a> () const </td></tr>
<tr><td> </td><td>Get the version number of this interface.  <a href="#35f7f1383db38be76483c262213a8ebf"></a><br/></td></tr>
<tr><td colspan="2"><br/><h2>Protected Member Functions</h2></td></tr>
<tr><td> </td><td><a href="#de10a3e0b26f6e4588cffbf024aedc4c">RixStats</a> ()</td></tr>
<tr><td> </td><td>Constructor is for internal use only.  <a href="#de10a3e0b26f6e4588cffbf024aedc4c"></a><br/></td></tr>
<tr><td colspan="2"><br/><h2>Protected Attributes</h2></td></tr>
<tr><td>int </td><td><a href="../class-rix-interface/#c773310038722d26e5ba2d996957853e">m_version</a></td></tr>
<tr><td> </td><td>Version number of this interface.  <a href="#c773310038722d26e5ba2d996957853e"></a><br/></td></tr>
</table>

---

<a id="_details"></a>

## Detailed Description

Interface for including user statistics in XML file.

Thread safe.

Plugins can report elapsed time and peak memory usage statistics via AddTimerStat and AddMemoryStat. Other user-defined statistics can be reported via AddReporter. If statistics are enabled, plugin statistics are reported at the end of each frame, after the built-in statistics are reported.

Note that shader plugins must take care to ensure thread safety when recording statistics in global variables. Controlling access with a mutex is straightforward. Alternatively, statistics can be recorded in per-thread data and then combined at the end of a frame. See the RSL Plugin application note or the reference documentation for RslContext::SetThreadData for more information.

---

## Member Typedef Documentation

<a id="152cec51dbff421cf315b9c9c1eb058f"></a>

typedef void(\* [RixStats::Reporter](#152cec51dbff421cf315b9c9c1eb058f))(class [RixXmlFile](../class-rix-xml-file/) \*file)

A reporting function takes a [RixXmlFile](../class-rix-xml-file/) and writes to it using WriteXml and WriteText.

---

## Constructor & Destructor Documentation

<a id="de10a3e0b26f6e4588cffbf024aedc4c"></a>

RixStats::RixStats

(

)

`[inline, protected]`

Constructor is for internal use only.

---

## Member Function Documentation

<a id="eb163bbcd5c153eee85fb92824881bdc"></a>

<table>
<tr>
<td>
<table>
<tr>
<td>virtual void RixStats::AddMemoryStat           </td>
<td>( </td>
<td>size_t * </td>
<td> <em>bytes</em>, </td>
</tr>
<tr>
<td></td>
<td></td>
<td>const char * </td>
<td> <em>name</em>, </td>
</tr>
<tr>
<td></td>
<td></td>
<td>const char * </td>
<td> <em>description</em></td>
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

Add a memory statistic, which is simply a pointer to a size\_t into which the plugin has accumulated memory usage information (in bytes).

The name must be a valid XML token; the description may be empty. A duplicate call with the same name as a previously added statistic is ignored (a warning is generated if a different pointer is specified). The name and description are copied.

<a id="66fe72ae0b70ff3407ce6828895268e2"></a>

virtual void RixStats::AddReporter

(

[Reporter](#152cec51dbff421cf315b9c9c1eb058f)

*func*

)

`[pure virtual]`

Register a statistics reporter, which is called at the end of each frame after built-in statistics are reported (if statistics are enabled).

Duplicate calls with the same reporter are ignored. Here is an example of a simple reporting function:

```
        void myReporter(RixXmlFile* file)
        {
           file->WriteXml ("<stats name=\"myPlugin\">\n");
           file->WriteXml ("    <int name=\"count\"> %i </int>\n", myCounter);
           file->WriteXml ("    <string name=\"info\">\n");
           file->WriteText("        %s\n", myInfo);
           file->WriteXml ("    </string>\n");
           file->WriteXml ("</stats>\n");
        }
```

<a id="8a772b941c7d9a4602e19bd8bdb101a2"></a>

<table>
<tr>
<td>
<table>
<tr>
<td>virtual void RixStats::AddTimerStat           </td>
<td>( </td>
<td>float * </td>
<td> <em>seconds</em>, </td>
</tr>
<tr>
<td></td>
<td></td>
<td>const char * </td>
<td> <em>name</em>, </td>
</tr>
<tr>
<td></td>
<td></td>
<td>const char * </td>
<td> <em>description</em></td>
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

Add a timer statistic, which is simply a pointer to a float into which the plugin has accumulated timing information (in seconds).

The name must be a valid XML token; the description may be empty. A duplicate call with the same name as a previously added statistic is ignored (a warning is generated if a different pointer is specified). The name and description are copied.

<a id="35f7f1383db38be76483c262213a8ebf"></a>

virtual int RixInterface::GetVersion

(

)

const `[inline, virtual, inherited]`

Get the version number of this interface.

Different interfaces might have different version numbers in a given release.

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
