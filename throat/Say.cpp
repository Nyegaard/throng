// Consonants for the simulated throat: h, l, m, s, p, f, sh and both kinds of ch, sung into WAV files. Slow and exact, on the processor, like Sing.cpp.
//   Say <folder with the .throat files> <out folder> <scene> [scene ...]
// A consonant is never a sound of its own here, only something the mouth does: the lips close, the folds open, the tongue goes where it was in the scan.
// Pressure, hiss and bang come out of the air.
#include "Letters.h"
#include "../shared/Verb.h"
#include <chrono>
#include <cstring>
#include <functional>
#include <omp.h>
#include <random>
#include <sstream>
using namespace tf;

static double ease (double x) { x = std::clamp (x, 0.0, 1.0); return x * x * (3 - 2 * x); }
static double setting (const char* name, double otherwise) { const char* a = std::getenv (name); return a ? std::atof (a) : otherwise; }          // for trying things out

struct Track                                    // something that moves: values at moments, and smooth ways between them
{
    std::vector<std::pair<double, double>> k; double rest = 0;
    void add (std::initializer_list<std::pair<double, double>> more) { for (auto& m : more) { while (! k.empty() && k.back().first >= m.first) k.pop_back(); k.push_back (m); } }
    void stay (double t) { if (! k.empty()) add ({ { t, at (t) } }); }          // hold until here, so that the next move doesn't begin at the last one
    double at (double t) const { if (k.empty()) return rest; if (t <= k.front().first) return k.front().second; size_t i = 0; while (i + 1 < k.size() && k[i + 1].first <= t) ++i; if (i + 1 == k.size()) return k[i].second; return k[i].second + (k[i + 1].second - k[i].second) * ease ((t - k[i].first) / (k[i + 1].first - k[i].first)); }
};
struct Syllable { double at, length, midi; char first, vowel, last = 0; bool joined = true; char pre = 0; };                                                    // first and last: the consonants around the vowel (0: none, j: a short i). pre: one that hisses, before the first one (sch in schlaf). joined: on the same breath as the one before
struct Singer
{
    const Shapes* who = nullptr; bool woman = false; double size = 1, seconds = 4, effort = 0.5, pan = 0, vibrato = 30, late = 0, nudge = 0, quick = 1; unsigned seed = 1; std::vector<Syllable> words;
    double flow = 0;                            // instead of singing: a steady stream (m3/s), to compare with the measured mouths
    char hold = 0; bool whisper = false;        // one mouth of the scans all the way through, and folds that stand open
};

