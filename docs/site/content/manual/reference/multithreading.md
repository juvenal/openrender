---
title: "Multithreading"
---

openRender renders with several threads by default, one per CPU core. Set the number of threads on the command line:

```
orender -t:2 file.rib
```

or in the RIB, before `WorldBegin`, with `Option "limits" "numthreads" [n]` (1 to 32). Threads are turned off for network and multi-process renders.
