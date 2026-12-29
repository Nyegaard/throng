// The mouth at the end of this chunk: a mixture of the four baked ones around the spot on the vowel chart, and as much of the ones with deep pockets as wanted
#include "throat.hlsli"
ByteAddressBuffer baked : register (t0);            // [person][as they are, deep pockets][node][cell]
StructuredBuffer<Singer> who : register (t1);
RWByteAddressBuffer mouths : register (u3);         // [singer][3][cell]

uint blend (uint a, uint b, uint c, uint d, float4 w)
{
    const float lo = dot (w, float4 (f16tof32 (a), f16tof32 (b), f16tof32 (c), f16tof32 (d))), hi = dot (w, float4 (f16tof32 (a >> 16), f16tof32 (b >> 16), f16tof32 (c >> 16), f16tof32 (d >> 16)));
    return f32tof16 (lo) | f32tof16 (hi) << 16;
}

// two at once: k is what the first consonant makes of the vowel v (its own doors: k1), t is the second. Shut wherever either of them is, which a mix would not be
uint2 both (uint2 v, uint2 k, uint2 k1, uint2 t, float a, float b)
{
    uint2 r = 0; for (uint i = 0; i < 2; ++i)
    {
        const float2 V = float2 (f16tof32 (v[i]), f16tof32 (v[i] >> 16)), K = float2 (f16tof32 (k[i]), f16tof32 (k[i] >> 16)), K1 = float2 (f16tof32 (k1[i]), f16tof32 (k1[i] >> 16)), T = float2 (f16tof32 (t[i]), f16tof32 (t[i] >> 16)), x = clamp (min (K + b * (T - V), min (K1 + 1 - a, T + 1 - b)), 0, 1);
        r[i] = f32tof16 (x.x) | f32tof16 (x.y) << 16;
    }
    return r;
}

[numthreads (64, 1, 1)]
void main (uint3 id : SV_DispatchThreadID)
{
    const Singer q = who[id.y]; if (id.x >= q.cells) return;
    const uint one = q.cells * 20, a = q.nodes + q.node * one + id.x * 20, b = a + one, c = a + 9 * one, d = c + one; const float4 w = float4 ((1 - q.wx) * (1 - q.wy), q.wx * (1 - q.wy), (1 - q.wx) * q.wy, q.wx * q.wy);
    const uint4 A = baked.Load4 (a), B = baked.Load4 (b), C = baked.Load4 (c), D = baked.Load4 (d); uint4 r; for (uint k = 0; k < 4; ++k) r[k] = blend (A[k], B[k], C[k], D[k], w);
    uint last = blend (baked.Load (a + 16), baked.Load (b + 16), baked.Load (c + 16), baked.Load (d + 16), w);
    if (q.pockets > 0)
    {
        const uint on = 81 * one; const float2 t = float2 (1 - q.pockets, q.pockets);
        const uint4 E = baked.Load4 (a + on), F = baked.Load4 (b + on), G = baked.Load4 (c + on), H = baked.Load4 (d + on); for (uint j = 0; j < 4; ++j) r[j] = blend (r[j], blend (E[j], F[j], G[j], H[j], w), 0, 0, float4 (t, 0, 0));
        last = blend (last, blend (baked.Load (a + on + 16), baked.Load (b + on + 16), baked.Load (c + on + 16), baked.Load (d + on + 16), w), 0, 0, float4 (t, 0, 0));
    }
    // a consonant: the same spot on a coarser chart, three by three. mouth1 below 0: that much of it, and the first one stays shut as well
    const uint4 r0 = r; const uint last0 = last; uint4 k1 = 0; uint k2 = 0;
    for (uint h = 0; h < 2; ++h)
    {
        const uint letter = h ? q.says1 : q.says0; const float much = h ? abs (q.mouth1) : q.mouth0; if (letter == kNone || much <= 0) continue;
        const float2 at = float2 (q.node % 9 + q.wx, q.node / 9 + q.wy) * 0.25; const uint2 k0 = min (uint2 (at), 1u); const float2 f = at - k0; const float4 u = float4 ((1 - f.x) * (1 - f.y), f.x * (1 - f.y), (1 - f.x) * f.y, f.x * f.y);
        const uint a1 = q.said + (letter * 9 + k0.y * 3 + k0.x) * one + id.x * 20, b1 = a1 + one, c1 = a1 + 3 * one, d1 = c1 + one; const float2 t = float2 (1 - much, much);
        const uint4 E = baked.Load4 (a1), F = baked.Load4 (b1), G = baked.Load4 (c1), H = baked.Load4 (d1); uint4 own; for (uint j = 0; j < 4; ++j) own[j] = blend (E[j], F[j], G[j], H[j], u);
        const uint own1 = blend (baked.Load (a1 + 16), baked.Load (b1 + 16), baked.Load (c1 + 16), baked.Load (d1 + 16), u);
        if (h && q.mouth1 < 0) { r.xy = both (r0.xy, r.xy, k1.xy, own.xy, q.mouth0, much); r.zw = both (r0.zw, r.zw, k1.zw, own.zw, q.mouth0, much); last = both (last0.xx, last.xx, k2.xx, own1.xx, q.mouth0, much).x; break; }
        k1 = own; k2 = own1; for (uint i = 0; i < 4; ++i) r[i] = blend (r[i], own[i], 0, 0, float4 (t, 0, 0));
        last = blend (last, own1, 0, 0, float4 (t, 0, 0));
    }
    for (uint m = 0; m < 3; ++m) if (m == q.newest || q.fresh) { const uint to = ((q.slot * 3 + m) * ROOM + id.x) * 20; mouths.Store4 (to, r); mouths.Store (to + 16, last); }
}
