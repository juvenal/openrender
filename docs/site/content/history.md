---
title: "History"
draft: true
# Not built (draft). Material collected during the site move (stop 2) for the History page that stop 3 writes.
# Nothing on a built page may link here until the draft flag is removed.
---

<!--
Collected material, to be rewritten in stop 3. Sources: the old Hugo site (master 71c5e440), the PixieWiki mirror
(docs.v2-labs.io/pixie), and the reviewers' HISTORY list (scratchpad/hugo/pixie-review.md, section 3). Verify each
item before publishing; never reuse Pixie images.

- Lineage: openRender evolved from Pixie, written by Okan Arikan (old home page: "It evolved from Pixie, originally written
  by Okan Arikan"). Copyright headers: Okan Arikan 1999-2003; Juvenal A. Silva Jr. 2022 onward (src/common/global.h).
- The wiki was "PixieWiki" (MediaWiki, george-graphics.co.uk); the mirrored main page was later renamed "openRenderWiki".
- Pixie releases (from the wiki and the old releases.md, which relabelled them as openRender releases):
  - 2.2.1: point-based occlusion and colour bleeding; colour AOVs alpha-composited; better non-raster-oriented dicing;
    PRMan-compatible visibility/shade attributes; string "transmission" deprecated; "visibility trace" superseded.
  - 2.1.1: Conditional RIB, RIB Resources, the Ptc API, user attributes and options.
  - 2.0.2: multithreading, improved ray tracing, many fixes, 64-bit clean code.
  - 2.0.1: threads, displayData thread safety, geocachememory, samplemotion; shadercache deprecated.
  - 2.0.3 (pending at the time): othreshold. 2.2.2: threadstride. 2.2.3: minR/maxR removed.
  - 1.7.2: photon dispersion. Before 1.4.1, occlusion culling tracked the furthest opaque fragment per bucket.
  - OS X binaries 1.3.xx.
- Distribution: SourceForge (project openrender, group 59462): Windows installer and zip, Unix tgz, Linux binaries, RPMs in
  /opt/pixie, an OS X binary in /Applications/Graphics/Pixie through fink (dlcompat on 10.2), autotools with
  --enable-selfcontained, a VS .NET 2005 solution, an XCode project, Inno Setup.
- Pixie-era names: PIXIEHOME (renamed ORENDERHOME in fe9b4cf), sdr/libsdr/sdrinfo and .sdr shaders, libri,
  libpixiecommon, the oshow viewer (fltk), the gui library, the hard-coded quadlight/spherelight C++ shaders (retired by
  spec 030).
- People: the wiki's first-person text is Okan Arikan's; "Beque" contributed the OS X 10.2 build notes; "Mario F" gave the
  dispersion idea; the GI tutorial cites Per Christensen's "Global Illumination and All That".
- Design lineage: GI and gather modelled on PRMan 11's extensions; DSO shadeops meant to be PRMan, Entropy and RenderDotC
  compatible (never tested, by the wiki's own account).
- Old build notes: execute.cpp took 20-30 minutes to compile on a 1.6 GHz G5; feedback went through the SourceForge forums.
-->
