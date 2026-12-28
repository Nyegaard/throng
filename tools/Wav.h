#pragma once
// Small helpers for the offline checks: WAV files in and out, and a plain FFT
#include <cmath>
#include <complex>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace tool
{
struct Sound { std::vector<float> l, r; double sr = 48000; size_t size() const { return l.size(); } void resize (size_t n) { l.assign (n, 0.f); r.assign (n, 0.f); } };

inline bool save (const std::string& path, const Sound& s)
{
    FILE* f = fopen (path.c_str(), "wb"); if (! f) return false;
    const uint32_t n = (uint32_t) s.size(), bytes = n * 6, sr = (uint32_t) s.sr, rate = sr * 6, sixteen = 16, riff = 36 + bytes;
    const uint16_t fmt = 1, ch = 2, align = 6, bits = 24;
    fwrite ("RIFF", 1, 4, f); fwrite (&riff, 4, 1, f); fwrite ("WAVEfmt ", 1, 8, f); fwrite (&sixteen, 4, 1, f); fwrite (&fmt, 2, 1, f); fwrite (&ch, 2, 1, f);
    fwrite (&sr, 4, 1, f); fwrite (&rate, 4, 1, f); fwrite (&align, 2, 1, f); fwrite (&bits, 2, 1, f); fwrite ("data", 1, 4, f); fwrite (&bytes, 4, 1, f);
    std::vector<uint8_t> out; out.reserve (bytes);
    for (uint32_t i = 0; i < n; ++i) for (float v : { s.l[i], s.r[i] }) { const int x = (int) std::lround (std::fmax (-1.f, std::fmin (1.f, v)) * 8388607.f); out.push_back ((uint8_t) x); out.push_back ((uint8_t) (x >> 8)); out.push_back ((uint8_t) (x >> 16)); }
    fwrite (out.data(), 1, out.size(), f); fclose (f);
    return true;
}

inline void fft (std::vector<std::complex<double>>& a)
{
    const size_t n = a.size();
    for (size_t i = 1, j = 0; i < n; ++i) { size_t b = n >> 1; for (; j & b; b >>= 1) j ^= b; j ^= b; if (i < j) std::swap (a[i], a[j]); }
    for (size_t len = 2; len <= n; len <<= 1)
    {
        const auto w = std::polar (1.0, -2 * 3.14159265358979 / (double) len);
        for (size_t i = 0; i < n; i += len) { std::complex<double> q = 1; for (size_t k = 0; k < len / 2; ++k) { const auto u = a[i + k], v = a[i + k + len / 2] * q; a[i + k] = u + v; a[i + k + len / 2] = u - v; q *= w; } }
    }
}

// energy between two frequencies, from a stretch of sound
inline std::vector<double> power (const float* x, size_t n)
{
    size_t m = 1; while (m < n) m <<= 1;
    std::vector<std::complex<double>> a (m); for (size_t i = 0; i < n; ++i) a[i] = x[i];
    fft (a); std::vector<double> p (m / 2); for (size_t i = 0; i < m / 2; ++i) p[i] = std::norm (a[i]) / (double) m; return p;
}
inline double band (const std::vector<double>& p, double sr, double lo, double hi) { double s = 0; const double hz = sr / 2 / (double) p.size(); for (size_t i = (size_t) (lo / hz); i < p.size() && (double) i * hz < hi; ++i) s += p[i]; return s; }
inline double db (double e) { return 10 * std::log10 (std::fmax (e, 1e-30)); }

// a two-pole band pass, for looking at how one band dies away
inline std::vector<float> bandpass (const std::vector<float>& x, double sr, double f, double q)
{
    const double w = 2 * 3.14159265358979 * f / sr, al = std::sin (w) / (2 * q), a0 = 1 + al; std::vector<float> y = x;
    for (int pass = 0; pass < 2; ++pass) { double x1 = 0, x2 = 0, y1 = 0, y2 = 0; for (auto& v : y) { const double o = (al * v - al * x2 + 2 * std::cos (w) * y1 - (1 - al) * y2) / a0; x2 = x1; x1 = v; y2 = y1; y1 = o; v = (float) o; } }
    return y;
}
// seconds to fall 60 dB, from the slope between two levels of the backwards-summed energy
inline double rt60 (const std::vector<float>& x, double sr, double from = -5, double to = -30)
{
    std::vector<double> e (x.size() + 1, 0.0); for (size_t i = x.size(); i-- > 0;) e[i] = e[i + 1] + (double) x[i] * x[i];
    size_t a = 0, b = 0; for (size_t i = 0; i < x.size(); ++i) { const double d = db (e[i] / e[0]); if (d > from) a = i; if (d > to) b = i; }
    return 60.0 / (from - to) * (double) (b - a) / sr;
}
} // namespace tool