// What the parts of the mouth do for these words
struct Score
{
    std::vector<std::pair<double, Mix>> mouth; Track shut, velum, apart, voice, breath, hush; std::map<char, Track> tongue;                     // hush: how loud an s may be
    static Mix one (char c) { return Mix { { c, 1.f } }; }
    void go (double t, const Mix& m) { while (! mouth.empty() && mouth.back().first >= t) mouth.pop_back(); mouth.push_back ({ t, m }); }
    Mix at (double t) const
    {
        size_t i = 0; while (i + 1 < mouth.size() && mouth[i + 1].first <= t) ++i; Mix r; const double f = i + 1 < mouth.size() ? ease ((t - mouth[i].first) / (mouth[i + 1].first - mouth[i].first)) : 0;
        if (f < 1) for (auto& [c, a] : mouth[i].second) r[c] += (float) (a * (1 - f)); if (f > 0) for (auto& [c, a] : mouth[i + 1].second) r[c] += (float) (a * f); return r;
    }
    explicit Score (const Singer& who)
    {
        voice.rest = hush.rest = 1; if (who.whisper) { voice.rest = 0; apart.rest = 1; } const double cling = who.woman ? 0 : 0.045, in1 = who.woman ? 0.065 : 0.045, out1 = who.woman ? 0.045 : 0.03;          // his tongue has further to go than hers, so his l needs more time to be heard
        Mix before = one (who.words.empty() ? 'a' : who.words[0].vowel); mouth.push_back ({ -1, before }); double end = -1; Track& l = tongue['l']; const auto hisses = [] (char c) { return c && std::strchr ("sSfCx", c); };
        for (auto& w : who.words)
        {
            const double T = w.at + who.late, E = T + w.length, q = who.quick; Mix v = one (w.vowel); if (who.woman && w.vowel == 'E') { const float a = (float) setting ("EH", 0.45); v = Mix { { 'E', 1 - a }, { 'e', a } }; }          /* her "ae" is so open that even her own recording is heard as an a: sung, it leans towards her "eh" */ const bool cold = ! w.joined || end < 0; if (cold && end >= 0) { voice.stay (T - 0.2 * q); breath.stay (T - 0.28 * q); go (T - 0.28 * q, before); go (T - 0.2 * q, v); before = v; }            // T: where the vowel begins. All consonants come before it
            const double calm = std::strchr ("uiy", w.vowel) ? (who.woman ? 0.30 : 0.44) : 1;           // these vowels are softer than the others, and next to them the same s sticks out
            if (hisses (w.first)) hush.add ({ { T - 0.26 * q, calm } }); if (hisses (w.last)) hush.add ({ { E - 0.06, calm * 0.8 } });
            const double lead = w.pre ? (w.first == 'l' ? 0.1 + cling : 0.12) * q : 0;
            if (w.pre) { const double P = T - lead; go (P - 0.15 * q, before); hush.add ({ { P - 0.26 * q, 1 }, { P - 0.05 * q, 1 } }); tongue[w.pre].add ({ { P - 0.19 * q, 0 }, { P - 0.12 * q, 1 }, { P - 0.035 * q, 1 }, { P + 0.035 * q, 0 } }); apart.add ({ { P - 0.18 * q, 0 }, { P - 0.115 * q, 1 }, { P - 0.06 * q, 1 }, { P - 0.005 * q, 0 } }); voice.add ({ { P - 0.17 * q, cold ? 0 : 1 }, { P - 0.125 * q, 0 }, { P - 0.02 * q, 0 }, { P + 0.02 * q, 1 } }); }
            switch (w.first)
            {
                case 'h': go (T - 0.15 * q, before); go (T - 0.05 * q, v); apart.add ({ { T - 0.14 * q, 0 }, { T - 0.075 * q, 0.5 }, { T - 0.04 * q, 0.5 }, { T + 0.025 * q, 0 } }); voice.add ({ { T - 0.13 * q, cold ? 0 : 1 }, { T - 0.08 * q, 0 }, { T - 0.02 * q, 0 }, { T + 0.035 * q, 1 } }); break;
                case 'l': go (T - 0.12 * q, before); go (T + 0.03 * q, v); l.add ({ { T - (0.065 + in1) * q - cling, 0 }, { T - 0.065 * q - cling, 1 }, { T - 0.015 * q, 1 }, { T + out1 * q, 0 } }); break;
                case 'm': go (T - 0.13 * q, before); go (T - 0.01 * q, v); shut.add ({ { T - 0.14 * q, 0 }, { T - 0.085 * q, 1 }, { T - 0.02 * q, 1 }, { T + 0.025 * q, 0 } }); velum.add ({ { T - 0.19 * q, 0 }, { T - 0.09 * q, 1 }, { T - 0.02 * q, 1 }, { T + 0.06 * q, 0 } }); break;
                case 's': case 'S': case 'f': case 'C': case 'x': go (T - 0.15 * q, before); go (T, v); tongue[w.first].add ({ { T - 0.19 * q, 0 }, { T - 0.12 * q, 1 }, { T - 0.035 * q, 1 }, { T + 0.035 * q, 0 } }); apart.add ({ { T - 0.18 * q, 0 }, { T - 0.115 * q, 1 }, { T - 0.06 * q, 1 }, { T - 0.005 * q, 0 } }); voice.add ({ { T - 0.17 * q, cold ? 0 : 1 }, { T - 0.125 * q, 0 }, { T - 0.02 * q, 0 }, { T + 0.02 * q, 1 } }); break;
                case 'p': go (T - 0.15 * q, before); go (T - 0.05 * q, v); shut.add ({ { T - 0.165 * q, 0 }, { T - 0.125 * q, 1 }, { T - 0.05, 1 }, { T - 0.022, 0 } }); apart.add ({ { T - 0.12 * q, 0 }, { T - 0.07, 1 }, { T - 0.045, 1 }, { T - 0.002, 0 } }); voice.add ({ { T - 0.15 * q, cold ? 0 : 1 }, { T - 0.12 * q, 0 }, { T - 0.02, 0 }, { T + 0.018, 1 } }); break;
                case 'j': go (T - 0.12 * q, before); go (T - 0.05 * q, one ('i')); go (T - 0.02 * q, one ('i')); go (T + 0.08 * q, v); break;
                default: go (T - 0.06, before); go (T + 0.06, v); break;
            }
            // the breath starts with the first consonant, not with the vowel
            const double early = w.first == 'h' ? 0.13 : w.first == 'l' ? 0.11 + cling : w.first == 'm' ? 0.17 : hisses (w.first) ? 0.17 : w.first == 'p' ? 0.12 : 0.05, soon = w.pre ? lead + 0.17 : early;
            if (cold) { breath.add ({ { T - soon * q - 0.03, 0 }, { T - soon * q + 0.05, 1 } }); if (! w.pre)
                {
                // after a rest the mouth is ready before the breath comes
                if (w.first == 'l') l.add ({ { T - 0.2 * q - cling, 0 }, { T - 0.145 * q - cling, 1 }, { T - 0.015 * q, 1 }, { T + 0.045 * q, 0 } }); if (hisses (w.first)) tongue[w.first].add ({ { T - 0.26 * q, 0 }, { T - 0.2 * q, 1 }, { T - 0.035 * q, 1 }, { T + 0.035 * q, 0 } });
                if (w.first == 'm') { shut.add ({ { T - 0.26 * q, 0 }, { T - 0.2 * q, 1 }, { T - 0.02 * q, 1 }, { T + 0.025 * q, 0 } }); velum.add ({ { T - 0.26 * q, 0 }, { T - 0.2 * q, 1 }, { T - 0.02 * q, 1 }, { T + 0.06 * q, 0 } }); } if (w.first == 'p') shut.add ({ { T - 0.21 * q, 0 }, { T - 0.16 * q, 1 }, { T - 0.05, 1 }, { T - 0.022, 0 } }); }
            }
            else breath.add ({ { T - 0.05, 1 } });
            if (hisses (w.last)) { const double on = w.last == 's' ? 0 : 0.06; tongue[w.last].add ({ { E - 0.06, 0 }, { E + 0.015, 1 }, { E + 0.13 + on, 1 }, { E + 0.26 + on, 0 } }); apart.add ({ { E - 0.06, 0 }, { E + 0.01, 1 }, { E + 0.13 + on, 1 }, { E + 0.35 + on, 0 } }); voice.add ({ { E - 0.05, 1 }, { E, 0 }, { E + 0.3 + on, 0 }, { E + 0.35 + on, 1 } }); breath.add ({ { E + 0.03 + on, 1 }, { E + 0.15 + on, 0 } }); }
            else breath.add ({ { E - 0.03, 1 }, { E + 0.13, 0 } });
            before = v; end = E;
        }
    }
};

