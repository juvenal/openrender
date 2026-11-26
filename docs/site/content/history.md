---
title: "History"
draft: true
# A draft for the maintainer's review (stop 3): not built, and no built page links here. The questions at the end
# must be settled before the draft flag is removed. Never add Pixie's images to this page.
---

openRender is a RenderMan-compatible renderer with two roots: a renderer project of its own, begun in 2002, and the code
of Pixie, an open-source RenderMan renderer whose code base openRender continues today.

## Pixie

Pixie was written by Okan Arikan; the copyright lines of the oldest source files carry his name for 1999 to 2003. It was
distributed through SourceForge, documented in a wiki (PixieWiki) and released for Windows, Linux and Mac OS X, as an
installer, as archives and as RPM packages, with an autotools build and Visual Studio and Xcode projects.

Its releases, as its wiki recorded them:

| Release | What it added |
|---|---|
| 1.7.2 | Photon dispersion |
| 2.0.1 | Threads, thread-safe display drivers, the geometry cache option, motion sampling control |
| 2.0.2 | Multithreading, better ray tracing, a 64-bit clean code base |
| 2.1.1 | Conditional RIB, RIB resources, the point-cloud API, user attributes and options |
| 2.2.1 | Point-based occlusion and colour bleeding, PRMan-compatible visibility and shading attributes |

Pixie's global illumination and its `gather()` construct followed PhotoRealistic RenderMan 11, and its shader DSOs were
meant to be compatible with PRMan's. Pixie-era names that openRender later replaced include `PIXIEHOME`, the `.sdr` shader
format and its `sdr`/`sdrinfo` tools, and the `show` viewer.

## openRender

- **2002 to 2008.** The repository's history begins on 18 October 2002 with the initial revision of openRender, kept in CVS:
  a RenderMan Interface library, a shader argument library (`sloargs`) and command-line tools. Work continued until 2008.
- **2025.** Work resumed. The documentation moved to a Hugo site.
- **2026.** The code base was renamed from Pixie to openRender (8 February: libraries, tools and paths), and `PIXIEHOME`
  became `ORENDERHOME` (13 March). Since then the work has gone through numbered specifications: the LLVM shader compiler,
  the domain separation of the renderer, deterministic sampling and global illumination, area lights bound to geometry,
  OpenImageIO, and the work recorded on the [Roadmap](/roadmap).

<!--
Questions for the maintainer before publishing (stop 3 found these; nothing above answers them):
1. How did the 2002-2008 openRender project relate to Pixie? Was it a separate renderer, a fork of Pixie's code, or a
   project that later adopted Pixie's code? (git: 75ff7f4b 2002-10-18 "Initial revision"; c4e15a59 2026-02-08 "Refactor
   project to rename Pixie to openRender".)
2. When and how did Pixie's code enter the repository? (The rename commit is 2026-02-08; the code it renames was already
   there.)
3. Which Pixie version is openRender's starting point?
4. May the page name Okan Arikan as Pixie's author (the source headers do), and should it link Pixie's SourceForge project?
5. Other people to credit: the PixieWiki names "Beque" (Mac OS X 10.2 build notes) and "Mario F" (the dispersion idea).
Source material: scratchpad/hugo/pixie-review.md section 3 (HISTORY); the Pixie wiki mirror's Previous_Releases.html.
-->
