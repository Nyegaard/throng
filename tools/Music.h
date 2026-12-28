#pragma once
// Something to feed the plugins: a plain drum loop, a plucked line, and notes for the synth. All made here, no samples.
#include "Wav.h"
#include <algorithm>
#include <functional>

namespace tool
{
struct Rng { uint32_t s = 1; float operator()() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (float) (s >> 8) / 8388608.f - 1.f; } };

inline void add (Sound& o, double at, double secs, double pan, const std::function<float (double)>& f)
{
    const size_t a = (size_t) (at * o.sr), n = (size_t) (secs * o.sr);
    const float gl = (float) std::sqrt (0.5 - pan * 0.5), gr = (float) std::sqrt (0.5 + pan * 0.5);
    for (size_t i = 0; i < n && a + i < o.size(); ++i) { const float v = f ((double) i / o.sr) * (float) std::min (1.0, (double) (n - i) / 200.0); o.l[a + i] += v * gl; o.r[a + i] += v * gr; }
}
inline void kick (Sound& o, double t, float v) { double ph = 0; add (o, t, 0.4, 0, [=] (double x) mutable { ph += (48 + 170 * std::exp (-x * 38)) / 48000; return v * (float) (std::sin (6.28318 * ph) * std::exp (-x * 9) + 0.25 * std::exp (-x * 500)); }); }
inline void snare (Sound& o, double t, float v) { Rng r { 77 }; float lp = 0; add (o, t, 0.3, 0.05, [=] (double x) mutable { const float n = r(); lp += (n - lp) * 0.55f; return v * (float) (0.55 * (n - lp * 0.4f) * std::exp (-x * 20) + 0.6 * std::sin (6.28318 * 186 * x) * std::exp (-x * 26)); }); }
inline void hat (Sound& o, double t, float v, double len) { Rng r { (uint32_t) (t * 1000) + 5 }; float a = 0, b = 0; add (o, t, len * 5, 0.25, [=] (double x) mutable { const float n = r(); const float h = n - 2 * a + b; b = a; a = n; return v * 0.22f * h * (float) std::exp (-x / len); }); }

inline Sound drums (double secs, double bpm = 112)
{
    Sound o; o.resize ((size_t) (secs * 48000));
    const double s = 15.0 / bpm;
    for (int i = 0; i * s < secs - 0.1; ++i)
    {
        const int k = i % 16;
        if (k == 0 || k == 7 || k == 10) kick (o, i * s, k ? 0.6f : 0.75f);
        if (k == 4 || k == 12) snare (o, i * s, 0.6f);
        if (k == 15 && i % 32 == 31) snare (o, i * s, 0.25f);
        hat (o, i * s, k % 4 == 2 ? 0.8f : k % 2 ? 0.25f : 0.45f, k % 4 == 2 ? 0.05 : 0.018);
    }
    return o;
}

inline void pluck (Sound& o, double t, double note, float v, double pan)
{
    const double f = 440 * std::exp2 ((note - 69) / 12);
    add (o, t, 1.4, pan, [=] (double x) { double s = 0; for (int h = 1; h < 9; ++h) s += std::sin (6.28318 * f * h * (1 + 0.0004 * h * h) * x) * std::exp (-x * (2.5 + h * 1.9)) / h; return v * (float) (s * std::min (1.0, x * 900)); });
}
inline Sound plucks (double secs, double stop = 1e9)
{
    Sound o; o.resize ((size_t) (secs * 48000));
    const int line[] = { 57, 64, 69, 72, 71, 64, 60, 64, 53, 60, 65, 69, 67, 60, 57, 60 };
    for (int i = 0; i * 0.3 < std::min (secs - 0.1, stop); ++i) pluck (o, i * 0.3, line[i % 16], 0.3f, 0.5 * std::sin (i * 1.7));
    return o;
}
} // namespace tool