struct Heard { std::vector<float> x; std::vector<std::array<float, 6>> log; };                                                                     // log, every ms: pressure above the folds, flow through the folds, area and speed at the narrowest place, speed between the lips, share of the nose
static void soften (std::vector<float>& x) { static const double top = setting ("TOP", 0.6); double a = 0, b = 0; const double k = 1 - std::exp (-2 * kPi * 4500 / 48000); for (auto& v : x) { a += (v - a) * k; b += (a - b) * k; v = (float) (b + top * (v - b)); } }          // as in Sing.cpp: skin and folds are softer than they are here

// The puff of a p is a thump far below any note, as when someone pops into a microphone. Cut it off as one does there: 60 Hz, 24 dB an octave
static void unpop (std::vector<float>& x)
{
    for (const double q : { 0.5412, 1.3066 }) { const double w = 2 * kPi * 60 / 48000, c = std::cos (w), al = std::sin (w) / (2 * q), a0 = 1 + al, b0 = (1 + c) / 2 / a0, b1 = -2 * b0, a1 = -2 * c / a0, a2 = (1 - al) / a0; double x1 = 0, x2 = 0, y1 = 0, y2 = 0; for (auto& v : x) { const double y = b0 * v + b1 * x1 + b0 * x2 - a1 * y1 - a2 * y2; x2 = x1; x1 = v; y2 = y1; y1 = y; v = (float) y; } }
}

