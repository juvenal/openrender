---
title: "Raytraced shadows / reflections"
---

Pass `"raytrace"` as the map name to `environment()` to ray trace a reflection, or to `shadow()` to ray trace a shadow. `"samples"` sets the number of rays, and `"blur"` blurs the reflection or the shadow. The shipped `mirror` shader uses this.

```
/* mirror.sl */
Kr * environment(texname, R, "samples", samples, "blur", blur)
/* shadowpoint.sl */
vis = (1 - shadow("raytrace", Ps));
```

{{< figs >}}
{{< fig src="images/RaytraceReflections.png" caption="environment(\"raytrace\"): blur 0, 0.05 and 0.15" alt="Ray-traced reflections through environment(\"raytrace\") at blur 0, 0.05 and 0.15" >}}
{{< /figs >}}
