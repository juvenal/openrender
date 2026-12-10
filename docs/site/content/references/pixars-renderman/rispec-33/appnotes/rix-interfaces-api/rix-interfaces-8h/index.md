---
title: "RixInterfaces.h File Reference"
draft: true
sidebar: references
weight: 100
# Pixar's text, reproduced under permission (not built until the permission is signed: draft).
---

- [Main Page](../)
- [Classes](../annotated/)
- [Files](../files/)
- [Related Pages](../pages/)

- [File List](../files/)
- [File Members](../globals/)


`#include <stddef.h>`

[Go to the source code of this file.](../rix-interfaces-8h-source/)

<table>
<tr><td></td></tr>
<tr><td colspan="2"><br/><h2>Classes</h2></td></tr>
<tr><td>class  </td><td><a href="../class-rix-interface/">RixInterface</a></td></tr>
<tr><td> </td><td>Base class for all Rix interfaces.  <a href="../class-rix-interface/#_details">More...</a><br/></td></tr>
<tr><td>class  </td><td><a href="../class-rix-context/">RixContext</a></td></tr>
<tr><td> </td><td>Rix interfaces are obtained from an <a href="../class-rix-context/">RixContext</a>.  <a href="../class-rix-context/#_details">More...</a><br/></td></tr>
<tr><td>class  </td><td><a href="../class-rix-mutex/">RixMutex</a></td></tr>
<tr><td> </td><td>A class that encapsulates a mutual exclusion object.  <a href="../class-rix-mutex/#_details">More...</a><br/></td></tr>
<tr><td>class  </td><td><a href="../class-rix-thread-utils/">RixThreadUtils</a></td></tr>
<tr><td> </td><td>This object is used to obtain an <a href="../class-rix-mutex/">RixMutex</a> object that can be used for locking access to shared global memory.  <a href="../class-rix-thread-utils/#_details">More...</a><br/></td></tr>
<tr><td>class  </td><td><a href="../class-rix-messages/">RixMessages</a></td></tr>
<tr><td> </td><td>An object that can be used to print warnings, errors, or info in a thread safe way from within the renderer.  <a href="../class-rix-messages/#_details">More...</a><br/></td></tr>
<tr><td>class  </td><td><a href="../class-rix-stats/">RixStats</a></td></tr>
<tr><td> </td><td>Interface for including user statistics in XML file.  <a href="../class-rix-stats/#_details">More...</a><br/></td></tr>
<tr><td>class  </td><td><a href="../class-rix-xml-file/">RixXmlFile</a></td></tr>
<tr><td> </td><td>An XML file handle, which is passed to a statistics reporter (see <a href="../class-rix-stats/#66fe72ae0b70ff3407ce6828895268e2">RixStats::AddReporter</a>).  <a href="../class-rix-xml-file/#_details">More...</a><br/></td></tr>
<tr><td>class  </td><td><a href="../class-rix-storage/">RixStorage</a></td></tr>
<tr><td> </td><td><a href="../class-rix-storage/">RixStorage</a> allows plugins to store and share arbitrary data by associating it with an arbitrary key.  <a href="../class-rix-storage/#_details">More...</a><br/></td></tr>
<tr><td colspan="2"><br/><h2>Typedefs</h2></td></tr>
<tr><td>typedef void(* </td><td><a href="#18db8b58a96c121ab7ebdcc06c7582ec">RixCleanupFunc</a> )(<a href="../class-rix-context/">RixContext</a> *context, void *data)</td></tr>
<tr><td> </td><td>A cleanup function can be associated with data in <a href="../class-rix-storage/">RixStorage</a>.  <a href="#18db8b58a96c121ab7ebdcc06c7582ec"></a><br/></td></tr>
<tr><td colspan="2"><br/><h2>Enumerations</h2></td></tr>
<tr><td>enum  </td><td><a href="#09e10b6cafbc713b661b62872c2fc653">RixInterfaceId</a> { <br/>
  <a href="#09e10b6cafbc713b661b62872c2fc6534fca6f7e4c0e9ccbcd3481c71d857156">k_RixThreadUtils</a> =  0,
<a href="#09e10b6cafbc713b661b62872c2fc653b1346a78d6a007fa917ebe70be1ee41a">k_RixMessages</a>,
<a href="#09e10b6cafbc713b661b62872c2fc65346f750d690a3ba123c7984a21e7cf75b">k_RixStats</a>,
<a href="#09e10b6cafbc713b661b62872c2fc653b93750a9f5734291925006fe41fd4e65">k_RixGlobalData</a>,
<br/>
  <a href="#09e10b6cafbc713b661b62872c2fc6530acee0354cd91633e39641484500966a">k_RixThreadData</a>,
<a href="#09e10b6cafbc713b661b62872c2fc653fb8422a23c07c286505a32e02e427ba0">k_RixLocalData</a>
<br/>
 }</td></tr>
