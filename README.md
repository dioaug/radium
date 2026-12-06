Radium Window Manager
============================

Requirements
------------
In order to build radium you need the Xlib, Xcomposite, Xdamage, OpenGL
(GLX), librsvg and Lua 5.4 header files.

Installation
------------
Run the following command to build and install radium (if
necessary as root):

    make clean install

Running radium
-----------
Add the following line to your .xinitrc to start radium using startx:

    exec radium

Configuration
-------------
radium runs ~/.config/radium/init.lua when it starts, or
$XDG_CONFIG_HOME/radium/init.lua when XDG_CONFIG_HOME is set. When that
file doesn't exist, it runs the default configuration installed in
/usr/local/share/radium/init.lua. To customize it, copy it first:

    mkdir -p ~/.config/radium
    cp /usr/local/share/radium/init.lua ~/.config/radium/