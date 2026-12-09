#version 330 core

// HUD text: triangles of the GLUT stroke font (font/DrawFonts.cpp), screen pixels, y down.
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec3 aColor;

uniform mat4 VP;

out vec3 vColor;

void main() {
    vColor = aColor;
    gl_Position = VP * vec4(aPos, 0.0, 1.0);
}
