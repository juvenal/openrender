---
title: "Network parallel rendering"
---

Several computers can render one frame: a client sends the job and servers render it.

Start a server on each machine (the default port is 24666):

```
orender -r [port]
```

The server prints `Active at <address>:<port>` and waits for work. Render on the servers from the client:

```
orender -s server1:port1,server2:port2,... scene.rib
```

Stop servers from any machine:

```
orender -k server1:port1,server2:port2,...
```

A server that cannot find a file it needs (RIB, shader, texture, ...) fetches it from the client. Fetched files go to a directory `openRenderTemp_<process id>` in `$TMPDIR` (else `$TMP`, else `/tmp`), which is deleted when the render ends.

Each server renders with one thread; a `-t:n` given with `-s`, `-r` or `-P:n` is turned off with a message. `Option "limits" "metabuckets"` sets how many adjacent buckets are sent to a server at a time (see [Options](/manual/reference/options#limits)).

## Local processes

Render with `n` local processes:

```
orender -P:n scene.rib
```

At most 8: a larger `n` prints `Cannot run more than 8 local processes` and uses 8. Threads (`-t:n`, see [Multithreading](/manual/reference/multithreading)) are the other way to use several cores.

## Determinism across processes

A render split over processes or servers gives the same image as a single process. The samples of a pixel depend on the pixel's position in the image and on the frame, not on which process or bucket renders it (see [Options](/manual/reference/options#sampling-options)).

The irradiance cache follows the same rule: each server sends the cache samples it made, the client adds them in a fixed order, and the cache file a `-P:n` render writes is the one a single process writes.

The photon hider's pass does not work under network or multi-process rendering yet (GitHub #170): render photon maps in a single process.
