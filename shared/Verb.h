#pragma once
// A small, ordinary reverb on the processor, for the instruments: eight delays that feed each other and drift a little,
// the high notes dying first.
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace tf
{
class Verb
{
public:
    void prepare (double rate)
    {
        sr = rate; static const double ms[8] = { 41.3, 53.9, 61.7, 73.1, 83.3, 97.7, 109.1, 127.3 }, soak[4] = { 4.7, 7.9, 12.1, 17.3 };
        for (size_t k = 0; k < 8; ++k) { len[k] = (float) (ms[k] * 0.001 * sr); lines[k].assign ((size_t) (len[k] + 0.004 * sr) + 8, 0.f); at[k] = 0; low[k] = 0; }
        for (size_t k = 0; k < 4; ++k) for (size_t c = 0; c < 2; ++c) { pass[c][k].assign ((size_t) (soak[k] * (c ? 1.07 : 1.0) * 0.001 * sr), 0.f); spot[c][k] = 0; }
        for (auto& l : pre) l.assign ((size_t) (0.018 * sr), 0.f); preAt = 0;
        amount = 0; quiet = 1 << 30; cutL = cutR = longest = 0; clean = true;
    }
    // adds the echo of l and r to them. amount 0 to 1, seconds: how long it rings, bright: 0 to 1
    void run (float* l, float* r, int n, float want, float seconds, float bright)
    {
        if (want <= 0 && amount < 1e-4f) { forget(); amount = 0; return; }
        float loud = 0; for (int i = 0; i < n; ++i) loud = std::max ({ loud, std::abs (l[i]), std::abs (r[i]) });
        quiet = loud > 1e-6f ? 0 : quiet < (1 << 29) ? quiet + n : quiet; longest = quiet == 0 ? seconds : std::max (longest, seconds);
        if (quiet > (int) (sr * (1.0 + 1.6 * longest))) { forget(); amount = want; return; }          // it has died away: nothing to do
        std::array<float, 8> to; for (size_t k = 0; k < 8; ++k) to[k] = (float) std::pow (10.0, -3.0 * len[k] / sr / std::max (0.1f, seconds));
        if (clean) back = to; clean = false;
        const float damp = 1.f - (float) std::exp (-6.2831853 * (1400.0 + 9000.0 * bright * bright) / sr), hp = (float) std::exp (-6.2831853 * 130.0 / sr);
        for (int i = 0; i < n; ++i)
        {
            amount += (want - amount) * 0.0008f; for (size_t k = 0; k < 8; ++k) back[k] += (to[k] - back[k]) * 0.0008f;         // a longer hall must not begin with a click
            float x[2] = { l[i], r[i] };
            for (size_t c = 0; c < 2; ++c) std::swap (x[c], pre[c][preAt]);
            preAt = (preAt + 1) % pre[0].size();
            { const float a = x[0], b = x[1]; cutL += (a - cutL) * (1 - hp); cutR += (b - cutR) * (1 - hp); x[0] = a - cutL; x[1] = b - cutR; }     // no rumble in the hall
            for (size_t c = 0; c < 2; ++c) for (size_t k = 0; k < 4; ++k) { auto& p = pass[c][k]; auto& s = spot[c][k]; const float d = p[s], v = x[c] - 0.62f * d; p[s] = v; x[c] = d + 0.62f * v; s = (s + 1) % p.size(); }
            float o[8], sum = 0;
            for (size_t k = 0; k < 8; ++k)
            {
                turn[k] += (0.11f + 0.037f * (float) k) * 6.2831853f / (float) sr; if (turn[k] > 6.2831853f) turn[k] -= 6.2831853f;
                const auto size = lines[k].size(); float p = (float) at[k] - len[k] - 0.0012f * (float) sr * (1 + std::sin (turn[k])); if (p < 0) p += (float) size;
                const auto a = (size_t) p; const float f = p - (float) a; const float v = lines[k][a % size] * (1 - f) + lines[k][(a + 1) % size] * f;
                low[k] += (v - low[k]) * damp; o[k] = low[k] * back[k]; sum += o[k];
            }
            sum *= 0.25f;
            for (size_t k = 0; k < 8; ++k) { lines[k][at[k]] = o[k] - sum + x[k & 1] * 0.36f + 1e-18f; at[k] = (at[k] + 1) % lines[k].size(); }
            l[i] += amount * (o[0] - o[2] + o[4] - o[6] + 0.3f * o[1]); r[i] += amount * (o[1] - o[3] + o[5] - o[7] + 0.3f * o[0]);
        }
    }
private:
    void forget()                                 // whoever stops leaves nothing behind that could be heard when it goes on
    {
        if (clean) return;
        for (auto& l : lines) std::fill (l.begin(), l.end(), 0.f);
        for (auto& c : pass) for (auto& p : c) std::fill (p.begin(), p.end(), 0.f);
        for (auto& p : pre) std::fill (p.begin(), p.end(), 0.f);
        low.fill (0.f); cutL = cutR = 0; clean = true;
    }
    double sr = 48000;
    std::array<std::vector<float>, 8> lines; std::array<float, 8> len {}, low {}, turn {}; std::array<size_t, 8> at {};
    std::array<std::array<std::vector<float>, 4>, 2> pass; std::array<std::array<size_t, 4>, 2> spot {};
    std::array<std::vector<float>, 2> pre; size_t preAt = 0;
    std::array<float, 8> back {}; float amount = 0, cutL = 0, cutR = 0, longest = 0; int quiet = 1 << 30; bool clean = true;      // longest: the longest ring asked for since the last sound
};
} // namespace tf