<tr><td> </td><td>Identifiers for Rix interfaces.  <a href="#09e10b6cafbc713b661b62872c2fc653">More...</a><br/></td></tr>
</table>

---

<a id="_details"></a>

## Detailed Description

---

## Typedef Documentation

<a id="18db8b58a96c121ab7ebdcc06c7582ec"></a>

typedef void(\* [RixCleanupFunc](#18db8b58a96c121ab7ebdcc06c7582ec))([RixContext](../class-rix-context/) \*context, void \*data)

A cleanup function can be associated with data in [RixStorage](../class-rix-storage/).

---

## Enumeration Type Documentation

<a id="09e10b6cafbc713b661b62872c2fc653"></a>

enum [RixInterfaceId](#09e10b6cafbc713b661b62872c2fc653)

<table>
<tr>
<td>
    </td>
<td>
<p>
Identifiers for Rix interfaces.
</p><p>
</p><dl><dt><b>Enumerator: </b></dt><dd>
<table>
<tr><td><em><a><a id="09e10b6cafbc713b661b62872c2fc6534fca6f7e4c0e9ccbcd3481c71d857156"></a></a>k_RixThreadUtils</em> </td><td>
Id for <a href="../class-rix-thread-utils/">RixThreadUtils</a> interface. </td></tr>
<tr><td><em><a><a id="09e10b6cafbc713b661b62872c2fc653b1346a78d6a007fa917ebe70be1ee41a"></a></a>k_RixMessages</em> </td><td>
Id for <a href="../class-rix-messages/">RixMessages</a> interface. </td></tr>
<tr><td><em><a><a id="09e10b6cafbc713b661b62872c2fc65346f750d690a3ba123c7984a21e7cf75b"></a></a>k_RixStats</em> </td><td>
Id for <a href="../class-rix-stats/">RixStats</a> interface. </td></tr>
<tr><td><em><a><a id="09e10b6cafbc713b661b62872c2fc653b93750a9f5734291925006fe41fd4e65"></a></a>k_RixGlobalData</em> </td><td>
Id for global <a href="../class-rix-storage/">RixStorage</a> interface. </td></tr>
<tr><td><em><a><a id="09e10b6cafbc713b661b62872c2fc6530acee0354cd91633e39641484500966a"></a></a>k_RixThreadData</em> </td><td>
Id for per-thread <a href="../class-rix-storage/">RixStorage</a> interface. </td></tr>
<tr><td><em><a><a id="09e10b6cafbc713b661b62872c2fc653fb8422a23c07c286505a32e02e427ba0"></a></a>k_RixLocalData</em> </td><td>
Id for local <a href="../class-rix-storage/">RixStorage</a> interface. </td></tr>
</table>
</dd></dl>
</td>
</tr>
</table>

---

Generated on Wed May 10 11:00:40 2006 for PRManHeaders by 
[![doxygen](doxygen.png)](http://www.doxygen.org/index.html) 1.4.6

{{< pixar-permission >}}
