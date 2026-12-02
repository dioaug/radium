---@meta radium.windows

---@class radium.windows
---@field selected radium.windows.selected
local windows = {}

---The selected window, the one with focus.
---@class radium.windows.selected
local selected = {}

---@alias radium.direction "left"|"right"|"up"|"down"

---Focuses the closest window in that direction, wrapping around the monitor's edges.
---A tiled window only moves the focus to tiled windows, and a floating one to floating
---windows. In the monocle layout, left and down focus the previous window and right and up
---the next one. Does nothing if the direction isn't valid.
---
---```lua
---{ { "mod4" }, "h", function() radium.windows.selected.focusdir("left") end }
---```
---@param direction radium.direction
function selected.focusdir(direction) end

---Swaps the selected window with the closest one in that direction, wrapping around the
---monitor's edges. Does nothing for a floating window or if the direction isn't valid.
---
---```lua
---{ { "mod4", "shift" }, "h", function() radium.windows.selected.placedir("left") end }
---```
---@param direction radium.direction
function selected.placedir(direction) end

---Moves the selected window's edge on the specified side. You can adjust the resize
---step by changing `radium.preferences.windows.resizestep`.
---
---```lua
---{ { "mod4", "control" }, "h", function() radium.windows.selected.resize("left") end }
---```
---@param direction radium.direction
function selected.resize(direction) end

---Closes the selected window. A window that can't be asked to close is killed instead.
---
---```lua
---{ { "mod4", "shift" }, "q", function() radium.windows.selected.kill() end }
---```
function selected.kill() end

---Makes the selected window float, or puts a floating one back in the layout.
---Fullscreen windows are left alone, and fixed-size windows always float.
---
---```lua
---{ { "mod4" }, "space", function() radium.windows.selected.togglefloating() end }
---```
function selected.togglefloating() end

---Makes the selected window fullscreen, or takes a fullscreen one out of fullscreen.
---
---```lua
---{ { "mod4" }, "f", function() radium.windows.selected.togglefullscreen() end }
---```
function selected.togglefullscreen() end

---Moves the selected window to the tag with that id, taking it off the tags it was on.
---Does nothing if the tag doesn't exist.
---
---```lua
---{ { "mod4", "shift" }, "1", function() radium.windows.selected.movetotag("1") end }
---```
---@param id string
function selected.movetotag(id) end

---Puts the selected window on the tag with that id too, or takes it off that tag if it's
---already on it. A window's last tag can't be taken off. Does nothing if the tag doesn't exist.
---
---```lua
---{ { "mod4", "control", "shift" }, "1", function() radium.windows.selected.toggletag("1") end }
---```
---@param id string
function selected.toggletag(id) end

return windows
