#!/usr/bin/env lua
-- first_scene.lua: one lit sphere through the Lua binding (prman.lua).
--
--   first_scene.lua              write the scene as RIB to standard output
--   first_scene.lua scene.rib    write it to a file (the name must end in .rib)
--   first_scene.lua orender      run orender and send the scene to it (writes first_scene.tif)
--
-- The same scene is written by first_scene.c and first_scene.py.

-- Find prman.lua: PRMAN_LUA_DIR if set, else the source tree this file sits in
local here = debug.getinfo(1, "S").source:sub(2):match("(.*[/\\])") or "./"
package.path = (os.getenv("PRMAN_LUA_DIR") or (here .. "../../../src/lua")) .. "/?.lua;" .. package.path

local Ri = require("prman").Ri

local ri = Ri:new()
ri:Begin(arg[1])

ri:Display("first_scene.tif", ri.FILE, ri.RGBA)
ri:Format(320, 240, 1.0)
ri:Projection(ri.PERSPECTIVE, { fov = 30.0 })
ri:Translate(0.0, 0.0, 5.0)

ri:WorldBegin()
ri:LightSource(ri.AMBIENTLIGHT, { intensity = 0.1 })
ri:LightSource(ri.DISTANTLIGHT, { intensity = 1.0 })

ri:AttributeBegin()
ri:Color({ 1.0, 0.3, 0.1 })
ri:Surface(ri.PLASTIC, { Ks = 0.6 })
ri:Sphere(1.0, -1.0, 1.0, 360.0)
ri:AttributeEnd()
ri:WorldEnd()

ri:End()
