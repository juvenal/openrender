---
title: "RslContext Class Reference"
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


[RslContext]() contains the grid data required to execute a shadeop.
[More...](#_details)

`#include <RslPlugin.h>`

[List of all members.](../class-rsl-context-members/)

<table>
<tr><td></td></tr>
<tr><td colspan="2"><br/><h2>Public Member Functions</h2></td></tr>
<tr><td>virtual </td><td><a href="#07ea5c0d71645d8cd6286c2ce60bda0d">~RslContext</a> ()</td></tr>
<tr><td> </td><td>Virtual destructor.  <a href="#07ea5c0d71645d8cd6286c2ce60bda0d"></a><br/></td></tr>
<tr><td>virtual const <a href="../rsl-plugin-8h/#ee0248ac86e6307b0a570730e5bfe886">RslRunFlag</a> * </td><td><a href="#20c7bd7d21d16859361fb76e1101c47e">GetRunFlags</a> (unsigned int *length) const =0</td></tr>
<tr><td> </td><td>Returns an array of runflags.  <a href="#20c7bd7d21d16859361fb76e1101c47e"></a><br/></td></tr>
<tr><td>virtual RixInterface * </td><td><a href="#e810157520808a918849c615422dfe14">GetRixInterface</a> (RixInterfaceId id) const =0</td></tr>
<tr><td> </td><td>Shader plugins have access to RixInterfaces that provide various kinds of storage management (per-frame, per-thread, and per-grid), statistics reporting, error messages, etc.  <a href="#e810157520808a918849c615422dfe14"></a><br/></td></tr>
<tr><td>RixStorage * </td><td><a href="#742b1b613b4a6e77142e028a85deeddc">GetGlobalStorage</a> () const </td></tr>
<tr><td> </td><td>Get thread-safe global variable storage, which is used as follows:.  <a href="#742b1b613b4a6e77142e028a85deeddc"></a><br/></td></tr>
<tr><td>RixStorage * </td><td><a href="#71ff6ec7647306535989f06834f9f490">GetThreadStorage</a> () const </td></tr>
<tr><td> </td><td>Get per-thread storage, which is used as follows:.  <a href="#71ff6ec7647306535989f06834f9f490"></a><br/></td></tr>
<tr><td>RixStorage * </td><td><a href="#cf4a6f3f837ad462c5c62d0ba7d4354c">GetLocalStorage</a> () const </td></tr>
<tr><td> </td><td>Get local data storage, which is cleared when the current shader set finishes running on the current set of points.  <a href="#cf4a6f3f837ad462c5c62d0ba7d4354c"></a><br/></td></tr>
<tr><td>void </td><td><a href="#5ffa9d6862082f22235c996bebc6e324">SetThreadData</a> (void *data, RixCleanupFunc cleanup=0L)</td></tr>
<tr><td> </td><td>Set per-thread user data and optional cleanup function.  <a href="#5ffa9d6862082f22235c996bebc6e324"></a><br/></td></tr>
<tr><td>void * </td><td><a href="#3afc1f9be05d82fe0a6b84552981ca4e">GetThreadData</a> () const </td></tr>
<tr><td> </td><td>Get per-thread user data.  <a href="#3afc1f9be05d82fe0a6b84552981ca4e"></a><br/></td></tr>
<tr><td>void </td><td><a href="#25e2878e6c952f39cdbf83f4c4bdc823">SetLocalData</a> (void *data, RixCleanupFunc cleanup=0L)</td></tr>
<tr><td> </td><td>Set local user data and optional cleanup function.  <a href="#25e2878e6c952f39cdbf83f4c4bdc823"></a><br/></td></tr>
<tr><td>void * </td><td><a href="#edfcd724d513053c075e13139df57e0a">GetLocalData</a> () const </td></tr>
<tr><td> </td><td>Get local user data.  <a href="#edfcd724d513053c075e13139df57e0a"></a><br/></td></tr>
<tr><td>virtual const char * </td><td><a href="#1555bc84e777895efcf937bc214e4c47">GetPluginName</a> () const =0</td></tr>
<tr><td> </td><td>Get the name of this plugin.  <a href="#1555bc84e777895efcf937bc214e4c47"></a><br/></td></tr>
<tr><td colspan="2"><br/><h2>Friends</h2></td></tr>
<tr><td><a><a id="86e088d3eb2fd56180854fee27136cef"></a></a>
class </td><td><a href="#86e088d3eb2fd56180854fee27136cef">RslIter</a></td></tr>
<tr><td><a><a id="a2cb72e91f364f642733aab7d1faa64d"></a></a>
class </td><td><a href="#a2cb72e91f364f642733aab7d1faa64d">RslArrayIter</a></td></tr>
</table>

---

<a id="_details"></a>

## Detailed Description

[RslContext]() contains the grid data required to execute a shadeop.

---

## Constructor & Destructor Documentation

<a id="07ea5c0d71645d8cd6286c2ce60bda0d"></a>

virtual RslContext::~RslContext

(

)

`[inline, virtual]`

Virtual destructor.

---

## Member Function Documentation

<a id="742b1b613b4a6e77142e028a85deeddc"></a>

RixStorage\* RslContext::GetGlobalStorage

(

)

const `[inline]`

Get thread-safe global variable storage, which is used as follows:.

```
       RixStorage* storage = rslContext->GetGlobalStorage();
       storage->Lock();
       void* myglobal = storage->Get("myglobal");
       if (myglobal == NULL) {
           myglobal = MakeData();
           storage->Set("myglobal", myglobal, CleanupData);
       }
       storage->Unlock();
```

This code operates as follows:

- Get the globals from the [RslContext]().
- Lock the globals for thread safety.
- Look up the key to see if the data already exists.
- If not, allocate the data and store it in the globals. (The optional cleanup function is called at end of frame.)
- Unlock the globals.

<a id="edfcd724d513053c075e13139df57e0a"></a>

void\* RslContext::GetLocalData

(

)

const `[inline]`

Get local user data.

<a id="cf4a6f3f837ad462c5c62d0ba7d4354c"></a>

RixStorage\* RslContext::GetLocalStorage

(

)

const `[inline]`

Get local data storage, which is cleared when the current shader set finishes running on the current set of points.

<a id="1555bc84e777895efcf937bc214e4c47"></a>

virtual const char\* RslContext::GetPluginName

(

)

const `[pure virtual]`

Get the name of this plugin.

<a id="e810157520808a918849c615422dfe14"></a>

virtual RixInterface\* RslContext::GetRixInterface

(

RixInterfaceId

*id*

)

const `[pure virtual]`

Shader plugins have access to RixInterfaces that provide various kinds of storage management (per-frame, per-thread, and per-grid), statistics reporting, error messages, etc.

<a id="20c7bd7d21d16859361fb76e1101c47e"></a>

virtual const [RslRunFlag](../rsl-plugin-8h/#ee0248ac86e6307b0a570730e5bfe886)\* RslContext::GetRunFlags

(

unsigned int \*

*length*

)

const `[pure virtual]`

Returns an array of runflags.

A value of 1 indicates the grid point is active, a value of 0 means the grid point is not active.

<a id="3afc1f9be05d82fe0a6b84552981ca4e"></a>

void\* RslContext::GetThreadData

(

)

const `[inline]`

Get per-thread user data.

<a id="71ff6ec7647306535989f06834f9f490"></a>

RixStorage\* RslContext::GetThreadStorage

(

)

const `[inline]`

Get per-thread storage, which is used as follows:.

```
       RixStorage* storage = rslContext->GetThreadStorage();
       void* mydata = storage->Get("mydata");
       if (mydata == NULL) {
           mydata = MakeData();
           storage->Set("mydata", mydata, CleanupData);
       }
```

This code operates as follows:

- Get the per-thread storage from the [RslContext]().
- Look up the key to see if the data already exists.
- If not, allocate the data and store it in the globals. (The optional cleanup function is called at end of frame.)

<a id="25e2878e6c952f39cdbf83f4c4bdc823"></a>

<table>
<tr>
<td>
<table>
<tr>
<td>void RslContext::SetLocalData           </td>
<td>( </td>
<td>void * </td>
<td> <em>data</em>, </td>
</tr>
<tr>
<td></td>
<td></td>
<td>RixCleanupFunc </td>
<td> <em>cleanup</em> = <code>0L</code></td>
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

Set local user data and optional cleanup function.

The cleanup function is called on the user data when the current shader set finishes running on the current set of points. For greater flexibility, use GetLocals.

<a id="5ffa9d6862082f22235c996bebc6e324"></a>

<table>
<tr>
<td>
<table>
<tr>
<td>void RslContext::SetThreadData           </td>
<td>( </td>
<td>void * </td>
<td> <em>data</em>, </td>
</tr>
<tr>
<td></td>
<td></td>
<td>RixCleanupFunc </td>
<td> <em>cleanup</em> = <code>0L</code></td>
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

Set per-thread user data and optional cleanup function.

The cleanup function is called on the user data when the thread is terminated. For greater flexibility, use GetThreadLocals.

---

The documentation for this class was generated from the following file:

- [RslPlugin.h](../rsl-plugin-8h-source/)

---

Generated on Wed May 10 15:56:09 2006 for PRManHeaders by 
[![doxygen](doxygen.png)](http://www.doxygen.org/index.html) 1.4.6

{{< pixar-permission >}}
