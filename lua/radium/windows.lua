---@meta radium.windows

---@class radium.windows
---@field selected radium.windows.selected
local windows = {}

---The selected window, the one with focus. Its functions return a function that does the
---action, to be given to a keybind or something else.
---```
---@class radium.windows.selected
local selected = {}

---@alias radium.direction "left"|"right"|"up"|"down"

---Focuses the closest window in that direction, wrapping around the monitor's edges.
---A tiled window only moves the focus to tiled windows, and a floating one to floating
---windows. In the monocle layout, left and down focus the previous window and right and up
---the next one. Does nothing if the direction isn't valid.
---
---```lua
---{ { "mod4" }, "h", radium.windows.selected.focusdir("left") }
---```
---@param direction radium.direction
---@return fun()
---@nodiscard
function selected.focusdir(direction) end

---Swaps the selected window with the closest one in that direction, wrapping around the
---monitor's edges. Does nothing for a floating window or if the direction isn't valid.
---
---```lua
---{ { "mod4", "shift" }, "h", radium.windows.selected.placedir("left") }
---```
---@param direction radium.direction
---@return fun()
---@nodiscard
function selected.placedir(direction) end

---Closes the selected window. A window that can't be asked to close is killed instead.
---
---```lua
---{ { "mod4", "shift" }, "q", radium.windows.selected.kill() }
---```
---@return fun()
---@nodiscard
function selected.kill() end

return windows
