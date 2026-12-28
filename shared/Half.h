#pragma once
// Sound made at half the sample rate, brought back to the full one. Every second sample is the original; those between are
// worked out from the 32 around them. Clean up to 0.21 of the full rate (10 kHz at 48), its mirror image about 80 dB down.
#include <array>
#include <cmath>
#include <cstring>
#include <vector>

namespace tf
{
class HalfUp
{
public:
    static constexpr int kReach = 16, kDelay = 2 * kReach;       // samples of the full rate
    static constexpr float kTop = 0.208f;                         // cycles per full-rate sample that still come through whole

    void prepare (int halves) { n = halves; line.assign ((size_t) (n + 2 * kReach), 0.f); coeffs(); }
    void clear() { std::fill (line.begin(), line.end(), 0.f); }
    // `half` holds n samples, `out` gets 2 n, kDelay late
    void run (const float* half, int stride, float* out)
    {
        std::memmove (line.data(), line.data() + n, (size_t) (2 * kReach) * 4);
        for (int i = 0; i < n; ++i) line[(size_t) (2 * kReach + i)] = half[i * stride];
        const auto& c = table();
        for (int i = 0; i < n; ++i)
        {
            const float* x = line.data() + i + 1;                 // x[0 .. 2 reach - 1], the newest last
            float v = 0; for (int k = 0; k < 2 * kReach; ++k) v += c[(size_t) k] * x[k];
            out[2 * i] = x[kReach - 1]; out[2 * i + 1] = v;
        }
    }

private:
    static std::array<float, 2 * kReach>& table() { static std::array<float, 2 * kReach> t {}; return t; }
    static void coeffs()
    {
        auto bessel = [] (double x) { double s = 1, t = 1; for (int k = 1; k < 40; ++k) { t *= x * x / (4.0 * k * k); s += t; } return s; };
        const double beta = 7.6; double sum = 0; std::array<double, 2 * kReach> d {};
        for (int k = 0; k < 2 * kReach; ++k) { const double x = k - kReach + 0.5, u = x / kReach; d[(size_t) k] = std::sin (3.141592653589793 * x) / (3.141592653589793 * x) * bessel (beta * std::sqrt (std::max (0.0, 1 - u * u))) / bessel (beta); sum += d[(size_t) k]; }
        for (int k = 0; k < 2 * kReach; ++k) table()[(size_t) k] = (float) (d[(size_t) k] / sum);
    }
    std::vector<float> line; int n = 0;
};

// the other path, made exactly as late
class Late
{
public:
    void prepare (int block, int by) { n = block; d = by; line.assign ((size_t) (n + d), 0.f); }
    void clear() { std::fill (line.begin(), line.end(), 0.f); }
    void add (const float* in, int stride, float* out)
    {
        std::memmove (line.data(), line.data() + n, (size_t) d * 4);
        for (int i = 0; i < n; ++i) line[(size_t) (d + i)] = in[i * stride];
        for (int i = 0; i < n; ++i) out[i] += line[(size_t) i];
    }
private:
    std::vector<float> line; int n = 0, d = 0;
};
} // namespace tf
