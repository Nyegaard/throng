// Throng singing words, by itself:
//   TgSay <throats.bin> <lines.tsv> <folder> [name=value ...]
// lines: name, who, effort, seconds, notes        (tabs). who: m or f, alone, no room, mono, side by side as in TgSing. A number: a choir of that many a note, in a hall, stereo
// notes: from,to,key[+key...],syllable;...        from and to are where the vowel begins and ends. Notes that touch are one breath. A key may have decimals when alone
// syllable: consonants (Letters.h: l m n N s S f C x h p t k b d g r R z v), a vowel (a e E i o O u y 2, as on the chart), consonants. "-": the vowel goes on. [.98:.6]: any spot on the chart, across and open. [.82:1|.86:.6]: his and hers. Such a word flows, as English does
// name=value: the numbers of Tune.h, for all lines. fact=s,f,5500,10000,3: her s only between so many Hz (- stays, 0 none) and 3 dB louder
#include "../throng/Engine.h"
#include "../shared/Verb.h"
#include "Wav.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <sstream>
#include <string>
namespace fs = std::filesystem;
struct Note { double from, to; std::vector<double> keys; tg::Syllable word; };
struct Line { std::string name; int people = 1; bool woman = false; float effort = 0.6f; double secs = 2; std::vector<Note> notes; tg::Shape trial {}; bool tries = false; std::vector<float> finish, start, stop; char stopOf = 0; bool stopEnds = false; };
static std::vector<std::string> cut (const std::string& s, char by) { std::vector<std::string> v; std::istringstream i (s); std::string a; while (std::getline (i, a, by)) v.push_back (a); return v; }
static void stop (const std::string& why) { std::fprintf (stderr, "%s\n", why.c_str()); std::exit (1); }

static tg::Syllable syllable (const std::string& s, float x, float y)
{
    static const std::string vowels = "aeEioOuy2"; static const float spots[9][2] { { 0.55f, 1 }, { 0.13f, 0.5f }, { 0, 1 }, { 0.14f, 0.27f }, { 1, 0.5f }, { 1, 1 }, { 1, 0 }, { 0.5f, 0 }, { 0.5f, 0.5f } };
    tg::Syllable w; w.x = x; w.y = y; int before = 0, after = 0; bool sung = false; for (size_t i = 0; i < s.size(); ++i) { const char q = s[i]; if (q == '[') { w.flows = true; w.x = (float) atof (s.c_str() + i + 1); const auto mid = s.find (':', i), end = s.find (']', i); if (mid == std::string::npos || end == std::string::npos) stop ("[across:open], not " + s); w.y = (float) atof (s.c_str() + mid + 1); w.hx = w.hy = -1; if (const auto her = s.find ('|', i); her != std::string::npos && her < end) { w.hx = (float) atof (s.c_str() + her + 1); w.hy = (float) atof (s.c_str() + s.find (':', her) + 1); } i = end; sung = true; } else if (const auto k = vowels.find (q); k != std::string::npos) { w.x = spots[k][0]; w.y = spots[k][1]; sung = true; } else if (q == '-') sung = true; else if (! sung && before < 4) w.on[before++] = q; else if (sung && after < 3) w.off[after++] = q; } return w;
}

