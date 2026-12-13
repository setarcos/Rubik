#version 330 core

// Corner of a quad, in pixels from the bottom left of the window.
layout(location = 0) in vec2 corner;

// Size of the viewport, so the corners can be put into clip space directly.
uniform vec2 screen;

void main()
{
    gl_Position = vec4(corner / screen * 2.0 - 1.0, 0.0, 1.0);
}
