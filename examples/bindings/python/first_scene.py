#!/usr/bin/env python3
# first_scene.py: one lit sphere through the Python binding (prman.py).
#
#   first_scene.py              write the scene as RIB to standard output
#   first_scene.py scene.rib    write it to a file (the name must end in .rib)
#   first_scene.py orender      run orender and send the scene to it (writes first_scene.tif)
#
# The same scene is written by first_scene.c and first_scene.lua.
import os
import sys

# Find prman.py: PRMAN_PYTHON_DIR if set, else the source tree this file sits in
here = os.path.dirname(os.path.abspath(__file__))
sys.path.append(os.environ.get("PRMAN_PYTHON_DIR", os.path.join(here, "..", "..", "..", "src", "python")))

from prman import Ri

ri = Ri()
ri.Begin(sys.argv[1] if len(sys.argv) > 1 else None)

ri.Display("first_scene.tif", ri.FILE, ri.RGBA)
ri.Format(320, 240, 1.0)
ri.Projection(ri.PERSPECTIVE, {"fov": 30.0})
ri.Translate(0.0, 0.0, 5.0)

ri.WorldBegin()
ri.LightSource(ri.AMBIENTLIGHT, {"intensity": 0.1})
ri.LightSource(ri.DISTANTLIGHT, {"intensity": 1.0})

ri.AttributeBegin()
ri.Color([1.0, 0.3, 0.1])
ri.Surface(ri.PLASTIC, {"Ks": 0.6})
ri.Sphere(1.0, -1.0, 1.0, 360.0)
ri.AttributeEnd()
ri.WorldEnd()

ri.End()
