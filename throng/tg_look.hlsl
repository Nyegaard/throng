// What there is to see in every throat: how full each cell is, and how loud it has been there lately, both the low and the high part of the sound
#include "view.hlsli"
RWStructuredBuffer<uint2> field : register (u0);     // [shown][z][y][x]: full, loud | high, how full around it
RWStructuredBuffer<float4> most : register (u1);     // [shown]
StructuredBuffer<float> state : register (t0);       // the sound's own memory
ByteAddressBuffer baked : register (t1);
ByteAddressBuffer maps : register (t2);

uint cellAt (uint map, int3 q) { if (any (q < 0) || any (q >= SIDE)) return 0xffff; const uint i = (q.z * SIDE + q.y) * SIDE + q.x, w = maps.Load (map + (i >> 1) * 4); return i & 1 ? w >> 16 : w & 0xffff; }
float fullAt (Shown s, uint c)
{
    if (c >= s.cells) return 0; const uint one = s.cells * 20, a = s.nodes + s.node * one + c * 20 + 12;
    const float4 v = f16tof32 (uint4 (baked.Load (a), baked.Load (a + one), baked.Load (a + 9 * one), baked.Load (a + 10 * one)) & 0xffff);
    const float full = lerp (lerp (v.x, v.y, s.wx), lerp (v.z, v.w, s.wx), s.wy); if (s.pockets <= 0) return full;
    const uint b = a + 81 * one; const float4 u = f16tof32 (uint4 (baked.Load (b), baked.Load (b + one), baked.Load (b + 9 * one), baked.Load (b + 10 * one)) & 0xffff);
    return lerp (full, lerp (lerp (u.x, u.y, s.wx), lerp (u.z, u.w, s.wx), s.wy), s.pockets);
}
groupshared float2 tops[1024];

[numthreads (1024, 1, 1)]
void main (uint3 group : SV_GroupID, uint me : SV_GroupIndex)
{
    if (group.x >= count) return; const Shown s = shown[group.x]; const uint base = s.slot * 3 * ROOM; float2 top = 0;
    for (uint k = 0; k < 32; ++k)
    {
        const uint i = k * 1024 + me, at = s.slot * 32768 + i; const int3 q = int3 (i % SIDE, i / SIDE % SIDE, i / (SIDE * SIDE)); const uint c = cellAt (s.map, q); const float full = fullAt (s, c); float near1 = c < s.cells ? 1 : 0;
        if (near1 == 0) for (int z = -1; z < 2; ++z) for (int y = -1; y < 2; ++y) for (int x = -1; x < 2; ++x) if (cellAt (s.map, q + int3 (x, y, z)) < s.cells) near1 = 1;
        float2 was = 0; { const uint2 o = field[at]; was = float2 (f16tof32 (o.x >> 16), f16tof32 (o.y)); }
        if (c < s.cells) { const float p = state[base + c], d = (p - state[base + ROOM + c]) * 12; was = lerp (was, min (float2 (p * p, d * d) * 1e-3, 6e4), s.light.y > 0 ? quick : 0); if (full > 0.3) top = max (top, was); } else was = 0;
        field[at] = uint2 (f32tof16 (full) | f32tof16 (was.x) << 16, f32tof16 (was.y) | f32tof16 (near1) << 16);
    }
    tops[me] = top; GroupMemoryBarrierWithGroupSync();
    if (me < 32) { float2 m = 0; for (uint j = 0; j < 32; ++j) m = max (m, tops[me * 32 + j]); tops[me] = m; }
    GroupMemoryBarrierWithGroupSync();
    if (me == 0) { float2 m = 0; for (uint j = 0; j < 32; ++j) m = max (m, tops[j]); most[s.slot] = float4 (m, 0, 0); }
}
