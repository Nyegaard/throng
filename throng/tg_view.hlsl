// The throng: throats of glass on a dark stage, with nothing around them. The light inside is the sound itself, brightest where the air is squeezed the most,
// and its colour is its pitch: embers for the low part, gold and then blue where the high resonances have their place.
#include "view.hlsli"
RWStructuredBuffer<uint> canvas : register (u0);
StructuredBuffer<uint2> field : register (t0);
StructuredBuffer<float4> most : register (t1);

float3 cell (uint base, int3 q) { q = clamp (q, 0, SIDE - 1); const uint2 v = field[base + (q.z * SIDE + q.y) * SIDE + q.x]; return float3 (f16tof32 (v.x), f16tof32 (v.x >> 16), f16tof32 (v.y)); }
// smooth: a parabola through three cells each way. Quick: a straight line through two
float3 smooth1 (uint base, float3 p)
{
    const float3 g = floor (p), f = p - g; const float3 w[3] = { 0.5 * (1 - f) * (1 - f), 0.5 + f * (1 - f), 0.5 * f * f }; float3 s = 0;
    [unroll] for (int z = 0; z < 3; ++z) [unroll] for (int y = 0; y < 3; ++y) [unroll] for (int x = 0; x < 3; ++x) s += w[x].x * w[y].y * w[z].z * cell (base, int3 (g) + int3 (x - 1, y - 1, z - 1));
    return s;
}
float3 quick1 (uint base, float3 p)
{
    const float3 h = p - 0.5, g = floor (h), f = h - g; float3 s = 0;
    [unroll] for (int k = 0; k < 8; ++k) { const int3 o = int3 (k & 1, k >> 1 & 1, k >> 2); const float3 w = lerp (1 - f, f, (float3) o); s += w.x * w.y * w.z * cell (base, int3 (g) + o); }
    return s;
}
float3 see (uint base, float3 p) { return close1 > 0.5 ? smooth1 (base, p) : quick1 (base, p); }
float3 colour (float h)
{
    const float3 a = float3 (1.0, 0.20, 0.09), b = float3 (1.0, 0.56, 0.18), c = float3 (0.55, 0.85, 0.75), d = float3 (0.28, 0.50, 1.0); h = saturate (h) * 3;
    return h < 1 ? lerp (a, b, h) : h < 2 ? lerp (b, c, h - 1) : lerp (c, d, h - 2);
}

