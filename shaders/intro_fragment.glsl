#version 330 core

// bunmei2's intro: the generated world turning as a globe while dawn sweeps over it, a starfield,
// and the title.  Screen units: y up, the screen is 1 unit tall, (0,0) is the centre.

out vec4 FragColor;

uniform vec2 uRes;              // Framebuffer size in pixels.
uniform float uTime;            // Seconds since the intro started.
uniform sampler2D uWorld;       // The whole map as drawn by drawMap(); v grows to the north.
uniform sampler2D uLabel;       // R8, one 8-row band per text line, top row first.
uniform vec4 uLine[3];          // Per line: centre x, centre y, font pixel size, character count.

const float PI = 3.14159265;
const vec3 ATMOSPHERE = vec3(0.35, 0.6, 1.0);

float hash12(vec2 p)
{
    vec3 p3 = fract(vec3(p.xyx) * 0.1031);
    p3 += dot(p3, p3.yzx + 33.33);
    return fract((p3.x + p3.y) * p3.z);
}

float noise(vec2 p)
{
    vec2 i = floor(p), f = fract(p);
    f = f*f*(3.0 - 2.0*f);
    return mix(mix(hash12(i), hash12(i + vec2(1,0)), f.x),
               mix(hash12(i + vec2(0,1)), hash12(i + vec2(1,1)), f.x), f.y);
}

float fbm(vec2 p)
{
    float v = 0.0, a = 0.5;
    for (int i = 0; i < 4; i++) { v += a*noise(p); p *= 2.0; a *= 0.5; }
    return v;
}

// One layer of twinkling stars on a grid of the given density.
float starLayer(vec2 uv, float density, float t)
{
    vec2 g = uv*density;
    vec2 cell = floor(g);
    float h = hash12(cell);
    if (h < 0.975) return 0.0;
    vec2 pos = vec2(hash12(cell + 17.0), hash12(cell + 31.0))*0.6 + 0.2;
    float d = length(fract(g) - pos);
    float twinkle = 0.6 + 0.4*sin(t*(1.0 + 3.0*hash12(cell + 5.0)) + h*40.0);
    return smoothstep(0.12, 0.0, d)*twinkle*(h - 0.975)*40.0;
}

vec3 sky(vec2 uv, float t)
{
    float n = fbm(uv*2.2 + vec2(t*0.01, 0.0));
    vec3 nebula = mix(vec3(0.02, 0.02, 0.07), vec3(0.16, 0.06, 0.20), smoothstep(0.45, 0.85, n));
    float s = starLayer(uv, 90.0, t) + 0.7*starLayer(uv + 3.7, 170.0, t);
    return nebula + vec3(0.9, 0.92, 1.0)*s;
}

// --- Text ---

float labelTexel(int line, int ix, int iy)
{
    int n = int(uLine[line].w)*6;
    if (ix < 0 || ix >= n || iy < 0 || iy >= 7) return 0.0;
    return texelFetch(uLabel, ivec2(ix, line*8 + iy), 0).r;
}

// Returns (letter coverage, soft glow around the letters, x in font pixels, y in font pixels).
vec4 textLine(vec2 uv, int line)
{
    vec4 L = uLine[line];
    float width = L.w*6.0 - 1.0;
    vec2 f = (uv - vec2(L.x - width*L.z*0.5, L.y - 3.5*L.z)) / L.z;
    if (f.x < -3.0 || f.x > width + 3.0 || f.y < -3.0 || f.y > 10.0) return vec4(0.0);

    // Font rows are stored top first, f.y grows up.
    int ix = int(floor(f.x)), iyUp = int(floor(f.y));
    float cover = labelTexel(line, ix, 6 - iyUp);

    float glow = 0.0;
    for (int dy = -2; dy <= 2; dy++)
        for (int dx = -2; dx <= 2; dx++)
        {
            vec2 c = vec2(ix + dx, iyUp + dy) + 0.5;
            glow += labelTexel(line, ix + dx, 6 - (iyUp + dy)) * exp(-dot(f - c, f - c)*0.6);
        }
    return vec4(cover, clamp(glow*0.35, 0.0, 1.0), f);
}

