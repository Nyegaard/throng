// One thread group is one singer. The air in the throat lives in the group's own fast memory, and takes all the steps of a chunk without ever leaving the core.
// Every step: each cell looks at its six neighbours through doors that are more or less open. The first 32 threads are also the vocal folds.
#include "throat.hlsli"
RWStructuredBuffer<float> state : register (u0);     // [singer][3][cell]: pressure now, a step ago, how fast the skin moves
RWStructuredBuffer<float> heard : register (u1);     // [singer][step]: what leaves the lips
RWStructuredBuffer<float> folds : register (u2);     // [singer][8]
ByteAddressBuffer links : register (t0);             // [person][cell]: six neighbours
StructuredBuffer<Singer> who : register (t1);
ByteAddressBuffer mouths : register (t2);            // [singer][3][cell]
cbuffer Steady : register (b0) { uint steps, room; float dt, give, slow, rub, soak, dense, speed, sp1, sp2; uint talkers; };         // talkers: where in `who` those begin who sing words

groupshared float air[2 * ROOM]; groupshared float part[64];
#ifdef TALK
// What words need on top, compiled apart (tg_talk.hlsl) so that a choir that only sings vowels pays nothing for it:
//   a nose         twenty pieces of tube and two hollows, one to a thread
//   a narrow place the air loses its push there and hisses a little further on. How much flows through it is added up from what its doors let through
//   lips           that can close on a stream, hold the pressure and let it burst
// The pressure alone knows nothing of a steady stream, so the two streams that matter (through the narrow place, out of the lips) are kept as numbers. Every wave works them out for itself, all with the same result
groupshared float nose[64]; groupshared float4 sums[64]; groupshared float stream[2];
#define TUBE 20
float noseArea (float k) { const float u = k / TUBE; return u < 0.18 ? 2.6 : u < 0.75 ? 2.0 - 0.6 * (u - 0.18) : u < 0.9 ? 1.4 : 1.0; }      // cm2; the measures of the nose are those of CHIMERA (MIT, Copyright (c) 2026 Jameson Hodge, github.com/jamesondh/chimera-vocal-synth)
float bell (uint h) { return ((h & 65535) + (h >> 16)) * (2.449 / 65536) - 2.449; }
// noise of a jet of v m/s out of A m2: quiet below a certain speed, brighter the faster and the narrower
float rush (float v, float A, float die, inout float held) { const float d = sqrt (4 * max (A, 1e-7) / 3.14159265), re = v * d / 1.6e-5, on = re > 1700 ? 1 - 1700.0 * 1700.0 / (re * re) : 0; held += (die - held) * (1 - exp (-6.2831853 * dt * clamp (0.1 * v / d, 200, 40000))); return on * 0.5 * dense * v * v * sqrt (0.5 / dt * d / max (v, 1)) * held; }
#endif
static const float kAny = 6.28318530718;

struct Doors { float3 lo, hi; float loss, spring, skin, lip, push; };
uint2 pack (float4 v) { const uint4 h = f32tof16 (v); return uint2 (h.x | h.y << 16, h.z | h.w << 16); }
float4 unpack (uint2 v) { return float4 (f16tof32 (v.x), f16tof32 (v.x >> 16), f16tof32 (v.y), f16tof32 (v.y >> 16)); }