static Heard say (const Singer& v)
{
    static const double coarse = setting ("COARSE", 1), loudS = setting ("HISS", 1), loudH = setting ("ASPIRE", 0.055), loudP = setting ("LIPS", 0.3), wide = setting ("APART", 1.0);
    const double cell = coarse * kSpeed / kRate / 0.577 * 1000 / v.size; Air air (*v.who, cell); air.speech = true; air.port = v.woman ? Spot { 0, -12, 57 } : Spot { 0, 0, 88 }; air.seed (v.seed); air.hiss.loud = 1;          /* sung, an s is louder than the printed mouths were: set by hand and by a listener's ears, which found 12 dB under an "a" too loud, and 15 still */ Air::lipHiss = loudP; Air::noseRub = 1 - setting ("NOSELOSS", 0.0015); const double port = setting ("PORT", 1.2);
    const Score score (v); const auto loudest = [&] (double t) { const Shapes::Held* r = nullptr; double most = 0; if (v.hold) { const auto q = v.who->held.find (v.hold); return q == v.who->held.end() ? r : &q->second; } for (auto& [c, q] : score.tongue) if (const double a = q.at (t); a > most) if (const auto w = v.who->held.find (c); w != v.who->held.end()) { most = a; r = &w->second; } return r; };
    const int64_t steps = (int64_t) (v.seconds * kRate); std::vector<float> lips ((size_t) steps + 1); Heard r;
    _mm_setcsr (_mm_getcsr() | 0x8040); std::mt19937 dice (v.seed); std::normal_distribution<float> bell; std::uniform_real_distribution<double> flat (0, 1); double drift[5], turn[5] { 0.31, 0.83, 1.9, 3.3, 6.7 }; for (auto& d : drift) d = flat (dice) * 2 * kPi;
    const auto stray = [&] (double t, int off) { double s = 0; for (int k = 0; k < 5; ++k) s += std::sin (2 * kPi * turn[k] * t * (1 + 0.07 * off) + drift[k] * (1 + off)) / (1 + 0.6 * k); return s * 0.5; };
    const float firm = v.woman ? 1.f : (float) setting ("FIRM", 1.5); const auto pose = [&] (double t) { Pose p { score.at (t), (float) score.shut.at (t) }; if (v.hold) { p.tongue[v.hold] = 1; p.whole = 1; } for (auto& [c, q] : score.tongue) if (const double a = q.at (t); a > 1e-3) { p.tongue[c] = (float) a * (c == 'l' ? firm : 1.f); if (c == 'x' || c == 'C' || c == 'S') p.whole = 1; }          /* these take the whole tongue, not just its tip */ for (auto i = p.mix.begin(); i != p.mix.end();) { i->second = std::round (i->second * 4096) / 4096; i = i->second <= 0 ? p.mix.erase (i) : std::next (i); } return p; }; Pose last = pose (0); auto now = air.build (last), then = now, later = now; bool still = false; constexpr int kPiece = 24, kTable = 960; int builds = 0;
    double phase = flat (dice), flow = 0, before = 0, wob = flat (dice), rough = 0, rough2 = 0, sigh = 0, cycle = 1, push = 0, much = 0, open = 0, f0 = 110, folds = 0; Lungs pair; pair.zip = setting ("ZIP", v.woman ? 0.9 : 0.5); pair.skew = setting ("SKEW", v.woman ? 0.25 : 0.75); pair.lag = setting ("LAG", 1); const double chink = setting ("BEHIND", v.woman ? 0.3 : 0.16) * 1e-3;  if (v.woman) { pair.length = 10e-3; pair.swing = 0.75e-3; pair.thick = 2e-3; } const double gapWide = wide * 1e-3 * (v.woman ? 0.85 : 1);
    for (int64_t s = 0; s < steps; ++s)
    {
        const double t = (double) s / kRate;
        if (s % kTable == 0) { const Pose m = pose (t + kTable / kRate); now = then; then = later; if (! (m == last)) { later = air.build (m); last = m; ++builds; } }
        if (s % 4 == 0 && (now != later || now != then || ! still)) { still = now == then && then == later; air.set (*now, *then, *later, (float) (s % kTable) / kTable, v.size); }
        if (s % kPiece == 0 && v.flow <= 0)
        {
            double midi = v.words[0].midi, since = 0, left = 0; for (size_t k = 0; k < v.words.size(); ++k) { const auto& q = v.words[k]; const double at = q.at + v.late; if (t < at - (q.joined ? 0.07 : 0.24)) break; midi = k && q.joined ? v.words[k - 1].midi + (q.midi - v.words[k - 1].midi) * ease ((t - at + 0.07) / 0.11) : q.midi; since = t - at; left = at + q.length - t; }
            wob += (5.3 + 0.35 * stray (t, 3)) * kPiece / kRate; const double shake = v.vibrato * ease ((since - 0.35) / 0.7) * ease (left / 0.25); f0 = 440 * std::pow (2.0, (midi - 69) / 12 + (v.nudge + 6 * stray (t, 0) + shake * std::sin (2 * kPi * wob)) / 1200);
            const double breath = score.breath.at (t), voice = score.voice.at (t), apart = score.apart.at (t), e = std::clamp (v.effort + 0.05 * stray (t, 1) + 0.015 * std::sin (2 * kPi * wob), 0.05, 1.0), octave = std::log2 (f0 / 220);
            push = (350 + 900 * e) * breath * (v.woman ? 0.9 : 1); much = std::pow (breath, 0.7) * voice * (0.65 + 0.7 * e) * std::pow (2.0, -0.35 * octave); open = (0.02 + 0.10 * (1 - e)) * 1e-3 + (1 - breath) * (1 - apart) * 0.35e-3 + apart * gapWide; pair.steady = std::min (1.0, apart * 4); air.velumOpen = port * score.velum.at (t); if (const Shapes::Held* c = loudest (t)) { air.hiss.loud = loudS * c->sung * score.hush.at (t); air.hiss.low = setting ("LOW", c->low); air.hiss.high = setting ("HIGH", c->high); }
        }
        if (v.flow > 0) flow = v.flow * ease (t / 0.15);
        else
        {
            phase += f0 / kRate * cycle; if (phase >= 1) { phase -= 1; cycle = 1 + 0.0022 * bell (dice); }
            const double re = 2 * std::abs (pair.flow) / (pair.length * 1.6e-5), storm = std::max (0.0, re * re - 1500.0 * 1500.0); rough += (bell (dice) - rough) * 0.18; rough2 += (rough - rough2) * 0.02; pair.apart = open; pair.behind = chink + open;
            // folds that stand open: a wide jet, so a dark noise
            const double wideOpen = pair.steady, A = std::max (pair.gap, 1e-6), fast = std::abs (pair.flow) / A, d = 2 * A / pair.length; sigh += (bell (dice) - sigh) * (1 - std::exp (-2 * kPi * std::clamp (0.1 * fast / d, 100.0, 8000.0) / kRate));
            flow = pair.step (phase, much, push, air.pressure(), air.resist(), 2.5e-6 * (1 - wideOpen) * storm * (rough - rough2) + loudH * wideOpen * 0.5 * kDense * fast * fast * std::sqrt (kRate / 2 * d / std::max (fast, 1.0)) * sigh);
        }
        folds += (air.pressure() - folds) * 0.002; const double q = air.step (flow); lips[(size_t) s] = (float) ((q - before) * kRate * kDense / (4 * kPi)); before = q;
        if (s % 192 == 0) r.log.push_back ({ (float) folds, (float) (flow * 1e6), (float) (air.narrow * cell * cell * v.size * v.size), (float) air.throughSpeed, (float) air.lipSpeed, (float) (air.noseOut * 1e6) });
    }
    constexpr int half = 96; static const auto fir = [] { std::array<double, 2 * half + 1> w; double all = 0; for (int k = -half; k <= half; ++k) { const double x = k * 2 * 21500 / kRate, a = k ? std::sin (kPi * x) / (kPi * x) : 1, u = (double) k / (half + 1); w[(size_t) (k + half)] = a * (0.42 + 0.5 * std::cos (kPi * u) + 0.08 * std::cos (2 * kPi * u)); all += w[(size_t) (k + half)]; } for (auto& x : w) x /= all; return w; }();
    r.x.resize ((size_t) (steps / 4)); for (size_t i = 0; i < r.x.size(); ++i) { double a = 0; for (int k = -half; k <= half; ++k) { const int64_t j = (int64_t) i * 4 + k; if (j >= 0 && j < steps) a += fir[(size_t) (k + half)] * lips[(size_t) j]; } r.x[i] = (float) a; }
    std::printf ("  %zu cells, %d mouths\n", air.cells(), builds); return r;
}

