-- Spec 034 (Pattern and Bxdf shader networks), Phase 2 (T024), Pattern_Bindings_lua: the Lua RIB helper writes the Pattern statement as the RIB
-- hand-written statement reads and as ribOut writes it: `Pattern "name" "handle" <parameters>`, the handle mandatory, a reference entry
-- `{["reference color Kd"] = "chk:Cout"}` written as `"reference color Kd" ["chk:Cout"]`, and the call order kept. A missing or empty handle
-- raises at the call (error()): the helper never writes a statement the parser rejects.
--
-- New file; the approved tests/lua/test_prman.lua stays as it is. Registered in CTest (labels `networks`, `helpers`) behind find_program(lua); runs
-- on Lua 5.4 (Linux) and 5.5 (macOS): plain Lua only. The helper directory comes from the environment (PRMAN_LUA_DIR, default src/lua under the
-- current directory); the RIB files are written to the working directory. With a path as argument the shared scene (write_shared_scene) is also
-- written there and kept: the Pattern_Bindings_SameText check compares it with the Python helper's.
--
-- Parameter lists are single-key tables: Lua's `pairs` order is unspecified, so a two-key table would make the written order depend on the
-- interpreter.
--
-- Red until Phase 2's helper task (T034): prman.Ri has no Pattern method (attempt to call a nil value).
package.path = (os.getenv("PRMAN_LUA_DIR") or "src/lua") .. "/?.lua;" .. package.path
local prman = require("prman")

local function read_back(path)
    local f = io.open(path, "r")
    assert(f, "not generated: " .. path)
    local content = f:read("*all")
    f:close()
    os.remove(path)
    return content
end

local function line_index(content, line)
    local n = 0
    for l in content:gmatch("[^\r\n]+") do
        n = n + 1
        if (l:gsub("^%s+", "")) == line then
            return n
        end
    end
    return nil
end

local function write_shared_scene(target)
    local ri = prman.Ri:new()
    ri:Begin(target)
    ri:Pattern("checker", "chk", { ["float frequency"] = 8 })
    ri:Pattern("scale", "sc", { ["reference color Kd"] = "chk:Cout" })
    ri:Bxdf("diffuse", "m1")
    ri:Surface("matte", { ["reference color Kd"] = "sc:Cout" })
    ri:End()
end

local function test_pattern_statements()
    local target = "pattern_helper_lua.rib"
    local ri = prman.Ri:new()
    ri:Begin(target)
    ri:Pattern("checker", "chk")
    ri:Pattern("checker", "chk2", { ["float frequency"] = 8 })
    ri:Pattern("scale", "sc", { ["reference color Kd"] = "chk:Cout" })
    ri:Pattern("scale", "sc2", { ["reference float x"] = "chk:f" })
    ri:Bxdf("diffuse", "m1")
    ri:Surface("matte", { ["reference color Kd"] = "sc:Cout" })
    ri:End()
    local content = read_back(target)
    print("--- Generated Lua RIB ---")
    print(content)
    print("-------------------------")

    assert(line_index(content, 'Pattern "checker" "chk"'), content)
    assert(line_index(content, 'Pattern "checker" "chk2" "float frequency" [8]'), content)
    assert(line_index(content, 'Pattern "scale" "sc" "reference color Kd" ["chk:Cout"]'), content)
    assert(line_index(content, 'Pattern "scale" "sc2" "reference float x" ["chk:f"]'), content)
    assert(line_index(content, 'Surface "matte" "reference color Kd" ["sc:Cout"]'), content)
    assert(line_index(content, 'Pattern "scale" "sc" "reference color Kd" ["chk:Cout"]') < line_index(content, 'Surface "matte" "reference color Kd" ["sc:Cout"]'), content)
    assert(line_index(content, 'Bxdf "diffuse" "m1"') < line_index(content, 'Surface "matte" "reference color Kd" ["sc:Cout"]'), content)
end

local function test_handle_required()
    local target = "pattern_helper_handle_lua.rib"
    local ri = prman.Ri:new()
    ri:Begin(target)
    assert(not pcall(function() ri:Pattern("checker", nil) end), "Pattern with a nil handle did not raise")
    assert(not pcall(function() ri:Pattern("checker", "") end), "Pattern with an empty handle did not raise")
    assert(not pcall(function() ri:Pattern("checker") end), "Pattern with no handle did not raise")
    ri:End()
    local content = read_back(target)
    assert(not content:find("Pattern", 1, true), content) -- nothing was written for the refused calls
end

if arg and arg[1] then
    write_shared_scene(arg[1])
end
test_pattern_statements()
test_handle_required()
print("test_prman_pattern: ok")
