---@meta radium.scratchpads

---@alias radium.scratchpads radium.scratchpad[]

---Setting `radium.scratchpads` creates scratchpads: groups of windows that work like a tag but
---show on top of everything. The programs start the first time the scratchpad opens.
---
---```lua
---radium.scratchpads = {
---    { id = "web", { "firefox", "alacritty" }, config = {
---        locked = true, layout = "spiral", mode = "maximized",
---        overlay = { color = "#00000099", closeonclick = true },
---    } },
---}
---```
---@class radium.scratchpad
---@field [1] string|string[] The program or programs it starts, as shell commands
---@field id string Unique id used to toggle it
---@field config? radium.scratchpad.config

---@class radium.scratchpad.config
---@field locked? boolean Its windows can't be resized, moved, retagged or rearranged and its layout can't change, and windows that aren't from its programs open on the tag behind it, `false` if this isn't specified
---@field fullscreen? boolean Covers the whole monitor, `false` if this isn't specified
---@field maxwidth? integer The most pixels its windows' area is wide, centered in the area it covers (the overlay still covers all of it), no limit if this isn't specified
---@field maxheight? integer The most pixels its windows' area is tall, centered like `maxwidth`, no limit if this isn't specified
---@field layout? radium.layoutid Its layout, the scratchpad will use `radium.preferences.defaultlayout` if this isn't specified
---@field mode? radium.modeid A mode that's on when it first opens
---@field overlay? radium.scratchpad.overlay

---@class radium.scratchpad.overlay
---@field enabled? boolean Shows the overlay behind the scratchpad, `true` if this isn't specified
---@field color? string A `#rgb`, `#rgba`, `#rrggbb` or `#rrggbbaa` color, `"#00000099"` if this isn't specified
---@field closeonclick? boolean Clicking the overlay closes the scratchpad, `true` if this isn't specified

---@class radium.scratchpads.api
local scratchpads = {}

---Opens the scratchpad on the focused monitor, or closes it if it's open there.
---
---```lua
---radium.scratchpads.toggle("web")
---```
---@param id string
function scratchpads.toggle(id) end

return scratchpads
