#pragma once
// A mouth and throat full of air, on a grid, that can change its shape while sound goes through it.
//
//  Shapes   scanned mouths of one person, as distance fields. Mixing two gives a mouth in between
//  Walls    what the grid needs to know about one such mouth: how full every cell is, how open every door between two cells, where the lips are
//  Air      the air itself: pressure in every cell, movement through every door, 192,000 times a second. Its skin gives way a little, as skin does
//
// With `speech` on it can also do what consonants need: lips that close, a nose, air that loses its push in a narrow place, and the hiss it makes there
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <map>
#include <memory>
#include <queue>
#include <string>
#include <vector>
#include <immintrin.h>

namespace tf
{
constexpr double kRate = 192000, kSpeed = 350, kDense = 1.14, kPi = 3.14159265358979;          // warm, damp air

struct Spot { float x, y, z; };
using Mix = std::map<char, float>;              // how much of each vowel

struct Shapes
{
    int nx = 0, ny = 0, nz = 0; float lo[3] {}, step = 1;
    struct One { std::vector<float> deep, lips; Spot folds, mouth; };
    std::map<char, One> all; 
    struct Held { double tight, jet[4], low = 0, high = 0, sung = 1; }; std::map<char, Held> held;   // consonants. tight: how much narrower the narrowest place is for a jet than the grid thinks; jet: how loud it is 4, 8, 12 and 16 mm further on; low, high: what is left of its noise when a person says it, Hz; sung: how much louder it is then than in the printed mouth
    bool load (const std::string& path)
    {
        std::ifstream f (path, std::ios::binary); int head[4]; if (! f.read ((char*) head, 16)) return false; f.read ((char*) lo, 12); f.read ((char*) &step, 4); nx = head[0]; ny = head[1]; nz = head[2]; const size_t n = (size_t) nx * ny * nz;
        for (int k = 0; k < head[3]; ++k) { char v; f.read (&v, 1); auto& o = all[v]; f.read ((char*) &o.folds, 12); f.read ((char*) &o.mouth, 12); o.deep.resize (n); o.lips.resize (n); f.read ((char*) o.deep.data(), (std::streamsize) (n * 4)); f.read ((char*) o.lips.data(), (std::streamsize) (n * 4)); }
        return (bool) f;
    }
};

struct Walls
{
    std::vector<float> full, ax, ay, az, lip, skin, push;     // per cell: how full, how open the door to the next cell in x, y and z, area of the opening between the lips and of the skin, and how much of the folds' air arrives here
    std::vector<int> from, to;                                // per row: which cells have anything in them
    double mouth = 0, air = 0;                                // areas and volume in the grid's own measure
    // speech only: the narrowest place on the way out (its area, and the doors one goes through there), the same for surfaces a little further along the jet, and where the nose begins
    struct Door { size_t cell; int axis; float sign; }; static constexpr int kJets = 4; double narrow = 0, beyond = 0, at[3] {}, jetBy[kJets] {}; std::vector<Door> cut, jet[kJets]; std::vector<std::pair<size_t, float>> velum;
    std::vector<float> past;                                  // for the baked consonants: mm beyond the narrowest place, below 0 before it, 1e9 where there is no air
};
struct Lump { float x = 0, y = 0, z = 0, wide = 0, deep = 0, high = 0, much = 0; bool operator== (const Lump&) const = default; };          // the tongue pressed against the roof of the mouth, for sounds nobody was scanned saying: where, and half its size in x, y and z, mm
struct Pose { Mix mix; float shut = 0; Mix tongue {}; float whole = 0; Lump lump {}; bool operator== (const Pose&) const = default; };         // shut: how far the lips are closed, 0 to 1. tongue: how much of a held consonant (l, s) lies on top of the vowels. Its front is that of the scan, its back stays mostly with the vowel, unless `whole` is 1. Above 1 it presses harder than in the scan

class Air
{
public:
    // cell: mm, in the measure of the scan
    Air (const Shapes& s, double cellMm) : shapes (s), h (cellMm)
    {
        nx = (int) std::ceil (s.nx * s.step / h) + 2; nx = (nx + 7) / 8 * 8 + 8; ny = (int) std::ceil (s.ny * s.step / h) + 3; nz = (int) std::ceil (s.nz * s.step / h) + 3; n = (size_t) nx * ny * nz;
        for (auto* v : { &p, &ux, &uy, &uz, &w, &bend, &hang, &inv, &out, &soft, &gx, &gy, &gz, &kx, &ky, &kz, &lp, &lastOut }) v->assign (n, 0.f);
        rowFrom.assign ((size_t) ny * nz, 0); rowTo.assign ((size_t) ny * nz, 0);
    }
    std::shared_ptr<Walls> build (const Mix& mix) const { return build (Pose { mix, 0 }); }
    std::shared_ptr<Walls> build (const Pose& pose) const
    {
        const Mix& mix = pose.mix; Spot M { 0, 0, 0 };
        const size_t m = (size_t) shapes.nx * shapes.ny * shapes.nz; std::vector<float> deep (m, 0.f), lips (m, 0.f); Spot G { 0, 0, 0 }; float all = 0; for (auto& [v, a] : mix) all += a;
        for (auto& [v, a] : mix) { if (a == 0) continue; const auto& o = shapes.all.at (v); const float b = a / all;          /* below 0: away from that mouth */ for (size_t i = 0; i < m; ++i) { deep[i] += b * o.deep[i]; lips[i] += b * o.lips[i]; } G.x += b * o.folds.x; G.y += b * o.folds.y; G.z += b * o.folds.z; M.x += b * o.mouth.x; M.y += b * o.mouth.y; M.z += b * o.mouth.z; }
        // Halfway between two mouths the tongue can end up closing the way out ("a" to "o" did). So a mouth in between leans towards the wider one wherever the two differ. throat/between.py checks it
        for (auto p1 = mix.begin(); p1 != mix.end(); ++p1) for (auto p2 = std::next (p1); p2 != mix.end(); ++p2) { const float k = 4 * kLean * p1->second * p2->second / (all * all); if (k <= 0) continue; const auto &a = shapes.all.at (p1->first).deep, &b = shapes.all.at (p2->first).deep; for (size_t i = 0; i < m; ++i) deep[i] += k * std::abs (a[i] - b[i]); }
        const int X = shapes.nx, Y = shapes.ny, Z = shapes.nz; const float st = shapes.step;
        for (auto& [c, a] : pose.tongue)
        {
            const auto& o = shapes.all.at (c); const float from = 0.25f * M.y - shapes.lo[1], to = 0.62f * M.y - shapes.lo[1], a1 = std::min (a, 1.f), lx = a1 * (o.mouth.x - M.x), ly = a1 * (o.mouth.y - M.y), lz = a1 * (o.mouth.z - M.z);
            for (int y = 0; y < Y; ++y) { const float u = std::clamp (((y + 0.5f) * st - from) / (to - from), 0.f, 1.f), w = a * std::max (pose.whole, 0.3f + 0.7f * u * u * (3 - 2 * u)), k = 4 * kLean * w * std::max (0.f, 1 - w); for (int z = 0; z < Z; ++z) { const size_t i0 = ((size_t) z * Y + y) * X; for (size_t i = i0; i < i0 + X; ++i) { const float d = o.deep[i] - deep[i]; deep[i] += w * d + k * std::abs (d); lips[i] += std::min (w, 1.f) * (o.lips[i] - lips[i]); } } }
            M.x += lx; M.y += ly; M.z += lz; const float b = a1 * std::max (pose.whole, 0.3f); G.x += b * (o.folds.x - G.x); G.y += b * (o.folds.y - G.y); G.z += b * (o.folds.z - G.z);
        }
        if (const Lump& q = pose.lump; q.much > 0)
            for (int z = 0; z < Z; ++z) for (int y = 0; y < Y; ++y) for (int x = 0; x < X; ++x)
            {
                const float a = ((x + 0.5f) * st + shapes.lo[0] - q.x) / q.wide, b = ((y + 0.5f) * st + shapes.lo[1] - q.y) / q.deep, c = ((z + 0.5f) * st + shapes.lo[2] - q.z) / q.high, r = std::sqrt (a * a + b * b + c * c);
                auto& d = deep[((size_t) z * Y + y) * X + x]; const float in = (r - 1) * std::min ({ q.wide, q.deep, q.high }); d += q.much * (std::min (d, in) - d);
            }
        if (pose.shut > 0)                      // the lips come together: everything from a little behind them outwards gets narrower, down to nothing. They lie in a curve around the teeth
        {
            float spread = 0; for (auto& [v, a] : mix) if (a > 0) { const float d = shapes.all.at (v).mouth.y - M.y; spread += a / all * d * d; } spread = std::sqrt (spread);          // between two vowels the opening reaches from the lips of the one to those of the other: close from the inner one on
            const auto out1 = [&] (int x, int y) { const float a = ((x + 0.5f) * st + shapes.lo[0] - M.x) / 25; return (y + 0.5f) * st + shapes.lo[1] - M.y + spread + 14 * a * a; }; float most = 0;
            for (int z = 0; z < Z; ++z) for (int y = 0; y < Y; ++y) for (int x = 0; x < X; ++x) if (out1 (x, y) > -4) most = std::max (most, deep[((size_t) z * Y + y) * X + x]);
            for (int z = 0; z < Z; ++z) for (int y = 0; y < Y; ++y) for (int x = 0; x < X; ++x) if (const float k = std::clamp ((out1 (x, y) + 11) / 7, 0.f, 1.f); k > 0) deep[((size_t) z * Y + y) * X + x] -= k * k * (3 - 2 * k) * pose.shut * (most + 1.5f);
        }
        const float sealed = 1 - std::pow (pose.shut, 8.f);                     // what a closed mouth still has open here and there (up to 10 mm2 of the man's, enough to hear) is skin as well
        auto at = [&] (const std::vector<float>& f, double x, double y, double z)            // mm from the corner of the scan
        {
            const float fx = std::clamp ((float) x / st - 0.5f, 0.f, X - 1.001f), fy = std::clamp ((float) y / st - 0.5f, 0.f, Y - 1.001f), fz = std::clamp ((float) z / st - 0.5f, 0.f, Z - 1.001f); const int i = (int) fx, j = (int) fy, k = (int) fz; const float a = fx - i, b = fy - j, c = fz - k;
            const float* q = &f[((size_t) k * Y + j) * X + i]; const size_t r = (size_t) X, s = (size_t) X * Y;
            return (1 - c) * ((1 - b) * ((1 - a) * q[0] + a * q[1]) + b * ((1 - a) * q[r] + a * q[r + 1])) + c * ((1 - b) * ((1 - a) * q[s] + a * q[s + 1]) + b * ((1 - a) * q[s + r] + a * q[s + r + 1]));
        };
        auto r = std::make_shared<Walls>(); for (auto* v : { &r->full, &r->ax, &r->ay, &r->az, &r->lip, &r->skin, &r->push }) v->assign (n, 0.f); r->from.assign ((size_t) ny * nz, nx); r->to.assign ((size_t) ny * nz, 0);
        constexpr int S = 3; const double e = h / S; const auto part = [e] (float d) { return std::clamp (0.5f + d / (float) e, 0.f, 1.f); }; const float far1 = (float) (h * 1.4);
        #pragma omp parallel for schedule(dynamic, 2)
        for (int z = 1; z < nz - 1; ++z) for (int y = 1; y < ny - 1; ++y) for (int x = 1; x < nx - 1; ++x)
        {
            const double cx = (x - 0.5) * h, cy = (y - 0.5) * h, cz = (z - 0.5) * h; const float d = at (deep, cx, cy, cz); if (d < -far1) continue; const size_t i = id (x, y, z); if (d > far1) { r->full[i] = r->ax[i] = r->ay[i] = r->az[i] = 1; continue; }
            float v = 0, a = 0, b = 0, c = 0;
            for (int j = 0; j < S; ++j) for (int k = 0; k < S; ++k)
            {
                const double s = (j - 1) * e, t = (k - 1) * e; for (int o = 0; o < S; ++o) v += part (at (deep, cx + s, cy + t, cz + (o - 1) * e));
                a += part (at (deep, cx + 0.5 * h, cy + s, cz + t)); b += part (at (deep, cx + s, cy + 0.5 * h, cz + t)); c += part (at (deep, cx + s, cy + t, cz + 0.5 * h));
            }
            r->full[i] = v / 27; r->ax[i] = a / 9; r->ay[i] = b / 9; r->az[i] = c / 9;
        }
        // whatever a cell's doors don't add up to is skin, or the opening between the lips
        double all1 = 0; for (int z = 1; z < nz - 1; ++z) for (int y = 1; y < ny - 1; ++y) for (int x = 1; x < nx - 1; ++x)
        {
            const size_t i = id (x, y, z); const float a = r->ax[i - 1] - r->ax[i], b = r->ay[i - (size_t) nx] - r->ay[i], c = r->az[i - (size_t) nx * ny] - r->az[i], area = std::sqrt (a * a + b * b + c * c);
            if (r->full[i] <= 0 && r->ax[i] + r->ay[i] + r->az[i] + r->ax[i - 1] + r->ay[i - (size_t) nx] + r->az[i - (size_t) nx * ny] <= 0) continue;
            const size_t q = (size_t) z * ny + y; r->from[q] = std::min (r->from[q], x); r->to[q] = std::max (r->to[q], x + 1); r->air += r->full[i];
            if (area > 0) { const float l = sealed * std::clamp (at (lips, (x - 0.5) * h, (y - 0.5) * h, (z - 0.5) * h), 0.f, 1.f); r->lip[i] = area * l; r->skin[i] = area * (1 - l); r->mouth += area * l; }
            const double gx1 = (x - 0.5) * h + shapes.lo[0] - G.x, gy1 = (y - 0.5) * h + shapes.lo[1] - G.y, gz1 = (z - 0.5) * h + shapes.lo[2] - G.z; const double g = r->full[i] * std::exp (-(gx1 * gx1 + gy1 * gy1 + gz1 * gz1) / 18); if (g > 1e-4) { r->push[i] = (float) g; all1 += g; }
        }
        for (auto& g : r->push) g = (float) (g / std::max (1e-9, all1));
        if (speech)
        {
            double sum = 0; for (int z = 1; z < nz - 1; ++z) for (int y = 1; y < ny - 1; ++y) for (int x = 1; x < nx - 1; ++x) { const size_t i = id (x, y, z); if (r->full[i] < 0.05f) continue; const double a = (x - 0.5) * h + shapes.lo[0] - (G.x + M.x) / 2, b = (y - 0.5) * h + shapes.lo[1] - port.y, c = (z - 0.5) * h + shapes.lo[2] - port.z, g = r->full[i] * std::exp (-(a * a + b * b + c * c) / 72); if (g > 1e-3) { r->velum.push_back ({ i, (float) g }); sum += g; } }
            for (auto& v : r->velum) v.second = (float) (v.second / sum); double tight = 0, held1 = 0; for (auto& [c, a] : pose.tongue) if (const auto q = shapes.held.find (c); q != shapes.held.end()) { tight += a * q->second.tight; for (int k = 0; k < Walls::kJets; ++k) r->jetBy[k] += a * q->second.jet[k]; held1 += a; } if (held1 > 0) for (auto& x : r->jetBy) x /= held1; if (held1 > 0.02) squeeze (*r, tight / held1);
        }
        return r;
    }
    // Where does the air have to squeeze through? Let a steady stream run from the folds to the lips and look where it is fastest
    void squeeze (Walls& r, double tight) const
    {
        const size_t sy = (size_t) nx, sz = (size_t) nx * ny; std::vector<size_t> cells; std::vector<int> num (n, -1); for (size_t i = sz; i < n - sz; ++i) if (r.full[i] > 1e-3f) { num[i] = (int) cells.size(); cells.push_back (i); } const size_t m = cells.size(); const size_t step3[3] { 1, sy, sz }; const std::vector<float>* door[3] { &r.ax, &r.ay, &r.az };
        std::vector<double> x (m, 0.5), b (m, 0), diag (m, 1e-6), res (m), dir (m), up (m); std::vector<std::array<int, 3>> to (m); std::vector<std::array<float, 3>> g (m); if (steady.size() == n) for (size_t k = 0; k < m; ++k) x[k] = steady[cells[k]];
        for (size_t k = 0; k < m; ++k) for (int a = 0; a < 3; ++a) { const size_t j = cells[k] + step3[a]; const float w = (*door[a])[cells[k]]; to[k][a] = w > 1e-4f ? num[j] : -1; g[k][a] = w; if (to[k][a] >= 0) { diag[k] += w; diag[(size_t) to[k][a]] += w; } }
        for (size_t k = 0; k < m; ++k) { const double in1 = 50 * r.push[cells[k]]; diag[k] += in1 + r.lip[cells[k]]; b[k] = in1; }
        const auto times = [&] (const std::vector<double>& v, std::vector<double>& o) { for (size_t k = 0; k < m; ++k) o[k] = diag[k] * v[k]; for (size_t k = 0; k < m; ++k) for (int a = 0; a < 3; ++a) if (const int j = to[k][a]; j >= 0) { o[k] -= g[k][a] * v[(size_t) j]; o[(size_t) j] -= g[k][a] * v[k]; } };
        times (x, up); double rz = 0; for (size_t k = 0; k < m; ++k) { res[k] = b[k] - up[k]; dir[k] = res[k] / diag[k]; rz += res[k] * dir[k]; }
        for (int it = 0; it < 400 && rz > 1e-12; ++it) { times (dir, up); double q = 0; for (size_t k = 0; k < m; ++k) q += dir[k] * up[k]; const double f = rz / q; double rn = 0; for (size_t k = 0; k < m; ++k) { x[k] += f * dir[k]; res[k] -= f * up[k]; rn += res[k] * res[k] / diag[k]; } const double e = rn / rz; rz = rn; for (size_t k = 0; k < m; ++k) dir[k] = res[k] / diag[k] + e * dir[k]; }
        steady.assign (n, 0); for (size_t k = 0; k < m; ++k) steady[cells[k]] = x[k];
        // how fast it goes in every cell, and how far every cell is from the folds
        std::vector<double> fast (m, 0); { std::vector<std::array<double, 6>> t (m, std::array<double, 6> {}); for (size_t k = 0; k < m; ++k) for (int a = 0; a < 3; ++a) if (const int j = to[k][a]; j >= 0) { const double d = x[k] - x[(size_t) j], w = g[k][a]; for (const size_t q : { k, (size_t) j }) { t[q][(size_t) a] += w * d * d; t[q][(size_t) a + 3] += w; } } for (size_t k = 0; k < m; ++k) for (size_t a = 0; a < 3; ++a) if (t[k][a + 3] > 0) fast[k] += t[k][a] / t[k][a + 3]; }
        const auto walk = [&] (std::vector<double>& d, auto may)
        {
            std::priority_queue<std::pair<double, size_t>, std::vector<std::pair<double, size_t>>, std::greater<>> q; for (size_t k = 0; k < m; ++k) if (d[k] < 1e8) q.push ({ d[k], k });
            while (! q.empty()) { const auto [e, k] = q.top(); q.pop(); if (e > d[k]) continue; const size_t i = cells[k]; for (int c = -1; c <= 1; ++c) for (int b1 = -1; b1 <= 1; ++b1) for (int a = -1; a <= 1; ++a) { if (! a && ! b1 && ! c) continue; const int j = num[(size_t) ((std::ptrdiff_t) i + a + b1 * (std::ptrdiff_t) sy + c * (std::ptrdiff_t) sz)]; if (j < 0 || r.full[cells[(size_t) j]] < 0.03f || ! may ((size_t) j)) continue; const double w = e + h * std::sqrt ((double) (a * a + b1 * b1 + c * c)); if (w < d[(size_t) j]) { d[(size_t) j] = w; q.push ({ w, (size_t) j }); } } }
        };
        std::vector<double> way (m, 1e9); for (size_t k = 0; k < m; ++k) if (r.push[cells[k]] > 0.01f) way[k] = 0; walk (way, [] (size_t) { return true; }); std::vector<double> levels; for (size_t k = 0; k < m; ++k) if (way[k] > 55 && way[k] < 1e8 && r.lip[cells[k]] < 0.05f) levels.push_back (x[k]); if (levels.size() < 50) return; std::sort (levels.begin(), levels.end());
        double best = 1e9, level = 0; for (int q = 1; q < 160; ++q)
        {
            const double c = levels[levels.size() * (size_t) q / 160] + 1e-9; double U = 0, dyn = 0; for (size_t k = 0; k < m; ++k) for (int a = 0; a < 3; ++a) if (const int j = to[k][a]; j >= 0 && (x[k] > c) != (x[(size_t) j] > c)) { const double f = g[k][a] * std::abs (x[k] - x[(size_t) j]); U += f; dyn += f * (fast[k] + fast[(size_t) j]) / 2; }
            if (U > 0 && dyn > 0) if (const double A = U / std::sqrt (dyn / U); A < best) { best = A; level = c; }
        }
        if (best > 1e8) return; r.narrow = best * tight; const auto surface = [&] (std::vector<Walls::Door>& into, auto inside) { for (size_t k = 0; k < m; ++k) for (int a = 0; a < 3; ++a) if (const int j = to[k][a]; j >= 0) { const bool p1 = inside (k), p2 = inside ((size_t) j); if (p1 != p2) into.push_back ({ cells[k], a, p1 ? 1.f : -1.f }); } };
        surface (r.cut, [&] (size_t k) { return x[k] > level; }); std::vector<double> on (m, 1e9); double c3[3] {}, all = 0; for (auto& q : r.cut) { const size_t k = (size_t) num[q.cell], j = (size_t) num[q.cell + step3[(size_t) q.axis]], o = q.sign > 0 ? j : k; on[o] = 0; const double w = (*door[q.axis])[q.cell]; all += w; const size_t i = cells[o]; c3[0] += w * (double) (i % sy); c3[1] += w * (double) (i / sy % (size_t) ny); c3[2] += w * (double) (i / sz); }
        for (int a = 0; a < 3; ++a) r.at[a] = (c3[a] / std::max (1e-9, all) - 0.5) * h + shapes.lo[a]; walk (on, [&] (size_t k) { return x[k] <= level; }); r.past.assign (n, 1e9f); for (size_t k = 0; k < m; ++k) r.past[cells[k]] = x[k] > level ? -1.f : (float) on[k];
        for (int q = 0; q < Walls::kJets; ++q) { const double far1 = jetStep * (q + 1); surface (r.jet[q], [&] (size_t k) { return x[k] > level || on[k] < far1; }); if (q == 1) for (auto& d : r.jet[q]) r.beyond += (*door[d.axis])[d.cell]; }
    }
    // somewhere along three mouths, a moment apart from each other (their weights add up to one; a curve without corners, because every corner in the movement is a tick in the sound), and how big the whole head is (1: as scanned; at least `least` given to the constructor's cell size)
    void set (const Walls& a, const Walls& b, const Walls& c, float f, double size)
    {
        const double dt = 1 / kRate, cell = h * size * 1e-3; const float lam = (float) (kSpeed * dt / cell); const float wa = (1 - f) * (1 - f) / 2, wc = f * f / 2, wb = 1 - wa - wc; const double mouth = wa * a.mouth + wb * b.mouth + wc * c.mouth; const double ball = std::sqrt (std::max (0.5, mouth) * h * h / (2 * kPi)) * size * 1e-3; lamNow = lam; cellNow = cell; carry = (float) (lam * cell / ball);
        folds.clear(); foldsBy.clear(); lipCells.clear(); rows.clear(); meet = 0; lipArea = 0;
        for (int z = 1; z < nz - 1; ++z) for (int y = 1; y < ny - 1; ++y)
        {
            const size_t q = (size_t) z * ny + y; const int x0 = std::min ({ a.from[q], b.from[q], c.from[q] }), x1 = std::max ({ a.to[q], b.to[q], c.to[q] }); const bool was = rowFrom[q] < rowTo[q]; if (x0 >= x1 && ! was) { rowFrom[q] = rowTo[q] = 0; continue; } const size_t o = id (0, y, z), r = (size_t) nx, s = (size_t) nx * ny; const auto mix = [&] (const std::vector<float> Walls::* m, size_t i) { return wa * (a.*m)[i] + wb * (b.*m)[i] + wc * (c.*m)[i]; };
            for (auto* v : { &gx, &gy, &gz, &kx, &ky, &kz, &inv, &out, &soft, &lp }) std::fill_n (v->begin() + (std::ptrdiff_t) o, nx, 0.f);
            rowFrom[q] = x0 < x1 ? x0 & ~7 : 0; rowTo[q] = x0 < x1 ? (x1 + 7) & ~7 : 0; if (x0 < x1) rows.push_back ({ o, rowFrom[q], rowTo[q] });
            for (int x = x0; x < x1; ++x)
            {
                const size_t i = o + x; const float A = mix (&Walls::ax, i), B = mix (&Walls::ay, i), C = mix (&Walls::az, i), A0 = mix (&Walls::ax, i - 1), B0 = mix (&Walls::ay, i - r), C0 = mix (&Walls::az, i - s);
                const float L = mix (&Walls::lip, i), W = mix (&Walls::skin, i), V = std::max ({ mix (&Walls::full, i), (A + B + C + A0 + B0 + C0 + L * 0.5f) / 6, 0.02f }), v = lam / V;
                gx[i] = A; gy[i] = B; gz[i] = C; const auto rub = [&] (float d) { return 1 - kRub - kPinch * std::max (0.f, 1 - d * 4); }; kx[i] = rub (A); ky[i] = rub (B); kz[i] = rub (C);
                if (speech)
                {
                    const auto slit = [&] (float d) { const float b = std::max (d, 0.03f) * (float) cell; return 1 - kRub - std::min (0.05f, (float) (12 * 1.6e-5 * dt) / (b * b)); }; kx[i] = slit (A); ky[i] = slit (B); kz[i] = slit (C); lipArea += L;
                    if (mix (&Walls::full, i) < 0.004f && A + B + C + A0 + B0 + C0 < 0.01f) { p[i] *= 0.9f; bend[i] *= 0.9f; w[i] *= 0.9f; } if (L < 0.003f) hang[i] *= 0.9f;
                }
                const float g = 1 / (1 + v * (L + kSoak * W)); inv[i] = v * g; out[i] = g; soft[i] = v * g * W; lp[i] = L; if (L > 0) lipCells.push_back (i);
                if (const float u = mix (&Walls::push, i); u > 0) { folds.push_back (i); foldsBy.push_back (u); meet += u * u * v * g; }
            }
        }
        if (! speech) return;
        const Walls* const three[3] { &a, &b, &c }; const float by[3] { wa, wb, wc }; for (auto& v : loss) v.clear(); for (auto& x : hiss.where) x = 0; velum.clear(); narrow = beyond = some = 0; const size_t far3[3] { 1, (size_t) nx, (size_t) nx * ny }; juice[0] = gx.data(); juice[1] = gy.data(); juice[2] = gz.data(); air3[0] = ux.data(); air3[1] = uy.data(); air3[2] = uz.data(); (void) far3;
        for (int k = 0; k < 3; ++k) { if (by[k] <= 0) continue; for (auto& [i, g] : three[k]->velum) velum.push_back ({ i, g * by[k] }); if (three[k]->cut.empty()) continue; some += by[k]; for (int j = 0; j < Walls::kJets; ++j) hiss.where[j] += by[k] * three[k]->jetBy[j]; narrow += by[k] * three[k]->narrow; beyond += by[k] * three[k]->beyond; for (int j = 0; j <= Walls::kJets; ++j) for (auto& d : j ? three[k]->jet[j - 1] : three[k]->cut) loss[(size_t) j].push_back ({ d.cell, d.axis, d.sign * by[k] }); }
        if (some > 0) { narrow /= some; beyond /= some; for (auto& x : hiss.where) x /= some; }
    }
    double pressure() const { double s = 0; for (size_t k = 0; k < folds.size(); ++k) s += p[folds[k]] * foldsBy[k]; return s; }      // right above the folds, Pa
    double resist() const { return meet * kDense * kSpeed / (cellNow * cellNow); }                                                  // how much it rises within one step for every m3/s
    // one step. flow: what comes through the folds, m3/s. Returns what leaves through the lips, m3/s
    double step (double flow)
    {
        const float lam = lamNow; const size_t r = (size_t) nx, s = (size_t) nx * ny; const float dt = (float) (1 / kRate), give = dt * (float) (kDense * kSpeed) / kWeight, slow = 1 - dt * kStiffRub / kWeight, spring = dt * kSpring / kWeight; const __m256 lam8 = _mm256_set1_ps (lam), give8 = _mm256_set1_ps (give), slow8 = _mm256_set1_ps (slow), spring8 = _mm256_set1_ps (spring), dt8 = _mm256_set1_ps (dt);
        for (const auto& [o, x0, x1] : rows)
        {
            const float* P = &p[o]; float *U = &ux[o], *V = &uy[o], *W = &uz[o]; const float *a = &kx[o], *b = &ky[o], *c = &kz[o];
            for (int x = x0; x < x1; x += 8)
            {
                const __m256 here = _mm256_loadu_ps (P + x); const auto go = [&] (float* u, const float* k, const float* beyond) { _mm256_storeu_ps (u + x, _mm256_mul_ps (_mm256_loadu_ps (k + x), _mm256_fnmadd_ps (lam8, _mm256_sub_ps (_mm256_loadu_ps (beyond + x), here), _mm256_loadu_ps (u + x)))); };
                go (U, a, P + 1); go (V, b, P + r); go (W, c, P + s);
            }
        }
        if (speech) { noseMoves(); if (some > 0) squeezed(); }
        const float in1 = (float) (flow * kDense * kSpeed / (cellNow * cellNow));
        for (const auto& [o, x0, x1] : rows)
        {
            float *P = &p[o], *w1 = &w[o], *b1 = &bend[o]; const float *U = &ux[o], *V = &uy[o], *W = &uz[o], *A = &gx[o], *B = &gy[o], *C = &gz[o], *I = &inv[o], *G = &out[o], *S = &soft[o];
            for (int x = x0; x < x1; x += 8)
            {
                const auto get = [x] (const float* f) { return _mm256_loadu_ps (f + x); };
                __m256 div = _mm256_mul_ps (get (A), get (U)); div = _mm256_fnmadd_ps (get (A - 1), get (U - 1), div); div = _mm256_fmadd_ps (get (B), get (V), div); div = _mm256_fnmadd_ps (get (B - r), get (V - r), div); div = _mm256_fmadd_ps (get (C), get (W), div); div = _mm256_fnmadd_ps (get (C - s), get (W - s), div);
                const __m256 b0 = get (b1), here = get (P), w0 = _mm256_fnmadd_ps (spring8, b0, _mm256_fmadd_ps (give8, here, _mm256_mul_ps (get (w1), slow8)));
                _mm256_storeu_ps (w1 + x, w0); _mm256_storeu_ps (b1 + x, _mm256_fmadd_ps (dt8, w0, b0)); _mm256_storeu_ps (P + x, _mm256_fnmadd_ps (get (S), w0, _mm256_fnmadd_ps (get (I), div, _mm256_mul_ps (here, get (G)))));
            }
        }
        for (size_t k = 0; k < folds.size(); ++k) p[folds[k]] += inv[folds[k]] * foldsBy[k] * in1;
        if (speech) return leave();
        double gone = 0; for (const size_t i : lipCells) { p[i] -= inv[i] * lp[i] * hang[i]; hang[i] += carry * p[i]; gone += lp[i] * (p[i] + hang[i]); }
        return gone * cellNow * cellNow / (kDense * kSpeed);
    }
    size_t cells() const { size_t k = 0; for (auto& q : rows) k += (size_t) (q.to - q.from); return k; }
    const double h; int nx, ny, nz; size_t n;
    static inline float kLean = 0.25f, kRub = 2.0e-4f, kPinch = 0.02f, kSoak = 0.003f, kWeight = 15, kStiffRub = 16000, kSpring = 3.0e6f;       // what air loses along walls, in slits and into skin; how heavy, sluggish and springy the skin is (Ishizaka and others 1975)
    // ---- speech
    bool speech = false; Spot port { 0, 0, 0 }; double jetStep = 4;            // port: where the way to the nose begins, mm
    double velumOpen = 0;                                                      // cm2
    struct Hiss { double loud = 1, where[Walls::kJets] {}, speed = 0.1, calm = 1700, low = 0, high = 0; } hiss; static inline double lipHiss = 0.15, noseRub = 0.9985;      // loud: the pressure of the noise against the push of the jet. low, high: leave only what lies between these two, Hz (0: no limit on that side)
    double through = 0, throughSpeed = 0, lipSpeed = 0, noseOut = 0, lipArea = 0, narrow = 0, beyond = 0, some = 0;                                  // what happened, for looking at
    void seed (uint64_t s) { dice = s * 0x9E3779B97F4A7C15ull + 1; }
private:
    double bell() { double s1 = 0; for (int k = 0; k < 2; ++k) { dice ^= dice << 13; dice ^= dice >> 7; dice ^= dice << 17; s1 += (double) (uint32_t) dice + (double) (uint32_t) (dice >> 32); } return (s1 / 4294967296.0 - 2) * 1.7320508; }          // nearly normal, spread 1
    // noise of a jet of this speed (m/s) out of an opening of this area (m2): quiet below a certain speed, brighter the faster and the narrower
    double rush (double v, double area, double& held) { const double d = std::sqrt (4 * std::max (area, 1e-7) / kPi), re = v * d / 1.6e-5, on = re > hiss.calm ? 1 - hiss.calm * hiss.calm / (re * re) : 0, top = std::clamp (hiss.speed * v / d, 200.0, 40000.0); held += (bell() - held) * (1 - std::exp (-2 * kPi * top / kRate)); return on * 0.5 * kDense * v * v * std::sqrt (kRate / 2 * d / std::max (v, 1.0)) * held; }
    double tint (int j, double x)
    {
        if (hiss.low <= 0 && hiss.high <= 0) return x;
        if (hiss.low != tinted[0] || hiss.high != tinted[1]) { tinted[0] = hiss.low; tinted[1] = hiss.high; const double q[3] { 0.5412, 1.3066, 0.7071 }; for (int k = 0; k < 3; ++k) { const double g = std::tan (kPi * (k < 2 ? hiss.low : hiss.high) / kRate); tintBy[k][0] = g; tintBy[k][1] = 1 / q[k]; tintBy[k][2] = 1 / (1 + g * (g + 1 / q[k])); } }
        for (int k = 0; k < 3; ++k) { if ((k < 2 ? hiss.low : hiss.high) <= 0) continue; double* m = tintHeld[j][k]; const double g = tintBy[k][0], r = tintBy[k][1], v3 = x - m[1], v1 = tintBy[k][2] * (m[0] + g * v3), v2 = m[1] + g * v1; m[0] = 2 * v1 - m[0]; m[1] = 2 * v2 - m[1]; x = k < 2 ? x - r * v1 - v2 : v2; }
        return x;
    }
    void squeezed()                                                            // the push the jet loses, and its noise a little further on
    {
        double U = 0; for (auto& q : loss[0]) U += q.by * juice[q.axis][q.cell] * air3[q.axis][q.cell]; const double A = std::max (narrow, 0.02), v = U / some / A / (kDense * kSpeed), wide = 1 - std::min (0.95, A / std::max (A, beyond / 1.3)), drop = std::clamp (0.5 * kDense * v * std::abs (v) * wide * wide, -3000.0, 3000.0); through = U / some * cellNow * cellNow / (kDense * kSpeed); throughSpeed = v;
        for (auto& q : loss[0]) air3[q.axis][q.cell] -= (float) (lamNow * drop * q.by);
        for (int j = 0; j < Walls::kJets; ++j) { const double x = hiss.loud * hiss.where[j] * tint (j, rush (std::abs (v), A * cellNow * cellNow, held[j])); for (auto& q : loss[(size_t) j + 1]) air3[q.axis][q.cell] += (float) (lamNow * x * q.by); }
    }
    // Everything that moves is worked out from the same moment's pressures, before any of them changes: otherwise the hollows of the nose gain energy from nothing
    static int sideAt (int k) { return k ? kNose * 2 / 10 : kNose * 45 / 100; }
    void noseMoves()
    {
        double P0 = 0; for (auto& [i, g] : velum) P0 += p[i] * g; const double lam = lamNow; portMove = (portMove - lam * (h / 10) * (nose[0] - P0)) * 0.9985; if (velumOpen <= 0) portMove = 0;
        for (int k = 0; k < kNose - 1; ++k) noseMove[k] = (noseMove[k] - lam * (nose[k + 1] - nose[k])) * noseRub; for (int k = 0; k < 2; ++k) sideMove[k] = (sideMove[k] - lam * (h / 5) * (side[k] - nose[sideAt (k)])) * 0.998;
    }
    double leave()                                                             // out between the lips and out of the nose
    {
        const double unit = kDense * kSpeed, tight = 0.5 * kDense / (unit * unit), v0 = lipArea > 1e-4 ? lipFlux / lipArea / unit : 0; lipSpeed = v0; const float x = (float) (lipHiss * rush (std::abs (v0), lipArea * cellNow * cellNow, held[Walls::kJets])); double gone = 0;
        for (const size_t i : lipCells) { const double was = lastOut[i], q = std::clamp (tight * was * std::abs (was), -3000.0, 3000.0) - x; p[i] -= (float) (inv[i] * lp[i] * (hang[i] - q)); hang[i] += (float) (carry * (p[i] - q)); const double u = p[i] - q + hang[i]; lastOut[i] = (float) u; gone += lp[i] * u; } lipFlux = gone;
        // the nose: a tube with one bend less than the real one, two hollows on its side, and two holes at the end taken as one
        const double cm2 = 100 / (h * h), lam = lamNow, flux = velumOpen * cm2 * portMove; for (auto& [i, g] : velum) p[i] -= (float) (inv[i] * g * flux);
        const int last = kNose - 1; double before = flux; for (int k = 0; k < last; ++k) { const double f = noseArea (k + 0.5 + 0.5) * cm2 * noseMove[k]; nose[k] += lam * (before - f) / (noseArea (k + 0.5) * cm2); before = f; }
        const double end = noseArea (kNose) * cm2, ball = std::sqrt (end * h * h / (2 * kPi)) * 1e-3 * cellNow / (h * 1e-3), V = noseArea (last + 0.5) * cm2, g1 = 1 / (1 + lam * end / V); nose[last] = (nose[last] + lam * (before - end * noseHang) / V) * g1; noseHang += lam * cellNow / ball * nose[last]; const double away = end * (nose[last] + noseHang);
        for (int k = 0; k < 2; ++k) { const int at = sideAt (k); const double hole = (k ? 0.10 : 0.12) * cm2, room = (k ? 6.0 : 14.0) * 1000 / (h * h * h), f = hole * sideMove[k]; nose[at] -= lam * f / (noseArea (at + 0.5) * cm2); side[k] += lam * f / room; }
        noseOut = away * cellNow * cellNow / unit; return gone * cellNow * cellNow / unit + noseOut;
    }
    static double noseArea (double k) { const double u = k / kNose; return u < 0.18 ? 2.6 : u < 0.75 ? 2.0 - 0.6 * (u - 0.18) : u < 0.9 ? 1.4 : 1.0; }          // cm2; the measures of the nose are those of CHIMERA (MIT, Copyright (c) 2026 Jameson Hodge, github.com/jamesondh/chimera-vocal-synth)
    static constexpr int kNose = 36; double nose[kNose] {}, noseMove[kNose] {}, noseHang = 0, portMove = 0, side[2] {}, sideMove[2] {}, held[Walls::kJets + 1] {}, lipFlux = 0, tinted[2] {}, tintBy[3][3] {}, tintHeld[Walls::kJets][3][2] {}; uint64_t dice = 88172645463325252ull; mutable std::vector<double> steady; std::vector<float> lastOut;
    struct Gate { size_t cell; int axis; float by; }; std::array<std::vector<Gate>, Walls::kJets + 1> loss; std::vector<std::pair<size_t, float>> velum; float *juice[3] {}, *air3[3] {};
    size_t id (int x, int y, int z) const { return ((size_t) z * ny + y) * nx + x; }
    const Shapes& shapes; std::vector<float> p, ux, uy, uz, w, bend, hang, inv, out, soft, gx, gy, gz, kx, ky, kz, lp; struct Row { size_t at; int from, to; }; std::vector<Row> rows; std::vector<int> rowFrom, rowTo; std::vector<size_t> folds, lipCells; std::vector<float> foldsBy; double meet = 0, cellNow = 1; float lamNow = 0, carry = 0;
};

// A pair of vocal folds that swing, and lungs that push. The gap between them is worked out from how they swing; how much air comes through follows from the
// pressures on both sides, so the throat pushes back
struct Lungs
{
    double length = 14e-3, swing = 1.0e-3, apart = 0.05e-3, behind = 0.25e-3, lag = 1.0, zip = 0, skew = 0, thick = 3e-3;       // m; lag: how far the upper edge is behind the lower one, radians. zip: how far the back end is behind the front end: real folds close along their length one bit after the other, and that takes the buzz out. skew: they open slowly and close quickly (below 1). Without it some overtones are missing and their neighbours honk
    double steady = 0;                          // `meet` keeps the sum stable, but holds back a stream that doesn't change as well. 1 takes that back, for folds that stand wide open; for a swinging pair it is part of the sound so far
    double flow = 0, gap = 0, zipped = -1, zs[14] {}, zc[14] {};
    double step (double phase, double much, double push, double above, double meet, double noise)            // phase: 0 to 1; push: Pa in the lungs; above: Pa on top of the folds
    {
        constexpr int n = 14; const double r0 = std::sin (2 * kPi * phase), w1 = 2 * kPi * phase - skew * r0 * r0, s1 = std::sin (w1), s2 = std::sin (w1 - lag), c1 = std::cos (w1), c2 = std::cos (w1 - lag); double a = 0; if (zip != zipped) { zipped = zip; for (int k = 0; k < n; ++k) { const double z = zip * ((k + 0.5) / n - 0.5); zs[k] = std::sin (z); zc[k] = std::cos (z); } }
        for (int k = 0; k < n; ++k) { const double y = (k + 0.5) / n, up = shape()[(size_t) k] * swing * much, x0 = apart + behind * (1 - y); a += std::max (0.0, x0 + up * std::min (s1 * zc[k] - c1 * zs[k], s2 * zc[k] - c2 * zs[k])); }
        gap = 2 * a * length / n; const double A = std::max (gap, 2e-8), dt = 1 / kRate, heavy = kDense * thick / A / dt, k = 0.5 * 1.1 * kDense / (A * A), r = 12 * 1.8e-5 * length * length * thick / (A * A * A) + heavy + meet, rhs = push + noise - above + (heavy + steady * meet) * flow;
        flow = (rhs >= 0 ? 1 : -1) * (-r + std::sqrt (r * r + 4 * k * std::abs (rhs))) / (2 * k); if (gap < 2e-8) flow *= 0.5; return flow;
    }
    static const std::array<double, 14>& shape() { static const auto t = [] { std::array<double, 14> v; for (int k = 0; k < 14; ++k) v[(size_t) k] = std::sin (kPi * (k + 0.5) / 14); return v; }(); return t; }
};
} // namespace tf
