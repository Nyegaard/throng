#pragma once
// The vowels as the two people said them. In the scanner they lay on their backs and held every sound for 14 seconds, and the mouth drifts:
// the short vowels towards "uh", the front ones not quite far enough. The data set (CC0) also has recordings of the same people saying the same
// sounds. So every vowel here is its scan with a little of the same person's other mouths added, or taken away (below 0), until its first three
// or four resonances lie where they lie in the recording: from 6.9 % off to 2.3 for the man, from 9.6 to 5.0 for the woman.
#include "Throat.h"

namespace tf
{
inline const std::map<char, Mix>& matches (bool lady)
{
    static const std::map<char, Mix> man {
        { 'a', { { 'A', 0.16f }, { 'u', -0.06f }, { 'e', -0.06f }, { 'a', 0.96f } } },
        { 'e', { { 'O', -0.09f }, { 'E', 0.06f }, { 'A', -0.13f }, { 'e', 1.16f } } },
        { 'i', { { 'O', -0.04f }, { 'a', -0.06f }, { 'A', -0.04f }, { 'i', 1.14f } } },
        { 'o', { { 'y', -0.26f }, { 'a', 0.13f }, { 'o', 1.13f } } },
        { 'u', { { '3', -0.13f }, { 'U', 0.12f }, { '9', -0.10f }, { 'u', 1.11f } } },
        { 'E', { { '9', 0.02f }, { 'I', -0.03f }, { 'u', 0.12f }, { 'E', 0.89f } } },
        { '2', { { 'O', -0.06f }, { 'y', 0.04f }, { 'A', -0.06f }, { '2', 1.08f } } },
        { 'y', { { '9', -0.06f }, { 'u', -0.17f }, { 'e', 0.25f }, { 'y', 0.98f } } },
        { 'A', { { 'o', 0.06f }, { 'O', 0.03f }, { 'A', 0.91f } } },
        { '3', { { 'u', -0.06f }, { 'y', -0.04f }, { '3', 1.10f } } },
        { 'I', { { 'E', -0.05f }, { 'y', 0.17f }, { 'A', -0.10f }, { 'I', 0.98f } } },
        { 'O', { { '9', -0.035f }, { 'o', -0.165f }, { 'u', -0.10f }, { 'O', 1.30f } } },      // half way: all the way there his mouth would stand open 12 cm2
        { 'U', { { '2', -0.17f }, { 'a', 0.11f }, { 'U', 1.06f } } },
        { 'Y', { { 'a', -0.09f }, { '2', 0.24f }, { 'E', -0.11f }, { 'Y', 0.96f } } },
        { '9', { { 'y', 0.02f }, { 'i', 0.03f }, { 'e', 0.02f }, { '9', 0.93f } } },
        { '@', { { 'a', -0.06f }, { '3', -0.35f }, { 'E', -0.25f }, { '@', 1.66f } } } };
    static const std::map<char, Mix> woman {
        { 'a', { { 'E', -0.20f }, { 'O', 0.34f }, { 'U', -0.05f }, { 'a', 0.91f } } },
        { 'e', { { '2', 0.08f }, { 'E', 0.09f }, { '9', -0.20f }, { 'e', 1.03f } } },
        { 'i', { { 'E', 0.17f }, { 'A', -0.15f }, { 'e', 0.04f }, { 'i', 0.94f } } },
        { 'o', { { '2', 0.18f }, { 'I', -0.06f }, { 'a', -0.42f }, { 'o', 1.30f } } },
        { 'u', { { 'O', 0.21f }, { 'i', -0.16f }, { 'Y', -0.06f }, { 'u', 1.01f } } },
        { 'E', { { 'U', 0.12f }, { 'i', 0.07f }, { 'Y', 0.05f }, { 'E', 0.76f } } },
        { '2', { { 'U', -0.07f }, { 'y', 0.23f }, { 'i', 0.09f }, { '2', 0.75f } } },
        { 'y', { { 'u', 0.21f }, { 'i', 0.15f }, { 'Y', 0.03f }, { 'y', 0.61f } } },
        { 'A', { { 'o', -0.14f }, { 'a', 0.21f }, { 'A', 0.93f } } },
        { '3', { { 'E', 0.51f }, { '9', -0.24f }, { 'U', 0.18f }, { '3', 0.55f } } },
        { 'I', { { 'u', -0.15f }, { 'i', 0.46f }, { '@', 0.20f }, { 'I', 0.49f } } },
        { 'U', { { 'u', 0.10f }, { 'y', 0.13f }, { 'i', -0.16f }, { 'U', 0.93f } } },
        { 'Y', { { 'U', 0.12f }, { 'O', -0.37f }, { 'i', 0.06f }, { 'Y', 1.19f } } },
        { '9', { { 'O', -0.16f }, { 'o', 0.36f }, { 'Y', 0.53f }, { '9', 0.27f } } },
        { '@', { { '9', -0.38f }, { 'o', -0.38f }, { 'i', 0.14f }, { '@', 1.62f } } } };
    return lady ? woman : man;
}

// The same, but sung: people open their mouths further when they sing, and more overtones get out. Here every vowel is blended until its bands between 0.7 and
// 3.5 kHz weigh more like those of 20 trained singers (VocalSet, CC BY 4.0: only those weights are used), with its first two resonances still in reach of the scan's
inline const std::map<char, Mix>& opened (bool lady)          // his eh and ae and her ae and offen go only part of the way: further, the mouth would stand open 12 to 17 cm2
{
    static const std::map<char, Mix> man {
        { 'a', { { 'u', -0.10f }, { 'A', 0.10f }, { 'a', 1.00f } } },
        { 'e', { { 'y', -0.250f }, { '2', -0.075f }, { 'e', 1.325f } } },
        { 'i', { { 'y', -0.10f }, { 'e', 0.15f }, { 'O', -0.05f }, { 'i', 1.00f } } },
        { 'o', { { 'a', 0.20f }, { 'O', 0.10f }, { 'u', -0.20f }, { 'U', 0.05f }, { 'o', 0.85f } } },
        { 'u', { { 'I', 0.10f }, { 'o', -0.20f }, { 'U', -0.10f }, { 'e', -0.15f }, { 'u', 1.35f } } },
        { 'E', { { '2', -0.100f }, { 'U', -0.050f }, { 'i', -0.025f }, { 'E', 1.175f } } },
        { '2', { { 'i', -0.20f }, { 'e', -0.10f }, { 'u', -0.10f }, { '2', 1.40f } } },
        { 'y', { { 'i', 0.20f }, { 'e', -0.20f }, { 'y', 1.00f } } },
        { 'O', { { 'I', 0.20f }, { 'U', -0.15f }, { 'A', -0.05f }, { 'O', 1.00f } } } };
    static const std::map<char, Mix> woman {
        { 'a', { { 'i', 0.20f }, { 'A', 0.15f }, { 'a', 0.65f } } },
        { 'e', { { '9', 0.20f }, { 'I', -0.40f }, { 'i', -0.05f }, { 'e', 1.25f } } },
        { 'i', { { 'A', 0.10f }, { 'e', -0.40f }, { 'I', -0.05f }, { 'i', 1.35f } } },
        { 'o', { { '9', 0.10f }, { 'o', 0.90f } } },
        { 'u', { { 'e', 0.10f }, { 'o', -0.05f }, { 'u', 0.95f } } },
        { 'E', { { 'u', -0.100f }, { 'O', 0.050f }, { 'o', -0.050f }, { 'e', 0.050f }, { 'E', 1.050f } } },
        { '2', { { 'u', -0.20f }, { '9', 0.10f }, { 'U', -0.15f }, { '2', 1.25f } } },
        { 'y', { { '9', 0.15f }, { 'Y', -0.20f }, { 'U', -0.05f }, { 'e', -0.05f }, { 'y', 1.15f } } },
        { 'O', { { 'e', 0.080f }, { 'u', -0.160f }, { '9', -0.040f }, { 'O', 1.120f } } } };
    return lady ? woman : man;
}

// One mouth becomes a mix of the ones in old
inline void blend (Shapes& s, const decltype (Shapes::all)& old, char c, const Mix& m)
{
    auto& o = s.all[c]; const size_t n = o.deep.size(); std::fill (o.deep.begin(), o.deep.end(), 0.f); std::fill (o.lips.begin(), o.lips.end(), 0.f); o.folds = o.mouth = { 0, 0, 0 }; float all = 0; for (auto& [p, a] : m) all += a;
    for (auto& [p, a] : m) { const auto& q = old.at (p); const float b = a / all; for (size_t i = 0; i < n; ++i) { o.deep[i] += b * q.deep[i]; o.lips[i] += b * q.lips[i]; } o.folds.x += b * q.folds.x; o.folds.y += b * q.folds.y; o.folds.z += b * q.folds.z; o.mouth.x += b * q.mouth.x; o.mouth.y += b * q.mouth.y; o.mouth.z += b * q.mouth.z; }
    for (auto a = m.begin(); a != m.end(); ++a) for (auto b = std::next (a); b != m.end(); ++b) if (const float k = 4 * Air::kLean * a->second * b->second / (all * all); k > 0) { const auto &x = old.at (a->first).deep, &y = old.at (b->first).deep; for (size_t i = 0; i < n; ++i) o.deep[i] += k * std::abs (x[i] - y[i]); }          // as in Air::build
    for (auto& x : o.lips) x = std::clamp (x, 0.f, 1.f);
}
// Replace the scans by these, or go only part of the way (much, 0 to 1). Shapes without all 22 mouths (shapes.py ... all) stay as they are
inline void match (Shapes& s, bool lady, float much = 1, bool sung = false)
{
    const auto& table = sung ? opened (lady) : matches (lady); const auto old = s.all; for (auto& [c, m] : table) for (auto& [p, a] : m) if (! old.count (p)) return;
    for (auto& [c, full] : table)
    {
        Mix m; for (auto& [p, a] : full) m[p] = a * much + (p == c ? 1 - much : 0);
        blend (s, old, c, m);
    }
}
// His scanned eh has its second and third resonance side by side at 1.5 and 1.8 kHz, as an American r has: "it gets kind of guttural". Some of his own e in it pulls them apart
inline void clearEh (Shapes& s, float much) { if (much > 0) { const auto old = s.all; blend (s, old, 'E', { { 'E', 1 - much }, { 'e', much } }); } }
// The two pockets on either side of the larynx (piriform sinuses) and the tube between them, mm by mm upwards from the folds: 1 is the tube, 2 a pocket.
// Where they run together, every spot belongs to whatever it lay nearest to further down
inline std::vector<uint8_t> pockets (const Shapes& s, const Shapes::One& o, float top)
{
    const int X = s.nx, Y = s.ny; const size_t A = (size_t) X * Y; std::vector<uint8_t> kind (A * s.nz, 0); std::vector<int> part (A), todo; const uint8_t* under = nullptr;
    for (int z = 0; z < s.nz; ++z)
    {
        const float up = s.lo[2] + (z + 0.5f) * s.step - o.folds.z; if (up < 0) continue; if (up > top) break; const float* d = &o.deep[(size_t) z * A]; uint8_t* k = &kind[(size_t) z * A]; std::fill (part.begin(), part.end(), -1);
        const auto in = [&] (size_t i) { return d[i] > 0 && std::abs (s.lo[0] + ((int) (i % X) + 0.5f) * s.step - o.folds.x) < 24 && std::abs (s.lo[1] + ((int) (i / X) + 0.5f) * s.step - o.folds.y) < 24; };
        struct Part { std::vector<int> cells; bool tube = false, pocket = false; float near1 = 1e9f, y = 0; }; std::vector<Part> parts;
        for (size_t i = 0; i < A; ++i)
        {
            if (part[i] >= 0 || ! in (i)) continue; Part q; todo.assign (1, (int) i); part[i] = (int) parts.size();
            while (! todo.empty()) { const int c = todo.back(); todo.pop_back(); q.cells.push_back (c); const int x = c % X, y = c / X; for (const auto [a, b] : { std::pair { -1, 0 }, { 1, 0 }, { 0, -1 }, { 0, 1 } }) if (x + a >= 0 && x + a < X && y + b >= 0 && y + b < Y) if (const int j = (y + b) * X + x + a; part[(size_t) j] < 0 && in ((size_t) j)) { part[(size_t) j] = (int) parts.size(); todo.push_back (j); } }
            for (const int c : q.cells) { const float a = s.lo[0] + (c % X + 0.5f) * s.step - o.folds.x, b = s.lo[1] + (c / X + 0.5f) * s.step - o.folds.y; q.near1 = std::min (q.near1, a * a + b * b); q.y += b / (float) q.cells.size(); if (under) { q.tube = q.tube || under[c] == 1; q.pocket = q.pocket || under[c] == 2; } } parts.push_back (std::move (q));
        }
        if (parts.empty()) continue; if (! under) { size_t best = 0; for (size_t i = 1; i < parts.size(); ++i) if (parts[i].near1 < parts[best].near1) best = i; parts[best].tube = true; }
        for (auto& q : parts)
        {
            if (! (q.tube && q.pocket)) { const uint8_t v = q.tube || (! q.pocket && q.y > 0) ? 1 : 2; for (const int c : q.cells) k[c] = v; continue; }
            std::vector<int> a, b; for (const int c : q.cells) if (under[c]) { k[c] = under[c]; a.push_back (c); }
            while (! a.empty()) { b.clear(); for (const int c : a) for (const int j : { c - 1, c + 1, c - X, c + X }) if (j >= 0 && j < (int) A && part[(size_t) j] == part[(size_t) c] && k[j] == 0) { k[j] = k[c]; b.push_back (j); } a.swap (b); }
        }
        under = k;
    }
    return kind;
}
// Trained singers narrow the throat right above the folds, for some 2 cm. That tube then rings by itself around 3 kHz, whatever the vowel is.
// mm: how far the walls come in there. Never closer than 2 mm to the middle. top: mm above the folds where that ends.
// spare: the pockets beside it keep their width, up to here (mm above the folds; 0: they get narrower as well, as they did until now). dig: mm by which they reach further down
inline void narrow (Shapes& s, float mm, float top = 26, float spare = 0, float dig = 0)
{
    const int X = s.nx, Y = s.ny; const size_t A = (size_t) X * Y; const auto ease = [] (float u) { u = std::clamp (u, 0.f, 1.f); return u * u * (3 - 2 * u); };
    for (auto& [c, o] : s.all)
    {
        std::vector<float> keep;
        if (dig > 0)
        {
            const auto kind = pockets (s, o, 24); 
            for (const float side : { -1.f, 1.f })
            {
                int from = -1; double x = 0, y = 0, r = 0, m = 0;
                for (int z = 0; z < s.nz && (from < 0 || z < from + 4 / s.step); ++z) { double a = 0, b = 0, k = 0, w = 0; for (size_t i = 0; i < A; ++i) if (const size_t j = (size_t) z * A + i; kind[j] == 2 && (s.lo[0] + ((int) (i % X) + 0.5f) * s.step - o.folds.x - 2) * side > 0) { a += s.lo[0] + ((int) (i % X) + 0.5) * s.step; b += s.lo[1] + ((int) (i / X) + 0.5) * s.step; ++k; w = std::max (w, (double) o.deep[j]); } if (k * s.step * s.step < 8) continue; if (from < 0) from = z; x += a; y += b; m += k; r = std::max (r, w); }
                if (from < 0) continue; x /= m; y /= m; r = std::clamp (r, 2.5, 4.0); const double hi = s.lo[2] + (from + 0.5) * s.step + r, lo = hi - r - dig + r;
                for (int z = 0; z < s.nz; ++z) for (size_t i = 0; i < A; ++i) { const double a = s.lo[0] + ((int) (i % X) + 0.5) * s.step - x, b = s.lo[1] + ((int) (i / X) + 0.5) * s.step - y, h1 = s.lo[2] + (z + 0.5) * s.step, e = h1 - std::clamp (h1, std::min (lo, hi), hi); if (h1 > hi) break; auto& d = o.deep[(size_t) z * A + i]; d = std::max (d, (float) (r - std::sqrt (a * a + b * b + e * e))); }
            }
        }
        if (spare > 0)
        {
            const auto kind = pockets (s, o, std::max (top, spare)); keep.assign (kind.size(), 0.f); for (size_t i = 0; i < kind.size(); ++i) keep[i] = kind[i] == 2 && s.lo[2] + ((float) (i / A) + 0.5f) * s.step - o.folds.z < spare ? 1.f : 0.f;
            // the walls round a pocket belong to it as well
            for (int go = 0; go < 4; ++go) { auto was = keep; for (size_t i = A; i + A < keep.size(); ++i) if (kind[i] == 0 && was[i] == 0) keep[i] = std::max ({ was[i - 1], was[i + 1], was[i - (size_t) X], was[i + (size_t) X] }); }
            for (const size_t to : { (size_t) 1, (size_t) X, A }) { const auto was = keep; for (size_t i = A; i + A < keep.size(); ++i) keep[i] = (was[i - to] + 2 * was[i] + was[i + to]) / 4; }
        }
        for (int z = 0; z < s.nz; ++z)
        {
            const float up = s.lo[2] + (z + 0.5f) * s.step - o.folds.z, w = ease ((up - 1) / 4) * ease ((top - up) / 8); if (w <= 0) continue;
            const auto each = [&] (auto&& f) { for (int y = 0; y < Y; ++y) if (std::abs (s.lo[1] + (y + 0.5f) * s.step - o.folds.y) < 24) for (int x = 0; x < X; ++x) if (std::abs (s.lo[0] + (x + 0.5f) * s.step - o.folds.x) < 24) f (((size_t) z * Y + y) * X + x); };
            float most = 0; each ([&] (size_t i) { most = std::max (most, o.deep[i]); }); const float in = std::min (mm * w, std::max (0.f, most - 2)); each ([&] (size_t i) { o.deep[i] -= keep.empty() ? in : in * (1 - keep[i]); });
        }
    }
}
} // namespace tf
