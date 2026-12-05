#version 120
attribute vec2 vertex;
uniform vec2 screen;
uniform vec2 origin;
varying vec2 pos;

void main() {
	pos = vertex - origin;
	gl_Position = vec4(vertex.x * 2.0 / screen.x - 1.0, 1.0 - vertex.y * 2.0 / screen.y, 0.0, 1.0);
}