[numthreads (THREADS, 1, 1)]
void main (uint3 group : SV_GroupID, uint me : SV_GroupIndex)
{
#ifdef TALK
    const Singer q = who[group.x + talkers];
#else
    const Singer q = who[group.x];
#endif
    const uint base = q.slot * 3 * ROOM, lanes = WaveGetLaneCount(), cells = q.cells;
    float skin[PAGES]; uint2 c0[PAGES], c1[PAGES], c2[PAGES]; uint3 near[PAGES]; { [unroll] for (uint r = 0; r < PAGES; ++r) { const uint i = r * THREADS + me; const bool on = i < cells && ! q.fresh; air[i] = on ? state[base + i] : 0; air[ROOM + i] = on ? state[base + ROOM + i] : 0; skin[r] = on ? state[base + 2 * ROOM + i] : 0; near[r] = i < cells ? links.Load3 (q.links + i * 12) : 0; c0[r] = c1[r] = c2[r] = 0; } }
    float phase = 0, flow = 0, cycle = 1, n1 = 0, n2 = 0, meet = 0, wide = 1, turns = 0; uint luck = q.seed; if (me < 32 && ! q.fresh) { const uint f = q.slot * HELD; phase = folds[f]; flow = folds[f + 1]; cycle = folds[f + 2]; n1 = folds[f + 3]; n2 = folds[f + 4]; wide = 1 + folds[f + 5]; turns = folds[f + 6]; }
    if (q.fresh) { phase = rnd (q.seed); cycle = 1; }
    const float along = (me + 0.5) / 32, late = q.zip * (along - 0.5), bow = sin (along * kAny * 0.5) * q.swing, rest = q.behind * (1 - along);
#ifdef TALK
    uint2 c3[PAGES]; float2 port[PAGES]; { [unroll] for (uint r = 0; r < PAGES; ++r) { const uint i = r * THREADS + me; c3[r] = 0; port[r] = me < 32 && i < cells ? float2 (asfloat (links.Load (q.nose + i * 4)), 0) : 0; } }
    const uint keep = q.slot * HELD; const float unit = dense * speed, cm2 = 100 / (5.617 * 5.617); float Ug = 0, drop = 0, wasS = 0, Ul = 0, wasQ = 0, lipsBack = 0, wasL = 0, jetLow = 0, lipLow = 0, wasX = 0, hiss = 0, sighLow = 0, S1 = 0, L1 = 0; float2 t0 = 0, t1 = 0, t2 = 0, t3 = 0; float sigh1 = 0, sigh2 = 0, puff1 = 0; const float soft4 = 1 - exp (-6.2831853 * 4000 * dt);
    const bool green = q.fresh || q.opener; if (! green) { Ug = folds[keep + 8]; drop = folds[keep + 9]; wasS = folds[keep + 10]; Ul = folds[keep + 11]; wasQ = folds[keep + 12]; lipsBack = folds[keep + 13]; wasL = folds[keep + 14]; jetLow = folds[keep + 15]; lipLow = folds[keep + 16]; wasX = folds[keep + 17]; hiss = folds[keep + 18]; sighLow = folds[keep + 19]; t0 = float2 (folds[keep + 20], folds[keep + 21]); t1 = float2 (folds[keep + 22], folds[keep + 23]); t2 = float2 (folds[keep + 24], folds[keep + 25]); t3 = float2 (folds[keep + 26], folds[keep + 27]); sigh1 = folds[keep + 28]; sigh2 = folds[keep + 29]; puff1 = folds[keep + 30]; }
    // Two things a vowel can do without, but behind a closed mouth the push would leak away: the skin springs back, and what is lost along the walls is lost
    // from what moves, not from pressure that stands still
    float sunk[PAGES], still[PAGES]; const uint base2 = q.sunk; const float taut = dt * 3.0e6 / 15; { [unroll] for (uint r = 0; r < PAGES; ++r) { const uint i = r * THREADS + me; sunk[r] = green ? 0 : state[base2 + i]; still[r] = green ? air[i] : state[base2 + ROOM + i]; } } const float settle = 1 - exp (-6.2831853 * 30 * dt);
    if (me < 32) { nose[me] = green ? 0 : folds[keep + 32 + me]; nose[32 + me] = green ? 0 : folds[keep + 64 + me]; }
    const float gl = tan (3.14159265 * q.low * dt), gh = tan (3.14159265 * q.high * dt); const uint luck2 = q.seed * 747796405u + 2891336453u;
    // the piece of the nose this thread looks after: how large it is, and how wide to the pieces before and after it
    const float nk = me, nV = me < TUBE ? noseArea (nk + 0.5) * cm2 : me == TUBE ? 14000 / (5.617 * 5.617 * 5.617) : 6000 / (5.617 * 5.617 * 5.617), nA = me > 0 && me < TUBE ? noseArea (nk) * cm2 : 0, nB = me < TUBE - 1 ? noseArea (nk + 1) * cm2 : 0, nEnd = me == TUBE - 1 ? noseArea (TUBE) * cm2 : 0; const uint side = me == TUBE ? 9 : me == TUBE + 1 ? 4 : me == 9 ? TUBE : me == 4 ? TUBE + 1 : me; const float nS = me == TUBE || me == 9 ? 0.12 * cm2 * 5.617 / 5 : me == TUBE + 1 || me == 4 ? 0.10 * cm2 * 5.617 / 5 : 0;
#endif
    GroupMemoryBarrierWithGroupSync();
    for (uint s = 0; s < steps; ++s)
    {
        const uint now = (s & 1) * ROOM, next = ROOM - now, turn = (s & 1) * 32; const float f = (s + 0.5) / steps, lam = lerp (q.lam0, q.lam1, f), cell = speed * dt / lam;
        if (s % 6 == 0)
        {
            // where the mouth is by now: along a curve through three mouths, because a corner in a movement can be heard
            const float g = (s + 3.0) / steps; const float3 w = float3 (0.5 * (1 - g) * (1 - g), 0.5 + g * (1 - g), 0.5 * g * g); const float carry = lerp (q.carry0, q.carry1, f); float m = 0;
#ifdef TALK
            S1 = L1 = 0;
#endif
            [unroll] for (uint r = 0; r < PAGES; ++r)
            {
                const uint i = r * THREADS + me; if (i >= cells) continue; float4 a = 0, b = 0; float2 c = 0;
                [unroll] for (uint k = 0; k < 3; ++k) { const uint at = ((q.slot * 3 + (q.newest + 1 + k) % 3) * ROOM + i) * 20; const uint4 x = mouths.Load4 (at); const uint y = mouths.Load (at + 16); a += w[k] * unpack (x.xy); b += w[k] * unpack (x.zw); c += w[k] * float2 (f16tof32 (y), f16tof32 (y >> 16)); }
                const float ways = a.x + a.y + a.z + a.w + b.x + b.y + b.w, V = max (max (b.z, (ways - b.w * 0.5) / 6), 0.02), v = lam / V;           // b.z how full, b.w lips; c.x skin, c.y folds
                const float shut = saturate (1 - ways * 20);                                  // air caught in a corner that has closed must not wait there with its pressure until it opens again
#ifdef TALK
                const float caught = ways <= 0;                                               // any other corner still has a door, and one that is held at no pressure would be a hole in the throat
#else
                const float caught = shut;
#endif
                c0[r] = pack (a * v * lam); c1[r] = pack (float4 (b.xy * v * lam, v * (b.w + soak * q.soak * c.x) + rub * q.rub + 0.2 * shut, v * b.w * carry + 0.01 * caught)); c2[r] = pack (float4 (v * c.x, b.w, c.y * v, c.y)); m += c.y * c.y * v;
#ifdef TALK
                float G = 0, J = 0; if (q.gated)
                {
                    const uint g1 = links.Load (q.gates + i * 4); const float d[6] = { a.x, a.y, a.z, a.w, b.x, b.y }; float3 over = 0; [unroll] for (uint e = 0; e < 6; ++e) over += d[e] * float3 (g1 >> e & 1, g1 >> (e + 8) & 1, g1 >> (e + 16) & 1);
                    G = (g1 & 64) ? -over.x : over.x; J = q.jet1 * ((g1 >> 14 & 1) ? -over.y : over.y) + q.jet2 * ((g1 >> 22 & 1) ? -over.z : over.z);
                }
                c3[r] = pack (float4 (G * v * lam, G, J * v * lam, v * b.w)); port[r].y = port[r].x * v * lam; S1 += 0.5 * abs (G); L1 += b.w;
#endif
            }
            if (me < 32) meet = WaveActiveSum (m) * dense * speed / (cell * cell);
#ifdef TALK
            S1 = WaveActiveSum (S1); L1 = WaveActiveSum (L1);
#endif
        }
        float blow = 0;
#ifdef TALK
        const uint noseNow = (s & 1) * 32, noseNext = 32 - noseNow; float fromNose = 0, away = 0; const float sigh = lerp (q.sigh0, q.sigh1, f);
        if (me < 32)
        {
            float P0 = 0; [unroll] for (uint r = 0; r < PAGES; ++r) if (r * THREADS + me < cells) P0 += port[r].x * air[now + r * THREADS + me]; P0 = WaveActiveSum (P0); const float n0 = nose[noseNow], open1 = lerp (q.velum0, q.velum1, f) * cm2 * 0.5617; fromNose = open1 * (n0 - P0);
            const float p = nose[noseNow + me], v = lam / nV, plug = lam * sqrt (6.2831853 / (noseArea (TUBE) * cm2)); float pull = nA * (nose[noseNow + max (me, 1u) - 1] - p) + nB * (nose[noseNow + min (me + 1, 31u)] - p) + nS * (nose[noseNow + side] - p); if (me == 0) pull -= fromNose;
            const float rubs = 144 * dt, w1 = me < TUBE + 2 ? (2 * p - nose[noseNext + me] * (1 - rubs) + v * lam * pull + v * nEnd * (1 - plug) * p) / (1 + rubs + v * nEnd) : 0; nose[noseNext + me] = w1; away = WaveActiveSum (nEnd * (w1 - p + plug * p));
        }
#endif
        if (me < 32)
        {
            float above = 0; [unroll] for (uint r = 0; r < PAGES; ++r) if (r * THREADS + me < cells) above += f16tof32 (c2[r].y >> 16) * air[now + r * THREADS + me];
            above = WaveActiveSum (above); const float g = saturate ((f - q.start) / (1 - q.start)), much = lerp (q.much0, q.much1, g) * wide, open = lerp (q.open0, q.open1, f) + rest, r0 = sin (kAny * phase), turned = kAny * phase - q.skew * r0 * r0 - late, a1 = sin (turned), a2 = sin (turned - q.lag);          // they close along their length one bit after the other, like a zipper, and faster than they open
            const float gap = WaveActiveSum (max (0, min (open + bow * much * a1, open + bow * much * a2))) * 2 * q.length / 32, A = max (gap, 2e-8);
            // noise where the air squeezes through, once it goes fast enough
#ifdef TALK
            const float fast = abs (flow) / max (gap, 1e-6), wideD = 2 * max (gap, 1e-6) / q.length; sighLow += (bell (hash (luck2 + 0x5bd1e995u + s)) - sighLow) * (1 - exp (-6.2831853 * dt * clamp (q.dark * fast / wideD, 100, 8000))); const float sighs0 = 0.88 * sigh * 0.5 * dense * fast * fast * sqrt (0.5 / dt * wideD / max (fast, 1)) * sighLow; sigh1 += (sighs0 - sigh1) * soft4; sigh2 += (sigh1 - sigh2) * soft4; const float sighs = sigh2, calm = saturate (1 - sigh);          // folds that stand open: a wide jet, so a dark noise
#else
            const float sighs = 0, calm = 1;
#endif
            const float re = 2 * abs (flow) / (q.length * 1.6e-5), storm = max (0, re * re - 1500.0 * 1500.0); luck = luck * 1664525u + 1013904223u; const uint h = hash (luck + s); n1 += (((h & 65535) + (h >> 16)) * (2.449 / 65536) - 2.449 - n1) * sp1; n2 += (n1 - n2) * sp2;
            const float heavy = dense * q.thick / (A * dt), k = 0.55 * dense / (A * A), r1 = 12 * 1.8e-5 * q.length * q.length * q.thick / (A * A * A) + heavy + meet, rhs = lerp (q.push0, q.push1, g) + calm * q.rough * storm * (n1 - n2) + sighs - above + (heavy + meet) * flow;
            float u = 2 * rhs / (r1 + sqrt (r1 * r1 + 4 * k * abs (rhs))); if (gap < 2e-8) u *= 0.5;
            blow = (u - flow) * dense * speed / (cell * cell); flow = u;
            phase += lerp (q.hz0, q.hz1, f) * cycle; if (phase >= 1) { phase -= 1; turns += 1; const uint t = q.dice * 2654435761u + (uint) turns * 7919, j = hash (t ^ 0x9e3779b9u), j2 = hash (t ^ 0x51ed270bu); cycle = 1 + q.jitter * (((j & 65535) + (j >> 16)) * (2.449 / 65536) - 2.449); wide = 1 + q.shimmer * (((j2 & 65535) + (j2 >> 16)) * (2.449 / 65536) - 2.449); }
        }
#ifdef TALK
        float force = 0;
#endif
        float out1 = 0; const float carryNow = lerp (q.carry0, q.carry1, f);
        [unroll] for (uint r = 0; r < PAGES; ++r)
        {
            const uint i = r * THREADS + me; if (i >= cells) continue;
            const float p = air[now + i]; const float4 a = unpack (c0[r]), b = unpack (c1[r]), c = unpack (c2[r]); const uint3 n = near[r];
            const float pull = a.x * (air[now + (n.x & 65535)] - p) + a.y * (air[now + (n.x >> 16)] - p) + a.z * (air[now + (n.y & 65535)] - p) + a.w * (air[now + (n.y >> 16)] - p) + b.x * (air[now + (n.z & 65535)] - p) + b.y * (air[now + (n.z >> 16)] - p);
        #ifdef TALK
            const float jolt = q.give * (give * p - taut * sunk[r]) - q.slow * (slow * skin[r]); skin[r] += jolt; sunk[r] += dt * skin[r];
#else
            const float jolt = q.give * (give * p) - q.slow * (slow * skin[r]); skin[r] += jolt;
#endif
#ifdef TALK
            const float4 d = unpack (c3[r]); const float moves = settle * (p - still[r]); still[r] += moves; const float more = (b.z - d.w) * moves + d.x * drop + d.z * hiss + d.w * lipsBack + port[r].y * fromNose;
            const float v = (2 * p - air[next + i] + pull + (b.z - b.w) * p + c.z * blow - c.x * jolt + more) / (1 + b.z); air[next + i] = v; out1 += c.y * (v - p + carryNow * p - lipsBack); force += d.y * p;
#else
            const float v = (2 * p - air[next + i] + pull + (b.z - b.w) * p + c.z * blow - c.x * jolt) / (1 + b.z); air[next + i] = v; out1 += c.y * (v - p + carryNow * p);
#endif
        }
#ifdef TALK
        const float4 mine = float4 (WaveActiveSum (out1), WaveActiveSum (force), S1, L1); if (WaveIsFirstLane()) sums[turn + me / lanes] = mine; if (me == 0) stream[s & 1] = flow;
        GroupMemoryBarrierWithGroupSync();
        const uint lane = me % lanes; const float4 all4 = WaveActiveSum (lane < THREADS / lanes ? sums[turn + lane] : 0); const float L = all4.w, S = all4.z;
        if (me == 0) heard[q.slot * room + s] = (all4.x + away) * cell * cell / (12.5663706 * speed * dt);
        // out between the lips: it loses its push there as well, and what still flows when they close has to go somewhere
        const float die1 = bell (hash (luck2 + s)), die2 = bell (hash (luck2 + 0x9e3779b9u + s));
        if (L > 1e-3)
        {
            const float dL = (L - wasL) * 0.2; wasL += dL; Ul += all4.x + 6.2831853 * 15 * dt * (stream[s & 1] * unit / (cell * cell) - Ul) * (q.velum1 <= 0); const float u0 = Ul / max (wasL, 1e-3), went = all4.x / L + lipsBack, k1 = 0.5 / (dense * speed * speed), a1 = k1 * (1 + carryNow), R = u0 + went + wasQ, u1 = 2 * R / (1 + sqrt (1 + 4 * a1 * abs (R)));
            puff1 += (q.puff * rush (min (abs (u0) / unit, 1.3 * sqrt (lerp (q.push0, q.push1, f))), L * cell * cell, die1, lipLow) - puff1) * soft4; const float x = puff1, q1 = clamp (k1 * u1 * abs (u1), -3000, 3000); lipsBack = (q1 - wasQ) + carryNow * q1 - ((x - wasX) + carryNow * x) - dL / max (wasL, 1e-3) * u0; wasQ = q1; wasX = x;
        }
        else { Ul = 0; wasQ = 0; wasX = 0; lipsBack = 0; wasL = L; lipLow *= 0.99; }
        // through the narrow place
        if (q.gated && S > 1e-3)
        {
            Ug += lam * (all4.y - S * drop) + 6.2831853 * 15 * dt * (stream[s & 1] * unit / (cell * cell) - Ug); if (wasS <= 0) wasS = S; const float dS = (S - wasS) * 0.2; wasS += dS; const float g1 = Ug / max (wasS, 1e-3), A = max (wasS * q.tight, 0.01), B = q.beyond / (5.617 * 5.617), wideness = 1 - min (0.95, A / max (A, B)), k1 = 0.5 * wideness * wideness / (dense * speed * speed * A * A), R = Ug + lam * all4.y + dS * g1, u1 = 2 * R / (1 + sqrt (1 + 4 * lam * S * k1 * abs (R)));
            drop = clamp (k1 * u1 * abs (u1), -30000, 30000) - dS * g1 / (lam * max (S, 1e-3)); if (q.gated > 1) drop *= q.gated == 2 ? 1 - f : f; float x = rush (min (abs (Ug) / (unit * A), 1.3 * sqrt (lerp (q.push0, q.push1, f))), A * cell * cell, die2, jetLow);          // no faster than the lungs can push: a hiss must not feed itself
            if (q.low > 0) { const float r1 = 1 / 0.5412, h1 = 1 / (1 + gl * (gl + r1)), v1 = h1 * (t0.x + gl * (x - t0.y)), v2 = t0.y + gl * v1; t0 = 2 * float2 (v1, v2) - t0; x = x - r1 * v1 - v2; const float r2 = 1 / 1.3066, h2 = 1 / (1 + gl * (gl + r2)), w3 = h2 * (t1.x + gl * (x - t1.y)), w4 = t1.y + gl * w3; t1 = 2 * float2 (w3, w4) - t1; x = x - r2 * w3 - w4; }
            if (q.high > 0) { const float r1 = 1 / 0.5412, h1 = 1 / (1 + gh * (gh + r1)), v1 = h1 * (t2.x + gh * (x - t2.y)), v2 = t2.y + gh * v1; t2 = 2 * float2 (v1, v2) - t2; const float r2 = 1 / 1.3066, h2 = 1 / (1 + gh * (gh + r2)), w3 = h2 * (t3.x + gh * (v2 - t3.y)), w4 = t3.y + gh * w3; t3 = 2 * float2 (w3, w4) - t3; x = w4; }
            hiss = x * lerp (q.hiss0, q.hiss1, f);
        }
        else { Ug = stream[s & 1] * unit / (cell * cell); if (S > 0 || ! q.gated) wasS = q.gated ? S : 0; if (q.gated) Ug = 0; drop = 0; hiss = 0; }
#else
        const float w1 = WaveActiveSum (out1); if (WaveIsFirstLane()) part[turn + me / lanes] = w1;
        GroupMemoryBarrierWithGroupSync();
        if (me < 32) { const float all = WaveActiveSum (me < THREADS / lanes ? part[turn + me] : 0); if (me == 0) heard[q.slot * room + s] = all * cell * cell / (12.5663706 * speed * dt); }
#endif
    }
    GroupMemoryBarrierWithGroupSync();
    { [unroll] for (uint r = 0; r < PAGES; ++r) { const uint i = r * THREADS + me; if (i < cells) { state[base + i] = air[i]; state[base + ROOM + i] = air[ROOM + i]; state[base + 2 * ROOM + i] = skin[r]; } } }
#ifdef TALK
    { [unroll] for (uint r = 0; r < PAGES; ++r) { state[base2 + r * THREADS + me] = sunk[r]; state[base2 + ROOM + r * THREADS + me] = still[r]; } }
    if (me < 32) { folds[keep + 32 + me] = nose[me]; folds[keep + 64 + me] = nose[32 + me]; }
    if (me == 0) { folds[keep + 8] = Ug; folds[keep + 9] = drop; folds[keep + 10] = wasS; folds[keep + 11] = Ul; folds[keep + 12] = wasQ; folds[keep + 13] = lipsBack; folds[keep + 14] = wasL; folds[keep + 15] = jetLow; folds[keep + 16] = lipLow; folds[keep + 17] = wasX; folds[keep + 18] = hiss; folds[keep + 19] = sighLow; folds[keep + 20] = t0.x; folds[keep + 21] = t0.y; folds[keep + 22] = t1.x; folds[keep + 23] = t1.y; folds[keep + 24] = t2.x; folds[keep + 25] = t2.y; folds[keep + 26] = t3.x; folds[keep + 27] = t3.y; folds[keep + 28] = sigh1; folds[keep + 29] = sigh2; folds[keep + 30] = puff1; }
#endif
    if (me == 0) { const uint f = q.slot * HELD; folds[f] = phase; folds[f + 1] = flow; folds[f + 2] = cycle; folds[f + 3] = n1; folds[f + 4] = n2; folds[f + 5] = wide - 1; folds[f + 6] = turns; }
}