int main (int argc, char** argv)
{
    if (argc < 4) stop ("TgSay <throats.bin> <lines.tsv> <folder> [name=value ...]");
    std::ifstream f (argv[1], std::ios::binary); const std::vector<char> data ((std::istreambuf_iterator<char> (f)), {}); std::vector<Line> lines; std::ifstream g (argv[2]); if (! g || data.empty()) stop ("cannot open the files"); std::string row;
    while (std::getline (g, row))
    {
        if (! row.empty() && row.back() == '\r') row.pop_back();
        if (row.empty() || row[0] == '#') continue;
        const auto c = cut (row, '\t'); if (c.size() < 5) stop ("five columns, not " + row); Line l; l.name = c[0]; l.woman = c[1] == "f"; l.people = c[1] == "m" || c[1] == "f" ? 0 : atoi (c[1].c_str()); l.effort = (float) atof (c[2].c_str()); l.secs = atof (c[3].c_str()); float x = 0.55f, y = 1; if (c.size() > 5) if (const auto v = cut (c[5], ','); v[0].rfind ("stop:", 0) == 0 || v[0].rfind ("end:", 0) == 0) { l.stopEnds = v[0][0] == 'e'; l.stopOf = v[0].back(); for (size_t i = 1; i < v.size(); ++i) l.stop.push_back ((float) atof (v[i].c_str())); if (l.stopEnds && l.stop.size() == 15) l.stop.push_back (0); if (l.stop.size() != (l.stopEnds ? 16u : 19u)) stop ("19 numbers for stop:, 15 or 16 for end:, not " + c[5]); } else if (v[0] == "start") for (size_t i = 1; i < v.size(); ++i) l.start.push_back ((float) atof (v[i].c_str())); else if (v.size() == 6) for (auto& x1 : v) l.finish.push_back ((float) atof (x1.c_str())); else { if (v.size() != 14) stop ("twelve numbers and two letters, not " + c[5]); for (int i = 0; i < 12; ++i) (&l.trial.into)[i] = (float) atof (v[(size_t) i].c_str()); l.trial.at = v[12][0]; l.trial.with = v[13][0]; l.tries = true; }
        for (auto& n : cut (c[4], ';')) { const auto q = cut (n, ','); if (q.size() < 4) stop ("a note is from,to,key,syllable: " + n); Note a; a.from = atof (q[0].c_str()); a.to = atof (q[1].c_str()); for (auto& k : cut (q[2], '+')) a.keys.push_back (atof (k.c_str())); a.word = syllable (q[3], x, y); x = a.word.x; y = a.word.y; l.notes.push_back (a); }
        for (size_t k = 0; k + 1 < l.notes.size(); ++k) if (std::abs (l.notes[k + 1].from - l.notes[k].to) < 0.005) { l.notes[k + 1].word = tg::joined (l.notes[k].word, l.notes[k + 1].word); std::memset (l.notes[k].word.off, 0, sizeof (l.notes[k].word.off)); }        // sung in one breath
        for (auto& n : l.notes) n.word.flow = n.word.flows ? tg::flowing (l.people) : 0;
        for (auto& o : lines) if (o.name.size() == l.name.size() && std::equal (l.name.begin(), l.name.end(), o.name.begin(), [] (char p, char q) { return std::tolower ((unsigned char) p) == std::tolower ((unsigned char) q); })) stop ("two lines would be the same file: " + o.name + " and " + l.name);          // to Windows r and R are one name: a blind round once had the same clip twice
        lines.push_back (l);
    }
    std::vector<std::vector<std::string>> facts; const auto change = [&facts] (tg::Engine& e) { for (auto& c : facts) if (c.size() == 5) for (size_t k = 0; k < e.people.size(); ++k) if ((k % 2 == 1) == (c[1] == "f")) { float* a = e.people[k].facts.data() + (std::strchr (tg::kLetter, c[0][0]) - tg::kLetter) * 8; if (c[2] != "-") a[4] = (float) atof (c[2].c_str()); if (c[3] != "-") a[5] = (float) atof (c[3].c_str()); a[6] *= (float) std::pow (10, atof (c[4].c_str()) / 20); } };
    float apart = 0.5f; tg::Tune tune; for (int i = 4; i < argc; ++i) { const std::string a = argv[i]; const auto q = a.find ('='); if (a.rfind ("fact=", 0) == 0) { facts.push_back (cut (a.substr (5), ',')); continue; } if (a.rfind ("spread=", 0) == 0) { apart = (float) atof (a.c_str() + 7); continue; } if (a.rfind ("pop=", 0) == 0) { tg::kPop = (float) atof (a.c_str() + 4); continue; } if (a.rfind ("rest=", 0) == 0) { tg::kRest = (float) atof (a.c_str() + 5); continue; } if (q != std::string::npos) { float* mine = nullptr; const auto n = a.substr (0, q); if (n == "ch") mine = &tg::kCh; if (n == "roll") { for (auto& l : lines) for (auto& w : l.notes) w.word.roll = (float) atof (a.c_str() + 5); continue; } if (n == "herr") mine = &tg::kHerR; if (n == "light") mine = &tg::kLight; if (n == "tight") mine = &tg::kTight; if (n == "slide") mine = &tg::kSlide; if (n == "endplain") mine = &tg::kEndPlain; if (n == "endfade") mine = &tg::kEndFade; if (mine) { *mine = (float) atof (a.c_str() + q + 1); continue; } } auto* p = q == std::string::npos ? nullptr : tune.find (a.substr (0, q).c_str()); if (! p) stop ("no such number: " + a); *p = (float) atof (a.c_str() + q + 1); }
    tg::Engine::first = tune; fs::create_directories (argv[3]); std::vector<const Line*> alone, choirs; for (auto& l : lines) (l.people ? choirs : alone).push_back (&l); int bad = 0; const double t0 = tf::nowMs(); double sung = 0;
    const auto events = [] (const Line& w, const auto& send) { for (size_t i = 0; i < w.notes.size(); ++i) { const auto& n = w.notes[i]; const bool joins = i + 1 < w.notes.size() && std::abs (w.notes[i + 1].from - n.to) < 0.005; for (const double key : n.keys) { send (n.from - tg::Engine::leads (n.word), key, 0.7f, &n.word); send (joins ? n.to - tg::Engine::leads (w.notes[i + 1].word) - 0.004 : n.to, key, 0.f, nullptr); } } };
    const auto check = [&] (const Line& w, const std::vector<float>& x) { double sum = 0, top = 0; bool ok = true; for (float v : x) { ok = ok && std::isfinite (v); sum += (double) v * v; top = std::max (top, (double) std::abs (v)); } const double db = 10 * std::log10 (sum / (double) std::max<size_t> (1, x.size()) + 1e-20); if (! ok || top > 30 || db < -60) { ++bad; std::printf ("%s: %s (loud %.1f dB, peak %.2f)\n", w.name.c_str(), ok ? "too quiet or far too loud" : "NOT A NUMBER", db, top); } };
    constexpr double kLead = 0.4; constexpr int kLate = 16;
    // one by one, side by side
    for (size_t first = 0; first < alone.size(); first += (size_t) tg::Engine::kLanes)
    {
        tf::Stats stats; tg::Engine e (stats, data.data(), data.size()); change (e); e.lanes.resize (tg::Engine::kLanes); if (! e.prepare (48000, tg::kChunk)) stop ("no card: " + tf::Gpu::lastError()); if (! e.speaks()) stop ("these throats have no consonants"); const size_t n = std::min<size_t> (alone.size() - first, (size_t) tg::Engine::kLanes); double most = 0;
        for (size_t k = 0; k < n; ++k)
        {
            const auto& w = *alone[first + k]; if (w.tries) for (auto& m : const_cast<Line&> (w).notes) m.word.trial = &w.trial; if (! w.finish.empty()) for (auto& m : const_cast<Line&> (w).notes) m.word.finish = w.finish.data(); if (! w.start.empty()) for (auto& m : const_cast<Line&> (w).notes) m.word.start = w.start.data(); if (! w.stop.empty()) for (auto& m : const_cast<Line&> (w).notes) { m.word.stop = w.stop.data(); m.word.stopOf = w.stopOf; m.word.stopEnds = w.stopEnds; }
            most = std::max (most, w.secs); sung += w.secs; tg::Controls c; c.people = 1; c.spread = 0; c.vibrato = 0.4f; c.wander = 0.2f; c.attack = 0.045f; c.release = 0.09f; c.glide = 0.07f; c.effort = w.effort; c.body = w.woman ? 2 : 1; c.across = w.notes[0].word.x; c.open = w.notes[0].word.y;
            uint32_t seed = 2166136261u; for (char q : w.name) seed = (seed ^ (uint8_t) q) * 16777619u; e.begin ((int) k, c, tune, seed, nullptr);
            events (w, [&] (double at, double key, float v, const tg::Syllable* s) { const int whole = (int) std::lround (key), off = (int) std::llround ((at + kLead) * 48000); if (s) e.sayFor ((int) k, off, whole, v, (float) (key - whole), *s); else e.noteFor ((int) k, off, whole, v, 0); });
        }
        std::vector<float> l (tg::kChunk), r (tg::kChunk); float* o[] = { l.data(), r.data() }; const auto need = (size_t) ((most + kLead) * 48000) + 4 * tg::kChunk; const tg::Controls idle; while (e.lanes[0].heard.size() < need) { e.process (o, tg::kChunk, true, idle); if (e.gpu && e.gpu->lost()) stop ("the card is gone"); }
        for (size_t k = 0; k < n; ++k) { const auto& w = *alone[first + k]; const auto from = (std::ptrdiff_t) (kLead * 48000) + kLate; const auto& h = e.lanes[k].heard; tool::Sound s; s.l.assign (h.begin() + from, h.begin() + from + (std::ptrdiff_t) (w.secs * 48000)); check (w, s.l); for (auto& v : s.l) v *= 0.5f; s.r = s.l; tool::save ((fs::path (argv[3]) / (w.name + ".wav")).string(), s); }
    }
    for (const auto* q : choirs)
    {
        const auto& w = *q; tf::Stats stats; tg::Engine e (stats, data.data(), data.size()); change (e); if (! e.prepare (48000, tg::kChunk)) stop ("no card: " + tf::Gpu::lastError()); tg::Controls c; c.people = w.people; c.spread = apart; c.vibrato = 0.4f; c.effort = w.effort; c.attack = 0.05f; c.release = 0.1f; c.glide = 0.08f; c.across = w.notes[0].word.x; c.open = w.notes[0].word.y; sung += w.secs;
        events (w, [&] (double at, double key, float v, const tg::Syllable* s) { const int off = (int) std::llround ((at + kLead) * 48000); if (s) e.say (off, (int) std::lround (key), v, *s); else e.note (off, (int) std::lround (key), 0); });
        const auto start = (size_t) (kLead * 48000) + (size_t) e.latency(); tool::Sound s; s.resize ((start + (size_t) (w.secs * 48000)) / tg::kChunk * tg::kChunk); for (size_t i = 0; i < s.size(); i += tg::kChunk) { float* o[] = { s.l.data() + i, s.r.data() + i }; e.process (o, tg::kChunk, true, c); if (e.gpu && e.gpu->lost()) stop ("the card is gone"); }
        tf::Verb verb; verb.prepare (48000); for (size_t i = 0; i < s.size(); i += tg::kChunk) verb.run (&s.l[i], &s.r[i], tg::kChunk, 0.36f, 2.8f, 0.4f); s.l.erase (s.l.begin(), s.l.begin() + (std::ptrdiff_t) start); s.r.erase (s.r.begin(), s.r.begin() + (std::ptrdiff_t) start); check (w, s.l); double sum = 0; for (size_t i = 0; i < s.size(); ++i) sum += s.l[i] * s.l[i] + s.r[i] * s.r[i]; float gain = (float) std::pow (10, (-19 - 10 * std::log10 (sum / (2.0 * (double) s.size()) + 1e-20)) / 20), top = 0; for (size_t i = 0; i < s.size(); ++i) top = std::max ({ top, std::abs (s.l[i]), std::abs (s.r[i]) }); gain = std::min (gain, 0.95f / std::max (top, 1e-6f)); for (size_t i = 0; i < s.size(); ++i) { s.l[i] *= gain; s.r[i] *= gain; }
        tool::save ((fs::path (argv[3]) / (w.name + ".wav")).string(), s);
    }
    std::printf ("%zu lines, %.0f s of singing in %.1f s, %d bad\n", lines.size(), sung, (tf::nowMs() - t0) / 1000, bad); return bad ? 3 : 0;
}
