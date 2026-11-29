---@meta radium.utils

---@class radium.utils
local utils = {}

---Returns a function that runs a shell command with `/bin/sh -c`
---
---```lua
---utils.sh("firefox")
---```
---@param cmd string
---@return fun()
---@nodiscard
function utils.sh(cmd) end

return utils
