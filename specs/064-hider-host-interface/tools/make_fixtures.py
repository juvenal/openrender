#!/usr/bin/env python3
"""make_fixtures.py: turns the traces of record_run.sh into tests/hider_host/fixtures/ (spec 064, tasks.md T018 to T021).

  python3 -I make_fixtures.py <record output directory> <fixtures directory>

Standard library only, no git. The trace lines (tools/record-base.patch, or64trace.h):
  W thread=T kind=BUCKET x=X y=Y | kind=PHOTON first=F count=N | kind=TERMINATE     one line per dispatchJob answer (B-4)
  C left= top= xpixels= ypixels= bucket=X,Y net=0|1                                 one line per CRenderer::commit (B-5)
  S bucket=X,Y channels=N                                                           one line per sendBucketDataChannels (B-6)
  N len=L fnv=H                                                                     one line per rcSend, after the byte swap (B-6)
  R raytracingFlags=V hider=NAME                                                    one line per beginGeometryFrame (B-7)
"""
import os
import shutil
import sys

SCENES = {  # trace name -> (hider, frame kind)
    "filter-pre-reyes": ("reyes", "bucket"), "filter-pre-zbuffer": ("zbuffer", "bucket"), "filter-pre-raytrace": ("raytrace", "bucket"),
    "crop-window-reyes": ("reyes", "crop"), "crop-window-zbuffer": ("zbuffer", "crop"), "crop-window-raytrace": ("raytrace", "crop"),
    "work-photon-twobundle": ("photon", "twobundle"), "photon-bundles": ("photon", "fivebundle"),
}


def lines(path, tag):
    out = []
    with open(path) as f:
        for line in f:
            if line.startswith(tag + " "):
                out.append(line[len(tag) + 1:].rstrip("\n"))
    return out


def write(path, header, body):
    with open(path, "w") as f:
        f.write("# " + header + "\n")
        for b in body:
            f.write(b + "\n")


def main(rec, fix):
    os.makedirs(fix, exist_ok=True)
    for scene, (hider, kind) in SCENES.items():
        p = os.path.join(rec, scene + ".trace")
        w = lines(p, "W")
        write(os.path.join(fix, "work-%s-%s.txt" % (hider, kind)),
              "dispatchJob answers on the starting tree, orender -t:1, scene tools/scenes/%s.rib (spec 064, B-4)" % scene, w)
        if hider != "photon":
            c = [l.rsplit(" net=", 1)[0] for l in lines(p, "C")]
            write(os.path.join(fix, "commit-%s-%s.txt" % (hider, kind)),
                  "CRenderer::commit calls on the starting tree, orender -t:1, scene tools/scenes/%s.rib (spec 064, B-5)" % scene, c)
    r = lines(os.path.join(rec, "rayflags-sequence.trace"), "R")
    write(os.path.join(fix, "rayflags.txt"),
          "raytracingFlags CGeometryFrame copies, one line per frame, tools/scenes/rayflags-sequence.rib: reyes, raytrace, photon, reyes (spec 064, B-7)", r)
    for ext in ("bin", "txt"):
        src = os.path.join(rec, "net-reyes." + ext)
        if os.path.exists(src):
            shutil.copyfile(src, os.path.join(fix, "net-reyes." + ext))
    n = os.path.join(rec, "netbucket-tsm.trace")
    if os.path.exists(n):
        write(os.path.join(fix, "net-reyes-sends.txt"),
              "the server's sends (fnv-1a of each rcSend after the byte swap), commits and bucket-channel calls on the starting tree for tools/scenes/netbucket-tsm.rib (spec 064, B-6)",
              [l.rstrip("\n") for l in open(n)])


if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    main(sys.argv[1], sys.argv[2])
