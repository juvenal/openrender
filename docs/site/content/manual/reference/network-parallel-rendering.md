---
title: "Network parallel rendering"
---

Several computers can render one frame: a client sends the job and servers render it.

Start a server on each machine (the default port is 24666):

```
orender -r [port]
```

Render on the servers from the client:

```
orender -s server1:port1,server2:port2,... scene.rib
```

A server that cannot find a file it needs (RIB, shader, texture, ...) fetches it from the client into a temporary directory, which is deleted at the end of the render.

## Local processes

Render with `n` local processes (at most 8):

```
orender -P:n scene.rib
```

Threads (`-t:n`, see [Multithreading](/manual/reference/multithreading)) are the other way to use several cores.
