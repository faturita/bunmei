#version 330 core

// Units, cities, map overlays and the city screen: a sprite in world pixels, its colour and
// how the colour is applied (unit_fragment.glsl).
layout(location = 0) in vec4 aRect;     // x,y = centre in world pixels, z,w = width, height.
layout(location = 1) in vec4 aColor;    // r,g,b 0..255, a = mode (unit_fragment.glsl).
layout(location = 2) in vec3 aLayer;    // x,y = the part of the layer that is this sprite (PNG size / layer size), z = layer.

uniform mat4 VP;
uniform float u_shift;          // Horizontal copy offset, to wrap the cylindrical map.

out vec2 vUV;
flat out float vLayer;
flat out vec4 vColor;

// Quad corners for a 4-vertex triangle strip, y grows downwards (south).
const vec2 corners[4] = vec2[](vec2(-0.5,-0.5), vec2(0.5,-0.5), vec2(-0.5,0.5), vec2(0.5,0.5));

void main() {
    vec2 c = corners[gl_VertexID];
    vUV = (c + 0.5) * aLayer.xy;  // The PNG stretched evenly over the quad, as bunmei.
    vLayer = aLayer.z;
    vColor = aColor;
    gl_Position = VP * vec4(aRect.xy + c*aRect.zw + vec2(u_shift, 0.0), 0.0, 1.0);
}
