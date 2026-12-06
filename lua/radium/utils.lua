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

---Rich text utility functions
---@class radium.utils.richtext
utils.richtext = {}

---Doubles every `<`, so the text shows as written instead of as rich text.
---
---```lua
---widgets.text(utils.richtext.escape(songtitle))
---```
---@param text string|number
---@return string
function utils.richtext.escape(text) end

return utils
