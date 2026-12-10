---
title: "RixStorage Class Reference"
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


[RixStorage]() allows plugins to store and share arbitrary data by associating it with an arbitrary key.
[More...](#_details)

`#include <RixInterfaces.h>`

Inheritance diagram for RixStorage:

![](classRixStorage.png)

[List of all members.](../class-rix-storage-members/)

<table>
<tr><td></td></tr>
<tr><td colspan="2"><br/><h2>Public Member Functions</h2></td></tr>
<tr><td>virtual void * </td><td><a href="#19d24db61f3d429c6a5f9ce2b7ec7289">Get</a> (const char *key)=0</td></tr>
<tr><td> </td><td>Get the data associated with the given key, or NULL if there is none.  <a href="#19d24db61f3d429c6a5f9ce2b7ec7289"></a><br/></td></tr>
<tr><td>virtual void </td><td><a href="#87d5dde0583c05377106bf7a3cf11da5">Set</a> (const char *key, void *data, <a href="../rix-interfaces-8h/#18db8b58a96c121ab7ebdcc06c7582ec">RixCleanupFunc</a> cleanup=NULL)=0</td></tr>
<tr><td> </td><td>Set the data associated with the given key, along with an optional cleanup function.  <a href="#87d5dde0583c05377106bf7a3cf11da5"></a><br/></td></tr>
<tr><td>virtual void </td><td><a href="#f31573c90f04b9038405bdc32b4c3ce2">Clear</a> (const char *key)=0</td></tr>
<tr><td> </td><td>Clear any data associated with the given key, calling its cleanup function (if any).  <a href="#f31573c90f04b9038405bdc32b4c3ce2"></a><br/></td></tr>
<tr><td>virtual void </td><td><a href="#72a484e946965420ccde90773024ff06">Lock</a> ()=0</td></tr>
<tr><td> </td><td>Lock this object. (Unnecessary unless it's used for global storage.).  <a href="#72a484e946965420ccde90773024ff06"></a><br/></td></tr>
<tr><td>virtual void </td><td><a href="#ad5c8b75cf1f877e31645330a84528a9">Unlock</a> ()=0</td></tr>
<tr><td> </td><td>Unlock this object.  <a href="#ad5c8b75cf1f877e31645330a84528a9"></a><br/></td></tr>
<tr><td>virtual int </td><td><a href="../class-rix-interface/#35f7f1383db38be76483c262213a8ebf">GetVersion</a> () const </td></tr>
<tr><td> </td><td>Get the version number of this interface.  <a href="#35f7f1383db38be76483c262213a8ebf"></a><br/></td></tr>
<tr><td colspan="2"><br/><h2>Protected Member Functions</h2></td></tr>
<tr><td> </td><td><a href="#7c7276dd89f907a9e3e39b38731fcd15">RixStorage</a> ()</td></tr>
<tr><td> </td><td>Constructor is for internal use only.  <a href="#7c7276dd89f907a9e3e39b38731fcd15"></a><br/></td></tr>
<tr><td colspan="2"><br/><h2>Protected Attributes</h2></td></tr>
<tr><td>int </td><td><a href="../class-rix-interface/#c773310038722d26e5ba2d996957853e">m_version</a></td></tr>
<tr><td> </td><td>Version number of this interface.  <a href="#c773310038722d26e5ba2d996957853e"></a><br/></td></tr>
</table>

---

<a id="_details"></a>

## Detailed Description

[RixStorage]() allows plugins to store and share arbitrary data by associating it with an arbitrary key.

For example, a shader plugin might share per-thread data as follows:

```
    RixStorage* storage = (RixStorage*)
        rslContext->GetRixInterface(k_RixThreadData);
    void* mydata = storage->Get("mydata");
    if (mydata == NULL) {
        mydata = MakeData();
        storage->Set("mydata", mydata, CleanupData);
    }
```

This code operates as follows:

- Get the per-thread data storage interface from the RslContext.
- Look up the key to see if the data already exists.
- If not, allocate the data and save it in per-thread storage.
- The specified cleanup function is called when the thread exits (typically at the end of a frame).

Per-thread storage is thread-safe, but per-frame storage must be locked:

```
    RixStorage* storage = (RixStorage*) rslCtx->GetRixInterface(k_RixFrameData);
    storage->Lock();
    void* myglobal = storage->Get("myglobal");
    if (myglobal == NULL) {
        myglobal = MakeData();
        storage->Set("myglobal", myglobal, CleanupData);
    }
    storage->Unlock();
```

A cleanup function has a prototype like the following:

```
    void myCleanup(RixContext* context, void* data);
```

The [RixContext](../class-rix-context/) argument allows the cleanup function to obtain interfaces for reporting errors, etc. Note that a cleanup fuction for per-thread data can access the per-thread [RixStorage]() interface (e.g. for maintaining memory usage statistics). But per-thread storage is not accessible in a cleanup function for per-frame data.

---

## Constructor & Destructor Documentation

<a id="7c7276dd89f907a9e3e39b38731fcd15"></a>

RixStorage::RixStorage

(

)

`[inline, protected]`

Constructor is for internal use only.

---

## Member Function Documentation

<a id="f31573c90f04b9038405bdc32b4c3ce2"></a>

virtual void RixStorage::Clear

(

const char \*

*key*

)

`[pure virtual]`

Clear any data associated with the given key, calling its cleanup function (if any).

<a id="19d24db61f3d429c6a5f9ce2b7ec7289"></a>

virtual void\* RixStorage::Get

(

const char \*

*key*

)

`[pure virtual]`

Get the data associated with the given key, or NULL if there is none.

<a id="35f7f1383db38be76483c262213a8ebf"></a>

virtual int RixInterface::GetVersion

(

)

const `[inline, virtual, inherited]`

Get the version number of this interface.

Different interfaces might have different version numbers in a given release.

<a id="72a484e946965420ccde90773024ff06"></a>

virtual void RixStorage::Lock

(

)

`[pure virtual]`

Lock this object. (Unnecessary unless it's used for global storage.).

<a id="87d5dde0583c05377106bf7a3cf11da5"></a>

<table>
<tr>
<td>
<table>
<tr>
<td>virtual void RixStorage::Set           </td>
<td>( </td>
<td>const char * </td>
<td> <em>key</em>, </td>
</tr>
<tr>
<td></td>
<td></td>
<td>void * </td>
<td> <em>data</em>, </td>
</tr>
<tr>
<td></td>
<td></td>
<td><a href="../rix-interfaces-8h/#18db8b58a96c121ab7ebdcc06c7582ec">RixCleanupFunc</a> </td>
<td> <em>cleanup</em> = <code>NULL</code></td>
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

Set the data associated with the given key, along with an optional cleanup function.

Any previously associated data is discarded (calling its cleanup function, if any). The key is copied.

<a id="ad5c8b75cf1f877e31645330a84528a9"></a>

virtual void RixStorage::Unlock

(

)

`[pure virtual]`

Unlock this object.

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
