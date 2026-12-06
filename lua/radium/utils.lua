---@meta radium.utils

---@class radium.utils
local utils = {}

---Runs a shell command with `/bin/sh -c`. With a callback, radium calls it with everything the
---command printed to stdout once its output ends, usually when it exits. `utils.sh` returns right
---away, so the output is only there inside the callback, and radium keeps running meanwhile. A
---program the command leaves running in the background can delay the callback until it exits too.
---
---```lua
---utils.sh("firefox")
---{ { "mod4" }, "return", function() utils.sh("alacritty") end }
---utils.sh("date +%H:%M", function(output) print(output) end)
---```
---@param cmd string
---@param callback? fun(output: string)
function utils.sh(cmd, callback) end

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
