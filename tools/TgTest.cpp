// Throng's engine by itself: TgTest <throats.bin> <out.wav> <seconds> <keys, e.g. 45 or 48+52+55> [name=value ...]     path=x,y,seconds;x,y,seconds;... moves the mouth
#include "../throng/Engine.h"
#include "Wav.h"
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <sstream>
#include <string>
int main (int argc, char** argv)
{
    if (argc < 5) return 1; std::ifstream f (argv[1], std::ios::binary); const std::vector<char> data ((std::istreambuf_iterator<char> (f)), {}); tf::Stats stats; tg::Engine e (stats, data.data(), data.size()); tg::Controls c; c.people = 1; c.spread = 0; c.vibrato = 0; c.wander = 0;
    double rate = 48000, hold = 1e9, secs = atof (argv[3]); float vel = 0.7f; std::vector<std::array<float, 3>> path; bool live = false; std::vector<int> keys; { std::istringstream q (argv[4]); std::string k; while (std::getline (q, k, '+')) keys.push_back (atoi (k.c_str())); }
    for (int i = 5; i < argc; ++i)
    {
        const std::string a = argv[i]; const auto q = a.find ('='); const std::string n = a.substr (0, q), s = a.substr (q + 1); const float v = (float) atof (s.c_str());
        if (n == "x") c.across = v; if (n == "y") c.open = v; if (n == "size") c.size = v; if (n == "effort") c.effort = v; if (n == "breath") c.breath = v; if (n == "twang") c.twang = v; if (n == "vibrato") c.vibrato = v; if (n == "people") c.people = (int) v; if (n == "spread") c.spread = v; if (n == "body") c.body = (int) v; if (n == "wander") c.wander = v; if (n == "attack") c.attack = v;
        if (n == "rate") rate = v; if (n == "hold") hold = v; if (n == "vel") vel = v; if (n == "live") live = v > 0;
        if (n == "path") { std::istringstream z (s); std::string p; while (std::getline (z, p, ';')) { std::array<float, 3> t {}; std::sscanf (p.c_str(), "%f,%f,%f", &t[0], &t[1], &t[2]); path.push_back (t); } }
    }
    if (! e.prepare (rate, 512)) { std::printf ("no card: %s\n", tf::Gpu::lastError().c_str()); return 1; }
    tool::Sound s; s.resize ((size_t) (secs * rate)); double peak = 0, sum = 0; bool ok = true, off = false; for (int k : keys) e.note (0, k, vel); const double t0 = tf::nowMs();
    for (size_t i = 0; i + 512 <= s.size(); i += 512)
    {
        const double t = i / rate; if (! off && t > hold) { off = true; for (int k : keys) e.note (0, k, 0); }
        if (! path.empty()) { size_t k = 0; while (k + 1 < path.size() && path[k + 1][2] <= t) ++k; const auto a = path[k], b = path[std::min (k + 1, path.size() - 1)]; float u = b[2] > a[2] ? (float) (t - a[2]) / (b[2] - a[2]) : 0; u = std::clamp (u, 0.f, 1.f); u = u * u * (3 - 2 * u); c.across = a[0] + (b[0] - a[0]) * u; c.open = a[1] + (b[1] - a[1]) * u; }
        float* o[] = { s.l.data() + i, s.r.data() + i }; if (live) while (tf::nowMs() - t0 < t * 1000) Sleep (1);
        e.process (o, 512, ! live, c); for (int j = 0; j < 512; ++j) { ok = ok && std::isfinite (o[0][j]) && std::isfinite (o[1][j]); peak = std::max ({ peak, (double) std::abs (o[0][j]), (double) std::abs (o[1][j]) }); sum += o[0][j] * o[0][j] + o[1][j] * o[1][j]; }
    }
    std::vector<float> v; for (auto& r : stats.run) if (r > 0) v.push_back (r); std::sort (v.begin(), v.end());
    std::printf ("%s peak %.3f, loud %.1f dB, %d singers, card %.2f ms (worst %.2f) of every %.2f, %d late, %.1f times faster than real time\n", ok ? "ok  " : "NOT A NUMBER", peak, 10 * std::log10 (sum / (2.0 * s.size()) + 1e-20), e.sounding.load(), v.empty() ? 0.f : v[v.size() / 2], v.empty() ? 0.f : v.back(), stats.budget.load(), stats.late.load(), secs * 1000 / (tf::nowMs() - t0));
    tool::save (argv[2], s);
}
