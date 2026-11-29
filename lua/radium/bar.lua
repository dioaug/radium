---@meta radium.bar

---The bar on each monitor. Setting `radium.bar` sets its modules up, and the groups
---left out stay empty.
---
---```lua
---radium.bar = {
---    modules = {
---        left = { radium.bar.modules.tags({{ { id = "tag1", title = "1" } }}) },
---        center = {},
---        right = {},
---    },
---}
---```
---@class radium.bar
---@field modules radium.bar.modules
local bar = {}

---switches to always tag with that id, and does nothing if the tag doesn't exists.
---
---```lua
---radium.bar.switchtag("tag1")
---```
---@param id string
function bar.switchtag(id) end

---@class radium.bar.modules
---@field left? radium.bar.module[]
---@field center? radium.bar.module[]
---@field right? radium.bar.module[]
local modules = {}

---A module made by a `radium.bar.modules` function.
---@class radium.bar.module

---@class radium.bar.tag
---@field id string Unique id used to switch to the tag
---@field title? string The display name, the tag will use the id if this isn't specified

---@class radium.bar.tagsconfig
---@field hidevacant? boolean Hides the tags without windows, except the viewed ones

---@class radium.bar.tagsargs
---@field [1] radium.bar.tag[]
---@field config? radium.bar.tagsconfig

---Creates radium's tags, in order. They replace the default tags 1 to 9.
---A tag with a missing or invalid id or title isn't created.
---Tags can only be created by the config, up to 31 of them.
---The bar draws only one tags module, so a second one is skipped with an error.
---
---```lua
---radium.bar.modules.tags({{
---    { id = "web", title = "Web" },
---    { id = "tag2" },
---}, config = {}})
---```
---@param args radium.bar.tagsargs
---@return radium.bar.module
function modules.tags(args) end

---Shows the title of each monitor's selected window, and hides itself when the
---monitor has no selected window or the title is empty.
---
---```lua
---radium.bar.modules.wintitle()
---```
---@return radium.bar.module
function modules.wintitle() end

return bar