void main()
{
    float t = uTime;
    vec2 uv = (gl_FragCoord.xy - 0.5*uRes) / uRes.y;
    vec3 col = sky(uv, t);

    // --- The globe: a slow push-in while the sun comes round from behind it ---
    float ease = smoothstep(0.0, 8.0, t);
    vec2 centre = vec2(0.0, -0.07);
    float R = mix(0.26, 0.30, ease);
    float sunAngle = mix(-2.4, -0.55, ease);
    vec3 L = normalize(vec3(sin(sunAngle), 0.35, cos(sunAngle)));

    vec2 p = (uv - centre) / R;
    float r = length(p);
    float px = 1.0 / (R*uRes.y);        // One screen pixel in globe units, for the antialiased edge.

    if (r < 1.0)
    {
        vec3 n = vec3(p, sqrt(1.0 - r*r));

        // Lean the axis (in the screen plane) and show a bit of the northern hemisphere.
        float tilt = 0.38, nod = 0.30;
        vec3 b = n;
        b.xy = mat2(cos(tilt), -sin(tilt), sin(tilt), cos(tilt)) * b.xy;
        b.yz = mat2(cos(nod), sin(nod), -sin(nod), cos(nod)) * b.yz;

        float lon = atan(b.x, b.z);
        float lat = asin(clamp(b.y, -1.0, 1.0));
        vec2 tc = vec2(lon/(2.0*PI) + 0.5 - t*0.02, lat/PI + 0.5);

        // atan() jumps by a whole turn at the back seam: unwrap the derivatives so mipmapping stays smooth.
        vec2 dx = dFdx(tc), dy = dFdy(tc);
        dx.x -= floor(dx.x + 0.5);
        dy.x -= floor(dy.x + 0.5);
        vec3 albedo = textureGrad(uWorld, tc, dx, dy).rgb;

        float ndl = dot(n, L);
        float day = smoothstep(-0.12, 0.28, ndl);
        float ocean = smoothstep(0.05, 0.2, albedo.b - max(albedo.r, albedo.g));

        vec3 dayCol = albedo*(0.35 + 0.85*clamp(ndl, 0.0, 1.0));
        vec3 nightCol = albedo*0.05 + vec3(0.0, 0.01, 0.03);
        vec3 g = mix(nightCol, dayCol, day);

        // Warm band along the terminator: the dawn itself.
        g += vec3(1.0, 0.45, 0.15)*exp(-pow(ndl/0.12, 2.0))*0.30;

        // Sun glint on the oceans.
        g += vec3(1.0, 0.95, 0.85)*pow(max(dot(reflect(-L, n), vec3(0.0, 0.0, 1.0)), 0.0), 48.0)*ocean*day*0.6;

        // Lights of the first settlements on the night side, appearing one by one.
        vec2 cellCoord = vec2(fract(tc.x)*144.0, tc.y*96.0);
        float h = hash12(floor(cellCoord));
        float threshold = 1.0 - 0.07*smoothstep(1.5, 9.0, t);
        float spark = step(threshold, h)*(1.0 - ocean)*smoothstep(0.35, 0.0, length(fract(cellCoord) - 0.5));
        g += vec3(1.0, 0.72, 0.35)*spark*(1.0 - day)*1.3;

        // Atmosphere seen through the edge of the sphere.
        float fres = pow(1.0 - n.z, 2.5);
        g += ATMOSPHERE*fres*(0.15 + 0.85*smoothstep(-0.3, 0.5, ndl))*0.6;

        col = mix(col, g, smoothstep(1.0, 1.0 - 2.0*px, r));
    }

    // Halo of air around the globe, brighter on the side facing the sun (a backlit rim at first).
    if (r > 1.0 - 2.0*px)
    {
        float facing = 0.3 + 0.7*max(dot(normalize(p), normalize(L.xy + 1e-4)), 0.0);
        col += ATMOSPHERE*exp(-(r - 1.0)*18.0)*0.5*facing*smoothstep(1.0 - 2.0*px, 1.0, r);
    }

    // --- Text ---
    float a0 = smoothstep(1.5, 3.5, t);
    float a1 = smoothstep(3.0, 4.5, t);
    float a2 = smoothstep(5.0, 5.5, t)*(0.55 + 0.45*sin(t*3.0));

    // Title: gold mosaic letters (every font pixel a small tile), with a light sweeping across.
    vec4 T = textLine(uv, 0);
    float width0 = uLine[0].w*6.0 - 1.0;
    vec2 q = fract(T.zw);
    float tileShape = step(0.08, q.x)*step(q.x, 0.92)*step(0.08, q.y)*step(q.y, 0.92);
    vec3 gold = mix(vec3(0.70, 0.40, 0.10), vec3(1.0, 0.88, 0.50), clamp(T.w/7.0, 0.0, 1.0));
    float sweep = exp(-pow((T.z - mod(t*14.0, width0 + 60.0) + 30.0)*0.18, 2.0));
    col = mix(col, col*0.4 + vec3(0.55, 0.25, 0.05)*0.6, T.y*a0);
    col = mix(col, gold + sweep*0.6, T.x*tileShape*a0);

    vec4 S = textLine(uv, 1);
    col = mix(col, col*0.5, S.y*a1*0.6);
    col = mix(col, vec3(0.92, 0.86, 0.72), S.x*a1);

    vec4 P = textLine(uv, 2);
    col += vec3(0.6, 0.7, 1.0)*P.y*a2*0.25;
    col = mix(col, vec3(1.0), P.x*a2);

    // Vignette and the fade in from black.
    col *= 1.0 - 0.35*dot(uv, uv);
    col *= smoothstep(0.0, 2.0, t);
    FragColor = vec4(col, 1.0);
}