static void write (const std::string& path, std::vector<float> l, std::vector<float> r, double db)          // db 1: a hundredth of the Pa at 1 m
{
    double top = 0, most = 0, g = 0.01; if (db < 1) { const size_t w = 19200; for (size_t i = 0; i + w <= l.size(); i += w / 4) { double a = 0; for (size_t k = i; k < i + w; ++k) a += l[k] * l[k] + r[k] * r[k]; most = std::max (most, a / (2.0 * w)); } g = std::pow (10.0, db / 20) / std::sqrt (most + 1e-30); } for (auto* v : { &l, &r }) for (auto& x : *v) { x = (float) (x * g); top = std::max (top, (double) std::abs (x)); } if (top > 0.95) for (auto* v : { &l, &r }) for (auto& x : *v) x = (float) (x * 0.95 / top);
    std::ofstream f (path, std::ios::binary); const uint32_t bytes = (uint32_t) l.size() * 6; const auto u32 = [&] (uint32_t x) { f.write ((char*) &x, 4); }; const auto u16 = [&] (uint16_t x) { f.write ((char*) &x, 2); }; f << "RIFF"; u32 (36 + bytes); f << "WAVEfmt "; u32 (16); u16 (1); u16 (2); u32 (48000); u32 (288000); u16 (6); u16 (24); f << "data"; u32 (bytes);
    for (size_t i = 0; i < l.size(); ++i) for (float x : { l[i], r[i] }) { const int v = (int) std::lround (std::clamp (x, -1.f, 1.f) * 8388607.f); f.write ((char*) &v, 3); }
    std::printf ("%s: %.1f s, peak %.3f before levelling\n", path.c_str(), (double) l.size() / 48000, top / g);
}

