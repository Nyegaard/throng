// What a throat does to the sound of the folds, without any folds: a click at the bottom, and what comes out between the lips. On the processor
//   Rings <folder with man.throat and woman.throat> <man|woman> <cell, mm> [mm:top:spare:dig ...]      (see narrow in Matched.h)
// dB in six bands against 200 to 1000 Hz, the mean of five sung vowels, and where the hollow above 3 kHz lies
#include "Matched.h"
#include <complex>
#include <sstream>
using namespace tf;
int main (int argc, char** argv)
{
    if (argc < 5) return 1; const std::string who = argv[2]; Shapes raw; if (! raw.load (std::string (argv[1]) + "/" + who + ".throat")) return 1; const double cell = std::atof (argv[3]);
    const Mix five[] { { { 'a', 1.f } }, { { 'e', 1.f } }, { { 'i', 1.f } }, { { 'o', 1.f } }, { { 'u', 1.f } } }; const double edge[7] { 1000, 2400, 2800, 3200, 3600, 4200, 5000 };
    std::vector<std::string> out ((size_t) argc); 
    for (int k = 4; k < argc; ++k)
    {
        float q[4] { 0, 26, 0, 0 }; { std::istringstream i (argv[k]); std::string a; for (int j = 0; j < 4 && std::getline (i, a, ':'); ++j) q[j] = (float) std::atof (a.c_str()); }
        Shapes s = raw; if (q[0] > 0 || q[3] > 0) narrow (s, q[0], q[1], q[2], q[3]); double sum[6] {}; std::string dips; std::vector<double> mean (1200, 0.0);
        for (auto& m : five)
        {
            Air air (s, cell); const auto w = air.build (m); air.set (*w, *w, *w, 0, 1); constexpr int N = 1 << 14; std::vector<double> x (N); for (int i = 0; i < N; ++i) x[(size_t) i] = air.step (i == 0 ? 1e-4 : 0) * std::exp (-3.0 * i / N);
            std::vector<double> db; for (double f = 200; f < 6200; f += 5) { std::complex<double> a = 0, r = 1; const auto t = std::polar (1.0, -2 * kPi * f / kRate); for (double v : x) { a += v * r; r *= t; } db.push_back (std::norm (a)); }     // flow out of the lips against flow in
            const auto level = [&] (double lo, double hi) { double e = 0; int n = 0; for (size_t i = 0; i < db.size(); ++i) if (const double f = 200 + 5.0 * (double) i; f >= lo && f < hi) { e += db[i] * std::pow (200 / f, 2); ++n; } return 10 * std::log10 (e / n); };
            const double low = level (200, 1000); for (int b = 0; b < 6; ++b) sum[b] += (level (edge[b], edge[b + 1]) - low) / 5; for (size_t i = 0; i < db.size(); ++i) mean[i] += 10 * std::log10 (db[i]) / 5;
            size_t deep = 560; double worst = 1e9; for (size_t i = 560; i < 1190; ++i) { double e = 0, n = 0; for (int j = -10; j <= 9; ++j) { e += db[i + (size_t) (j + 10) - 10]; ++n; } if (10 * std::log10 (e / n) < worst) { worst = 10 * std::log10 (e / n); deep = i; } } char t[40]; std::snprintf (t, 40, " %.0f", 200 + 5.0 * (double) deep); dips += t;
        }
        char line[300]; std::snprintf (line, 300, "%-16s %6.1f %6.1f %6.1f %6.1f %6.1f %6.1f   deepest at%s", argv[k], sum[0], sum[1], sum[2], sum[3], sum[4], sum[5], dips.c_str()); std::puts (line); std::fflush (stdout);
    }
    return 0;
}
