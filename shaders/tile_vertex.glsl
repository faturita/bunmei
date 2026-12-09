#version 330 core

// One instance per sprite: x,y = centre in world pixels, z = size, w = texture array layer.
layout(location = 0) in vec4 aTile;
// The REAL tile (lat,lon) whose fog of war gates this sprite.
layout(location = 1) in vec2 aVisTile;
layout(location = 2) in vec2 aScale;    // The part of the layer that is this sprite (PNG size / layer size).

uniform mat4 VP;
uniform float u_shift;          // Horizontal copy offset, to wrap the cylindrical map.
uniform sampler2D visibility;   // One texel per tile, row = lat-minlat, column = lon-minlon.
uniform int u_fog;              // 0 = draw every tile (intro), 1 = only explored ones.
uniform ivec2 u_mapMin;         // (minlon, minlat)

out vec2 vUV;
flat out float vLayer;
flat out float vVisible;

// Quad corners for a 4-vertex triangle strip, y grows downwards (south).
const vec2 corners[4] = vec2[](vec2(-0.5,-0.5), vec2(0.5,-0.5), vec2(-0.5,0.5), vec2(0.5,0.5));

void main() {
    vec2 c = corners[gl_VertexID];
    vUV = (c + 0.5) * aScale;     // The PNG stretched evenly over the quad, as bunmei.
    vLayer = aTile.w;
    vVisible = 1.0;
    if (u_fog == 1)
        vVisible = texelFetch(visibility, ivec2(int(aVisTile.y) - u_mapMin.x, int(aVisTile.x) - u_mapMin.y), 0).r;
    gl_Position = VP * vec4(aTile.xy + c*aTile.z + vec2(u_shift, 0.0), 0.0, 1.0);
}