int main (int argc, char** argv)
{
    Air::kSoak = (float) setting ("SOAK", Air::kSoak); Air::kWeight = (float) setting ("WEIGHT", Air::kWeight); Air::kRub = (float) setting ("RUB", Air::kRub); Air::kPinch = (float) setting ("PINCH", Air::kPinch);
    if (argc < 4) return 1; const std::string in = argv[1], out = argv[2]; Shapes man, woman; if (! man.load (in + "/man.throat") || ! woman.load (in + "/woman.throat")) { std::printf ("no shapes\n"); return 1; }
    if (! std::getenv ("SCANS") && std::string (argv[3]) != "mixes") { match (man, false); match (woman, true); } if (const char* q = std::getenv ("NARROW")) { narrow (man, (float) std::atof (q)); narrow (woman, (float) std::atof (q)); }          // SCANS=1: the vowels as they were scanned
    held (man, false); held (woman, true);
    std::map<std::string, std::function<void()>> scenes; const auto logged = [&] (const std::string& name, const Heard& h) { std::ofstream f (out + "/" + name + ".txt"); f << "ms pressure_Pa folds_ml/s narrow_mm2 speed_m/s lips_m/s nose_ml/s\n"; for (size_t i = 0; i < h.log.size(); ++i) { f << i; for (float x : h.log[i]) f << ' ' << x; f << '\n'; } };
    const auto solo = [&] (const std::string& name, const Singer& v, float wet) { const auto t0 = std::chrono::steady_clock::now(); Heard h = say (v); logged (name, h); soften (h.x); unpop (h.x); auto l = h.x, r = h.x; if (wet > 0) { l.resize (l.size() + 72000, 0.f); r = l; Verb verb; verb.prepare (48000); for (size_t i = 0; i < l.size(); i += 512) verb.run (&l[i], &r[i], (int) std::min<size_t> (512, l.size() - i), wet, 2.2f, 0.45f); } write (out + "/" + name + ".wav", l, r, -17); std::printf ("  %.0f s to make\n", std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count()); };
    // a steady stream through a held mouth, as the people in Dresden blew through their printed ones: the same flow, and what does it hiss like?
    struct Blown { const char* name; bool lady; char c; double flow; }; static const Blown blown[] { { "man-09", false, 'l', 1.602e-3 }, { "man-10", false, 'f', 1.195e-3 }, { "man-11", false, 's', 0.673e-3 }, { "man-12", false, 'S', 0.624e-3 }, { "man-13", false, 'C', 0.702e-3 }, { "man-14", false, 'x', 1.599e-3 },
        { "woman-09", true, 'l', 0.809e-3 }, { "woman-10", true, 'f', 0.625e-3 }, { "woman-11", true, 's', 0.403e-3 }, { "woman-12", true, 'S', 0.454e-3 }, { "woman-13", true, 'C', 0.952e-3 }, { "woman-14", true, 'x', 0.431e-3 } };
    if (const char* j = std::getenv ("JETS")) for (auto* w : { &man, &woman }) for (auto& [c, q] : w->held) std::sscanf (j, "%lf,%lf,%lf,%lf", &q.jet[0], &q.jet[1], &q.jet[2], &q.jet[3]);
    for (auto* w : { &man, &woman }) for (auto& [c, q] : w->held) if (const char* j = std::getenv ((std::string (w == &man ? "MAN_" : "WOMAN_") + (c == 'S' ? "SH" : std::string (1, c))).c_str())) std::sscanf (j, "%lf,%lf,%lf,%lf,%lf,%lf,%lf,%lf", &q.tight, &q.jet[0], &q.jet[1], &q.jet[2], &q.jet[3], &q.low, &q.high, &q.sung);
    if (std::getenv ("TIGHT")) for (auto* w : { &man, &woman }) for (auto& [c, q] : w->held) q.tight = setting ("TIGHT", 1);
    for (const Blown& b : blown) if ((b.lady ? woman : man).all.count (b.c)) scenes[std::string ("blow-") + b.name] = [&, b] { Singer v; v.who = b.lady ? &woman : &man; v.woman = b.lady; v.hold = b.c; v.flow = b.flow; v.seconds = 0.6; const Heard h = say (v); logged (std::string ("blow-") + b.name, h); write (out + "/blow-" + b.name + ".wav", h.x, h.x, 1); };
    // everything the two people held for their recordings, at the pitch they had there: held-man-01 to held-woman-22, numbered as in the data set. And `ring`: what the mouth alone does to a click at the folds, to lay next to what was measured on the printed mouths
    static const char order[] = "aeiouE2ylfsSCxA3IOUY9@"; for (const bool lady : { false, true }) for (int k = 0; k < 22; ++k)
    {
        const char c = order[k]; const Shapes& who = lady ? woman : man; if (! who.all.count (c)) continue; char tail[24]; std::snprintf (tail, sizeof tail, "%s-%02d", lady ? "woman" : "man", k + 1); const std::string name = tail;
        scenes["held-" + name] = [&, lady, c, k, name] { Singer v; v.who = lady ? &woman : &man; v.woman = lady; v.vibrato = 0; v.seconds = 0.75; const double hz = lady ? (k < 14 ? 209 : 219) : (k < 14 ? 136 : 117); v.whisper = k > 8 && k < 14; if (k > 7 && k < 14) v.hold = c; v.words = { { 0.05, 0.9, 69 + 12 * std::log2 (hz / 440), ' ', c, 0, false } }; Heard h = say (v); logged ("held-" + name, h); soften (h.x); unpop (h.x); write (out + "/held-" + name + ".wav", h.x, h.x, 1); };
        scenes["ring-" + name] = [&, lady, c, name] { const double cell = setting ("COARSE", 1) * kSpeed / kRate / 0.577 * 1000; Air air (lady ? woman : man, cell); air.speech = true; air.port = lady ? Spot { 0, -12, 57 } : Spot { 0, 0, 88 }; const auto w = air.build (Mix { { c, 1.f } }); air.set (*w, *w, *w, 0, 1); std::ofstream f (out + "/ring-" + name + ".f32", std::ios::binary); for (int i = 0; i < 24576; ++i) { const float q = (float) (1e6 * air.step (i ? 0 : 1e-6)); f.write ((const char*) &q, 4); } };
    }
    // Say <shapes> <out folder> mixes <file>: the ring of any mixture. One a line: name, man or woman, then a:0.8 o:0.2 ... and maybe shut:0.1
    if (std::string (argv[3]) == "mixes" && argc > 4)
    {
        struct Job { std::string name; bool lady = false; Pose p; }; std::vector<Job> jobs; std::ifstream list (argv[4]); std::string line; while (std::getline (list, line)) { std::istringstream q (line); Job j; std::string who, a; if (! (q >> j.name >> who)) continue; j.lady = who == "woman"; while (q >> a) { const float x = (float) std::atof (a.substr (a.rfind (':') + 1).c_str()); if (a.rfind ("shut:", 0) == 0) j.p.shut = x; else j.p.mix[a[0]] += x; } jobs.push_back (j); }
        omp_set_max_active_levels (1);
        #pragma omp parallel for schedule(dynamic, 1)
        for (int k = 0; k < (int) jobs.size(); ++k) { const auto& j = jobs[(size_t) k]; Air air (j.lady ? woman : man, kSpeed / kRate / 0.577 * 1000); air.speech = true; air.port = j.lady ? Spot { 0, -12, 57 } : Spot { 0, 0, 88 }; const auto w = air.build (j.p); air.set (*w, *w, *w, 0, 1); std::vector<float> x (12288); for (size_t i = 0; i < x.size(); ++i) x[i] = (float) (1e6 * air.step (i ? 0 : 1e-6)); std::ofstream f (out + "/" + j.name + ".f32", std::ios::binary); f.write ((const char*) x.data(), (std::streamsize) (x.size() * 4)); }
        return 0;
    }
    // ha la ma sa pa, and the same between other vowels
    static const int tune[5] { 0, 2, 4, 2, 0 }; const auto row = [&] (bool lady, const char* vowels, double low) { Singer v; v.who = lady ? &woman : &man; v.woman = lady; v.seconds = 5.2; v.vibrato = 22; int k = 0; for (const char c : std::string ("hlmsp")) { v.words.push_back ({ 0.3 + 0.95 * k, 0.62, low + tune[k], c, vowels[k % std::strlen (vowels)], 0, false }); ++k; } return v; };
    scenes["row-man"] = [&] { solo ("row-man", row (false, "a", 48), 0); }; scenes["row-woman"] = [&] { solo ("row-woman", row (true, "a", 60), 0); };
    const auto joined = [&] (bool lady, double low) { Singer v; v.who = lady ? &woman : &man; v.woman = lady; v.seconds = 4.4; v.vibrato = 15; int k = 0; for (const char c : std::string (" hlmsp")) { v.words.push_back ({ 0.2 + 0.62 * k, k == 5 ? 0.9 : 0.62, low, c, "aaaaaa"[k], 0, k > 0 }); ++k; } return v; };
    scenes["joined-man"] = [&] { solo ("joined-man", joined (false, 48), 0); }; scenes["joined-woman"] = [&] { solo ("joined-woman", joined (true, 60), 0); };
    // Latin with only these consonants in it: halleluia, pie Iesu, mea salus. The tune and the chords are our own
    struct Sung { char first, vowel, last; bool joined; double length; int keys[4]; }; static const Sung text[] { { 'h', 'a', 0, false, 0.75, { 41, 57, 60, 65 } }, { 'l', 'E', 0, true, 0.75, { 40, 55, 60, 67 } }, { 'l', 'u', 0, true, 0.95, { 41, 53, 60, 69 } }, { 'j', 'a', 0, true, 0.95, { 48, 55, 64, 67 } },
        { 'p', 'i', 0, false, 0.65, { 46, 53, 62, 65 } }, { ' ', 'E', 0, true, 0.6, { 45, 52, 60, 64 } }, { 'j', 'E', 0, true, 0.75, { 43, 58, 62, 65 } }, { 's', 'u', 0, true, 1.15, { 38, 53, 57, 62 } }, { 'm', 'E', 0, false, 0.65, { 45, 53, 57, 60 } }, { ' ', 'a', 0, true, 0.65, { 46, 53, 58, 62 } }, { 's', 'a', 0, true, 0.95, { 48, 55, 60, 64 } }, { 'l', 'u', 's', true, 1.35, { 41, 57, 60, 65 } } };
    const auto phrase = [&] (Singer v, int part, int up) { double at = 0.3; for (auto& q : text) { if (! q.joined && at > 1) at += 0.42; v.words.push_back ({ at, q.length, (double) q.keys[part] + up, q.first, q.vowel, q.last, q.joined }); at += q.length; } v.seconds = at + 0.6; return v; };
    scenes["phrase-man"] = [&] { Singer v; v.who = &man; v.vibrato = 28; solo ("phrase-man", phrase (v, 3, -12), 0.16f); }; scenes["phrase-woman"] = [&] { Singer v; v.who = &woman; v.woman = true; v.vibrato = 28; solo ("phrase-woman", phrase (v, 3, 0), 0.16f); };
    // German with the other hissing letters in it: "Ach, lass mich, ich schlafe". The tune is our own
    for (const bool lady : { false, true }) { const std::string name = lady ? "german-woman" : "german-man"; scenes[name] = [&, lady, name] { Singer v; v.who = lady ? &woman : &man; v.woman = lady; v.vibrato = 24; const double k = lady ? 62 : 50; v.words = { { 0.4, 0.9, k + 7, ' ', 'A', 'x', false }, { 2.1, 0.85, k + 5, 'l', 'A', 0, false }, { 2.95, 0.7, k + 3, 'm', 'I', 'C', true, 's' }, { 4.3, 0.5, k + 2, ' ', 'I', 'C', false }, { 5.6, 1.15, k + 3, 'l', 'a', 0, false, 'S' }, { 6.75, 1.1, k, 'f', '@', 0, true } }; v.seconds = 8.3; solo (name, v, 0.16f); }; }
    // fa scha chi cha, and the same again between vowels
    for (const bool lady : { false, true }) { const std::string name = lady ? "more-woman" : "more-man"; scenes[name] = [&, lady, name] { Singer v; v.who = lady ? &woman : &man; v.woman = lady; v.vibrato = 15; const double k = lady ? 60 : 48; int j = 0; for (const char* q : { "fa", "Sa", "sa", "CI", "xa" }) { v.words.push_back ({ 0.35 + 0.62 * j, 0.62, k, q[0], q[1], 0, j > 0 }); ++j; } v.seconds = 3.9; solo (name, v, 0); }; }
    // is the way out open everywhere between any two vowels? Its narrowest place, mm2
    scenes["ways"] = [&]
    {
        const std::string v = "aeiouE2yA3IOUY9@"; for (const bool lady : { false, true }) { const Shapes& who = lady ? woman : man; const double cell = kSpeed / kRate / 0.577 * 1000; std::vector<std::pair<double, std::string>> all; for (size_t a = 0; a < v.size(); ++a) for (size_t b = a; b < v.size(); ++b) for (int f = 0; f <= (a == b ? 0 : 4); f += 2) if (a == b || f == 2) all.push_back ({ 0, std::string (1, v[a]) + v[b] });
            #pragma omp parallel for schedule(dynamic, 1)
            for (int i = 0; i < (int) all.size(); ++i) { auto& q = all[(size_t) i]; Air air (who, cell); air.speech = true; Pose p; p.mix[q.second[0]] = 0.5f; p.mix[q.second[1]] += 0.5f; auto w = air.build (p); air.squeeze (*w, 1); q.first = w->narrow * cell * cell; }
            std::sort (all.begin(), all.end()); std::printf ("%s, narrowest:", lady ? "woman" : "man"); for (size_t i = 0; i < 12; ++i) std::printf (" %s %.0f", all[i].second.c_str(), all[i].first); std::printf (" mm2; the vowels themselves:"); for (auto& q : all) if (q.second[0] == q.second[1]) std::printf (" %c %.0f", q.second[0], q.first); std::printf ("\n"); }
    };
    // a short piece with the places that are hard: l after e and u, a rest between two vowels, m between two vowels
    for (const bool lady : { false, true }) { const std::string name = lady ? "bit-woman" : "bit-man"; scenes[name] = [&, lady, name] { Singer v; v.who = lady ? &woman : &man; v.woman = lady; v.vibrato = 20; const double k = lady ? 62 : 50; v.words = { { 0.2, 0.45, k, 'l', 'E', 0, false }, { 0.65, 0.5, k + 2, 'l', 'u' }, { 1.15, 0.6, k, 's', 'u' }, { 2.17, 0.45, k - 2, 'm', 'E', 0, false }, { 2.62, 0.45, k, 'm', 'u' }, { 3.07, 0.5, k, 'm', 'E' } }; v.seconds = 3.9; solo (name, v, 0); }; }
    // four vowels next to each other, to compare the tone with that of real singers
    for (const bool lady : { false, true }) { const std::string name = lady ? "vow-woman" : "vow-man"; scenes[name] = [&, lady, name] { Singer v; v.who = lady ? &woman : &man; v.woman = lady; v.vibrato = 0; const double k = lady ? 62 : 50; for (int j = 0; j < 4; ++j) v.words.push_back ({ 0.1 + 0.42 * j, 0.42, k, ' ', "aEiu"[j], 0, j > 0 }); v.seconds = 1.8; solo (name, v, 0); }; }
    // do the lips really close, whatever the mouth behind them does? Prints what is left open, mm2
    scenes["lips"] = [&]
    {
        for (const Shapes* who : { &man, &woman }) for (const double size : { 1.0, 0.95, 1.08 })
        {
            const double cell = kSpeed / kRate / 0.577 * 1000 / size; Air air (*who, cell); air.speech = true; double worst = 0; std::string where; int open = 0, all = 0; const std::string v = "aEiou"; for (size_t a = 0; a < v.size(); ++a) for (size_t b = a + 1; b < v.size(); ++b) for (int f = 0; f <= 8; ++f) { Pose p; p.shut = 1; if (f < 8) p.mix[v[a]] = 1 - f / 8.f; if (f) p.mix[v[b]] = f / 8.f; const auto w = air.build (p); double left = 0; for (float x : w->lip) left += x; left *= cell * cell; ++all; if (left > 0.01) ++open; if (left > worst) { worst = left; where = std::string (1, v[a]) + " to " + v[b] + " at " + std::to_string (f) + "/8"; } }
            std::printf ("%s, size %.2f: %d of %d leak, worst %.2f mm2 (%s)\n", who == &man ? "man" : "woman", size, open, all, worst, where.c_str());
        }
    };
    scenes["choir"] = [&]
    {
        const double sizes[4] { 1.08, 0.95, 1.03, 0.95 }, level[4] { 1.0, 0.85, 0.8, 0.8 }; std::vector<Singer> all; std::mt19937 dice2 (11); std::uniform_real_distribution<double> flat (-1, 1);
        for (int part = 0; part < 4; ++part) for (int k = 0; k < 2; ++k) { Singer v; v.woman = part > 1; v.who = v.woman ? &woman : &man; v.seed = (unsigned) (part * 10 + k + 1); v.size = sizes[part] * (1 + 0.05 * (k - 0.5) + 0.01 * flat (dice2)); v.late = 0.012 * (1 + flat (dice2)); v.nudge = 6 * flat (dice2); v.vibrato = 16 + 8 * flat (dice2); v.effort = 0.45 + 0.06 * flat (dice2); v.pan = (k ? 1 : -1) * (0.25 + 0.4 * std::abs (flat (dice2))); all.push_back (phrase (v, part, 0)); }
        std::vector<Heard> made (all.size());
        #pragma omp parallel for schedule(dynamic, 1)
        for (int i = 0; i < (int) all.size(); ++i) { made[(size_t) i] = say (all[(size_t) i]); soften (made[(size_t) i].x); unpop (made[(size_t) i].x); }
        std::vector<float> l (made[0].x.size() + 48000 * 3, 0.f), r = l; for (size_t i = 0; i < made.size(); ++i) { double e = 0; for (float x : made[i].x) e += x * x; const double g = level[i / 2] / std::sqrt (e / (double) made[i].x.size() + 1e-20), a = (all[i].pan + 1) * kPi / 4; for (size_t k = 0; k < made[i].x.size(); ++k) { l[k] += (float) (g * std::cos (a) * made[i].x[k]); r[k] += (float) (g * std::sin (a) * made[i].x[k]); } }
        Verb verb; verb.prepare (48000); for (size_t i = 0; i < l.size(); i += 512) verb.run (&l[i], &r[i], (int) std::min<size_t> (512, l.size() - i), 0.36f, 2.8f, 0.4f); write (out + "/choir.wav", l, r, -17);
    };
    std::vector<std::string> todo; for (int i = 3; i < argc; ++i) { const std::string a = argv[i]; for (auto& [n, f] : scenes) if (n == a || (a.back() == '*' && n.rfind (a.substr (0, a.size() - 1), 0) == 0)) todo.push_back (n); }
    omp_set_max_active_levels (1); if (todo.size() == 1) { scenes[todo[0]](); return 0; }
    #pragma omp parallel for schedule(dynamic, 1)
    for (int i = 0; i < (int) todo.size(); ++i) scenes[todo[(size_t) i]]();
}
