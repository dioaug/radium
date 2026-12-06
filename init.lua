local radium = require("radium")
local widgets = require("radium.widgets")
local utils = require("radium.utils")

Terminal = "alacritty"

-- radium.load_fonts("fonts/")

radium.preferences = {
	modkey = "mod4", -- Super
	defaultlayout = "spiral",
	windows = {
		resizestep = 50,
	},
}

radium.theme = require("radium.themes.default")({
	colorscheme = "dark",
	window = {
		borderwidth = 2,
		bordercolornormal = "#333333",
		bordercolorhover = "#444444",
		bordercolorselected = "#90ff40",
		cornerradius = 10,
		shadow = { x = 0, y = 0, blur = 8, spread = 2, color = "#0000007b" },
	},
})

radium.on_startup(function()
	-- utils.sh("flameshot")
end)

local tags = {
	{ id = "tag1", title = "1", key = "1", mode = "maximized" },
	{ id = "tag2", title = "2", key = "2" },
	{ id = "tag3", title = "3", key = "3" },
	{ id = "tag4", title = "4", key = "4" },
	{ id = "tag5", title = "5", key = "5" },
	{ id = "tag6", title = "6", key = "6" },
	{ id = "tag7", title = "7", key = "7" },
	{ id = "tag8", title = "8", key = "8" },
	{ id = "tag9", title = "9", key = "9" },
}

radium.bar = {
	modules = {
		left = {
			radium.bar.modules.tags({
				tags,
				config = {
					hidevacant = false, -- hides tags with no windows
				},
			}),
		},
		center = {
			radium.bar.modules.wintitle(),
		},
		right = {
			radium.bar.modules.systray(),
			radium.bar.modules.custom({
				function()
					return os.date("%H:%M")
				end,
				config = {
					updateinterval = 1,
				},
			}),
		},
	},
}

radium.layouts = {
	{
		id = "columns",
		name = "Columns",
		symbol = "[|]",
		function(n, width, height)
			local geometries = {}
			for i = 1, n do
				geometries[i] = { x = (i - 1) * width / n, y = 0, width = width / n, height = height }
			end
			return geometries
		end,
	},
}

radium.scratchpads = {
	{
		id = "terminal",
		{ Terminal },
		config = {
			locked = true,
			fullscreen = true,
			maxwidth = 1050,
			maxheight = 750,
			overlay = {
				enabled = true,
				closeonclick = true,
				color = "#000000c2",
			},
		},
	},
}

radium.keybinds = {
	{ { "mod" },             "d",      function() utils.sh("rofi -show run") end, desc = "optional description" },
	{ { "mod" },             "return", function() utils.sh(Terminal) end },

	{ { "mod" },             "escape", function() radium.scratchpads.toggle("terminal") end },

	{ { "mod" },             "t",      function() radium.layouts.set("spiral") end },
	{ { "mod" },             "w",      function() radium.layouts.set("columns") end },
	{ { "mod" },             "m",      function() radium.modes.toggle("maximized") end },
	{ { "mod" },             "tab",    function() radium.modes.toggle("carousel") end },

	{ { "mod" },            "b",      function() radium.bar.toggle() end },

	{ { "mod" },             "space",  function() radium.windows.selected.togglefloating() end },
	{ { "mod" },             "f",      function() radium.windows.selected.togglefullscreen() end },

	{ { "mod", "shift" },    "q",      function() radium.windows.selected.kill() end },

	{ { "mod" },             "left",   function() radium.windows.selected.focusdir("left") end },
	{ { "mod" },             "right",  function() radium.windows.selected.focusdir("right") end },
	{ { "mod" },             "up",     function() radium.windows.selected.focusdir("up") end },
	{ { "mod" },             "down",   function() radium.windows.selected.focusdir("down") end },
	{ { "mod", "shift" },    "left",   function() radium.windows.selected.placedir("left") end },
	{ { "mod", "shift" },    "right",  function() radium.windows.selected.placedir("right") end },
	{ { "mod", "shift" },    "up",     function() radium.windows.selected.placedir("up") end },
	{ { "mod", "shift" },    "down",   function() radium.windows.selected.placedir("down") end },

	{ { "mod" },             "h",      function() radium.windows.selected.focusdir("left") end },
	{ { "mod" },             "l",      function() radium.windows.selected.focusdir("right") end },
	{ { "mod" },             "k",      function() radium.windows.selected.focusdir("up") end },
	{ { "mod" },             "j",      function() radium.windows.selected.focusdir("down") end },
	{ { "mod", "shift" },    "h",      function() radium.windows.selected.placedir("left") end },
	{ { "mod", "shift" },    "l",      function() radium.windows.selected.placedir("right") end },
	{ { "mod", "shift" },    "k",      function() radium.windows.selected.placedir("up") end },
	{ { "mod", "shift" },    "j",      function() radium.windows.selected.placedir("down") end },

	{ { "mod", "control" },  "h",      function() radium.windows.selected.resize("left") end },
	{ { "mod", "control" },  "l",      function() radium.windows.selected.resize("right") end },
	{ { "mod", "control" },  "k",      function() radium.windows.selected.resize("up") end },
	{ { "mod", "control" },  "j",      function() radium.windows.selected.resize("down") end },

	{ { "mod", "shift" },    "delete", function() radium.quit() end },
	{ { "mod", "shift" },    "r",      function() radium.reload() end },
}

for _, tag in ipairs(tags) do
	radium.keybinds.bind({ { "mod" },                      tag.key, function() radium.bar.switchtag(tag.id) end })
	radium.keybinds.bind({ { "mod", "control" },           tag.key, function() radium.bar.toggletag(tag.id) end })
	radium.keybinds.bind({ { "mod", "shift" },             tag.key, function() radium.windows.selected.movetotag(tag.id) end })
	radium.keybinds.bind({ { "mod", "control", "shift" },  tag.key, function() radium.windows.selected.toggletag(tag.id) end })
end
