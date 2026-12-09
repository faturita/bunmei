#version 330 core

in vec2 vUV;
flat in float vLayer;
flat in float vVisible;
out vec4 FragColor;

uniform sampler2DArray tileSampler;

void main() {
    // Unexplored: nothing is drawn there, as in bunmei (the black clear colour shows).
    if (vVisible < 0.5) discard;
    FragColor = texture(tileSampler, vec3(vUV, vLayer));
}
