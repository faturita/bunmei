#version 330 core

// One instance per HUD mark (font/DrawFonts.cpp): screen pixels, y down.
layout(location = 0) in vec4 aRect;     // x, y (top-left), w, h
layout(location = 1) in vec3 aInfo;     // texture array layer, su, sv

uniform mat4 VP;

out vec2 vUV;
flat out float vLayer;

const vec2 corners[4] = vec2[](vec2(0,0), vec2(1,0), vec2(0,1), vec2(1,1));

void main() {
    vec2 c = corners[gl_VertexID];
    vUV = c * aInfo.yz;             // Only the mark's own pixels (loadTextureArray()).
    vLayer = aInfo.x;
    gl_Position = VP * vec4(aRect.xy + c*aRect.zw, 0.0, 1.0);
}
