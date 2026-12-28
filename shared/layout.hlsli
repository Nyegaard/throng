// The one layout all kernels share (see Gpu.h). The settings block (b0) is each plugin's own.
cbuffer Numbers : register (b1) { uint n0, n1, n2, n3, n4, n5, n6, n7; };
static const float TAU = 6.28318530718;

uint hash (uint x) { x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; x ^= x >> 16; return x; }
float rnd (uint x) { return (hash (x) >> 8) * (1.0 / 16777216.0); }
float2 rnd2 (uint x) { return float2 (rnd (x), rnd (x ^ 0x5bd1e995u)); }
float3 rnd3 (uint x) { return float3 (rnd (x), rnd (x ^ 0x5bd1e995u), rnd (x ^ 0x1b873593u)); }
