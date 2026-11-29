---@meta radium.keybinds

---@class radium.keybinds.api
local keybinds = {}

---Adds a keybind.
---
---```lua
---radium.keybinds.bind({ { "mod4" }, key, function() radium.bar.switchtag("1") end })
---```
---@param bind radium.keybind|radium.key[]
function keybinds.bind(bind) end

---Removes the keybind that uses exactly these modifiers and key.
---Does nothing if no keybind uses them.
---
---```lua
---radium.keybinds.unbind({ "mod4", "shift" }, "q")
---```
---@param modifiers radium.modifier[]
---@param key radium.key
function keybinds.unbind(modifiers, key) end

return keybinds
