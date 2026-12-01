---@meta radium.modes

---@alias radium.modeid "maximized"|"carousel"

---@class radium.modes
local modes = {}

---Turns a mode on/off for the viewed tag.
---
---```lua
---radium.modes.toggle("maximized")
---```
---@param id radium.modeid
function modes.toggle(id) end

return modes