[numthreads (8, 8, 1)]
void main (uint3 id : SV_DispatchThreadID)
{
    const uint2 px = uint2 (id.x, id.y + n0); if (px.x >= n2 || id.y >= n1) return;
    const float2 uv = (float2 (px) + 0.5 - 0.5 * float2 (n2, n3)) / n3; const float3 u = normalize (ahead.xyz * lens + right.xyz * uv.x - upward.xyz * uv.y), e = eye.xyz;
    float3 col = lerp (float3 (0.005, 0.004, 0.007), float3 (0.024, 0.014, 0.020), exp (-3.4 * dot (uv - float2 (-0.1, 0.05), uv - float2 (-0.1, 0.05)))), sum = 0; float clear = 1;
    const float3 lamp = normalize (float3 (0.35, -0.6, 0.8)); const float dither = rnd (px.x + px.y * 4099 + (uint) frame * 77711);
    // the floor, with some of their light on it
    if (u.z < 0) { const float t = -e.z / u.z; const float3 p = e + u * t; float3 f = 0; for (uint k = 0; k < count; ++k) { const float2 o = (p.xy - shown[k].place.xy - float2 (2, 0)) / (9 * shown[k].place.w); f += colour (0.25) * shown[k].light.y * exp (-dot (o, o)) * 0.055; } col += f * smoothstep (900, 60, t); }
    [loop] for (uint k = 0; k < count && clear > 0.03; ++k)
    {
        const Shown s = shown[k]; const float size = s.place.w; if (s.light.x < 0.01) continue;
        // into the throat's own cells: across (away from us), forward, up
        const float3 o = (e - s.place.xyz) / size, v = u / size; const float3 from = float3 (o.y + 9, o.x + 12, o.z), way = float3 (v.y, v.x, v.z), inv = 1 / way;
        const float3 a = (float3 (0.5, 0.5, 0.5) - from) * inv, b = (float3 (23, 38, 30) - from) * inv; const float t0 = max (max (min (a.x, b.x), min (a.y, b.y)), max (min (a.z, b.z), 0)), t1 = min (min (max (a.x, b.x), max (a.y, b.y)), max (a.z, b.z)); if (t0 >= t1) continue;
        const uint base = s.slot * 32768; const float2 top = max (most[s.slot].xy, 1e-6); const float step = (close1 > 0.5 ? 0.45 : 0.7) * size, thick = step / size; const float lit = s.light.x;
        [loop] for (float t = t0 + step * dither; t < t1 && clear > 0.03; t += step)
        {
            const float3 p = from + way * t; float3 glow = 0; float dense = 0;
            // the folds, and the sound leaving the lips
            const float3 f = p - s.folds.xyz - float3 (0, 0, 0.3); glow += float3 (1.0, 0.42, 0.24) * exp (-dot (f * float3 (0.8, 0.55, 1.3), f * float3 (0.8, 0.55, 1.3)) * 0.8) * s.light.y * 0.9;
            const float3 m = p - s.lips.xyz; const float r = length (m); if (m.y > 0 && r < 15) { const float ring = 0.5 + 0.5 * cos (r * 1.7 - time * 9 + s.light.z); glow += float3 (0.95, 0.72, 0.55) * ring * ring * ring * exp (-r * 0.27) * saturate (m.y / r * 1.6 - 0.35) * saturate (r - 0.8) * s.light.y * 0.075; }
            const int3 c = (int3) p;
            if (all (c >= 0) && all (c < SIDE) && f16tof32 (field[base + (c.z * SIDE + c.y) * SIDE + c.x].y >> 16) > 0)
            {
                const float3 x = see (base, p);
                if (x.x > 0.02)
                {
                    const float h = 0.7; const float3 g = float3 (see (base, p + float3 (h, 0, 0)).x, see (base, p + float3 (0, h, 0)).x, see (base, p + float3 (0, 0, h)).x) - x.x; const float steep = length (g); const float3 n = -g / max (1e-4, steep), wn = float3 (n.y, n.x, n.z);
                    const float skin = smoothstep (0.04, 0.30, x.x) * smoothstep (1.0, 0.45, x.x), edge = pow (1 - abs (dot (wn, u)), 2.5), face = saturate (dot (wn, lamp)); const float3 mirror = reflect (u, wn);
                    const float loud = sqrt (saturate (x.y / top.x)), high = sqrt (saturate (x.z / top.y)), hue = high / (loud + high + 0.02);
                    glow += skin * lit * (float3 (0.66, 0.42, 0.42) * (0.03 + 0.07 * face + 0.34 * edge) + float3 (1, 0.95, 0.9) * 1.6 * pow (saturate (dot (mirror, lamp)), 26));
                    const float power = pow (0.5 * loud + 0.5 * high, 2.0); glow += colour (hue * 2.1 - 0.52) * power * smoothstep (0.03, 0.5, x.x) * s.light.y * (close1 > 0.5 ? 0.50 : 0.60); dense = skin * (0.10 + 0.30 * edge) * lit + 0.05 * smoothstep (0.1, 0.6, x.x) * lit;
                }
            }
            sum += clear * glow * thick * 0.55 * s.light.w; clear *= 1 - saturate (dense * thick) * s.light.w;
        }
    }
    col = col * clear + sum; col *= 1 - 0.35 * dot (uv * float2 (0.7, 1.1), uv * float2 (0.7, 1.1));
    col = 1 - exp (-col * 1.8); col = pow (saturate (col), 1 / 2.15) + (dither - 0.5) / 255;
    const uint3 c = (uint3) (saturate (col) * 255 + 0.5); canvas[px.x + px.y * n2] = 0xff000000u | (c.r << 16) | (c.g << 8) | c.b;
}
