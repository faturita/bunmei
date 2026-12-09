#version 330 core

in vec2 vUV;
flat in float vLayer;
out vec4 FragColor;

uniform sampler2DArray hudSampler;

void main() {
    FragColor = texture(hudSampler, vec3(vUV, vLayer));    // As it is (GL_REPLACE in bunmei).
}
