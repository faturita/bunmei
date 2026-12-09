#version 330 core

in vec2 vUV;
flat in float vLayer;
flat in vec4 vColor;
out vec4 FragColor;

uniform sampler2DArray unitSampler;

// Mode (vColor.a), one per texture rule of bunmei's openglutils/FontsBitmap:
//   0  preloadUnitTexture(): the key green (96,224,100) becomes the faction colour (units,
//      tinted icons).  Also a plain sprite: one without key green is drawn as it is.
//   1  preloadCityTexture(): every pixel that is not fully opaque becomes the colour, opaque.
//   2  drawBox(): a solid box of the colour (no texture).
//   3  preloadFontTexture(): a glyph, red < 100 transparent, the rest white.
void main() {
    int mode = int(vColor.a + 0.5);
    if (mode == 2) { FragColor = vec4(vColor.rgb/255.0, 1.0); return; }

    vec4 t = texture(unitSampler, vec3(vUV, vLayer));
    if (mode == 1)
    {
        if (t.a < 1.0) t = vec4(vColor.rgb/255.0, 1.0);
    }
    else if (mode == 3)
    {
        if (t.r*255.0 < 100.0) discard;
        t = vec4(1.0);
    }
    else
    {
        vec3 rgb = floor(t.rgb*255.0 + 0.5);
        if (rgb == vec3(96.0, 224.0, 100.0))
            t.rgb = vColor.rgb/255.0;
    }
    FragColor = t;
}
