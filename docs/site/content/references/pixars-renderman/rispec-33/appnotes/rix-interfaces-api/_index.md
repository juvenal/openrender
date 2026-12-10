---
title: "RixInterfaces"
draft: true
sidebar: references
weight: 100
# Pixar's text, reproduced under permission (not built until the permission is signed: draft).
---

- [Main Page]()
- [Classes](annotated/)
- [Files](files/)
- [Related Pages](pages/)

<a id="index"></a>

RixInterfaces are RenderMan interface extensions.

An [RixInterface](class-rix-interface/) is simply a C++ class that provides a collection of related methods. For example, the [RixMessages](class-rix-messages/) class provides a standardized way to report errors and warnings with optional suppression of duplicate messages.

An interface is obtained by calling the GetRixInterface method of a context with an identifier from the [RixInterfaceId](rix-interfaces-8h/#09e10b6cafbc713b661b62872c2fc653) enum. For example, in a shader plugin:

```
    RixMessages* msgs = (RixMessages*) rslCtx->GetRixInterface(k_RixMessages);
    msgs->Warning("Are you sure about this?");
```

The generic interface that is returned must be cast to the appropriate type before use.

From a procedural plugin, first call [RxGetRixContext](../../quickref/rxextensions/#interfaces) to obtain a context:

```
    RixContext* context = RxGetRixContext();
    RixMessages* msgs = (RixMessages*) context->GetRixInterface(k_RixMessages);
```

Not all interfaces are available from a given context. For example, the global [RixContext](class-rix-context/) does not permit access to per-thread data.

Interfaces should never be deleted. Most interfaces are thread safe and can be used indefinitely. For example, rather than fetching the [RixMessages](class-rix-messages/) interface each time a warning is printed, a plugin can store the interface in a global variable and reuse it as needed. Some interfaces are transient, however: in particular, an [RixStorage](class-rix-storage/) interface for per-thread or local data can be used only in the context from which it was obtained.

For more information, browse the documentation for these classes:

- [RixContext](class-rix-context/)
- [RixInterface](class-rix-interface/), [RixInterfaceId](rix-interfaces-8h/#09e10b6cafbc713b661b62872c2fc653)
- [RixStorage](class-rix-storage/)
- [RixThreadUtils](class-rix-thread-utils/), [RixMutex](class-rix-mutex/)
- [RixMessages](class-rix-messages/)
- [RixStats](class-rix-stats/), [RixXmlFile](class-rix-xml-file/)

---

Generated on Wed May 10 11:00:40 2006 for PRManHeaders by 
[![doxygen](doxygen.png)](http://www.doxygen.org/index.html) 1.4.6

{{< pixar-permission >}}
