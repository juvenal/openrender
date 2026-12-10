---
title: "Multithreading"
---

openRender renders with several threads by default, one per CPU core (2 if the number of cores cannot be found). Set the number of threads on the command line:

```
orender -t:2 file.rib
```

or in the RIB, before `WorldBegin`, with `Option "limits" "numthreads" [n]` (1 to 32). `Option "limits" "threadstride"` sets how many buckets a thread takes at a time (see [Options](/manual/reference/options#limits)).

Network and multi-process renders use one thread in each process: given with `-s`, `-r` or `-P:n`, a `-t:n` is turned off with a message (see [Network parallel rendering](/manual/reference/network-parallel-rendering)).

## Determinism across thread counts

The image does not depend on the number of threads. Every camera sample and every stochastic shading call takes its values from the sample's identity (see [Options](/manual/reference/options#sampling-options)), never from a random stream that belongs to a thread. A render at `-t:1` and one at `-t:4` are bit-identical, the dither of an 8-bit output included.

Global illumination follows the same rule. The irradiance cache (`occlusion()` and `indirectdiffuse()` with `maxerror` above 0) is built from the samples each shading batch makes, and they are added to the cache in a fixed order at the end of the frame. The photon map is written in a fixed order too. So the image, the cache file and the photon map file are the same at any thread count and from one run to the next.

The price: a cache written by an earlier frame and read back at a very fine shading rate costs about twice as much per later frame as it once did (GitHub #179).
