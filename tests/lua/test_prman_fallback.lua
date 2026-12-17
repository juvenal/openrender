-- Spec 042 (direct integrator), FR-017, Fallback_Token_Bindings_lua: the Lua RIB helper writes Option and Attribute "shade" "string surfacefallback".
-- The helper has no per-token table, so the token is accepted by its generic writers; this test pins the text. Plain Lua (5.4 and 5.5). The helper
-- directory comes from PRMAN_LUA_DIR; the file is written to the working directory and removed afterwards.
package.path = (os.getenv("PRMAN_LUA_DIR") or "src/lua") .. "/?.lua;" .. package.path
local prman = require("prman")

local target = "fallback_helper_lua.rib"
local ri = prman.Ri:new()
ri:Begin(target)
ri:Option("shade", { ["string surfacefallback"] = "hybrid" })
ri:AttributeBegin()
ri:Attribute("shade", { ["string surfacefallback"] = "error" })
ri:AttributeEnd()
ri:End()
local f = io.open(target, "r")
assert(f, "not generated: " .. target)
local content = f:read("*all")
f:close()
os.remove(target)

local function has_line(text, line)
    for l in text:gmatch("[^\r\n]+") do
        if (l:gsub("^%s+", "")) == line then
            return true
        end
    end
    return false
end
assert(has_line(content, 'Option "shade" "string surfacefallback" ["hybrid"]'), content)
assert(has_line(content, 'Attribute "shade" "string surfacefallback" ["error"]'), content)

-- FR-017: the bindings guide documents the parameter (the helper writes it through its generic writers, so the guide is where it is stated)
local root = (os.getenv("PRMAN_LUA_DIR") or "src/lua") .. "/../.."
local g = io.open(root .. "/DEVNOTES_DETAILS/BINDINGS_GUIDE.md", "r")
assert(g, "BINDINGS_GUIDE.md not found")
local guide = g:read("*all")
g:close()
assert(guide:find("surfacefallback", 1, true), "BINDINGS_GUIDE.md does not name the surfacefallback parameter")
