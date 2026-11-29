---@meta radium.utils

---@class radium.utils
local utils = {}

---Runs a shell command with `/bin/sh -c`
---
---```lua
---utils.sh("firefox")
---{ { "mod4" }, "return", function() utils.sh("alacritty") end }
---```
---@param cmd string
function utils.sh(cmd) end

return utils
