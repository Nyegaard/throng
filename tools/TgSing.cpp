// Many singers at once, each with a line of their own and heard alone, for judges that compare Throng with recordings of people:
//   TgSing <lines.tsv> <jobs.tsv> [throats.bin ...]      TgSing --numbers      TgSing --ends <folder>: every number at both of its ends, to see that it still sings
// lines: name, m|f, a|e|i|o|u, effort 0..1, seconds, from,to,key;from,to,key;..., pitch file (float32, Hz every 10 ms, 0 = silence) or -       (tabs; notes that touch are one breath)
// jobs:  folder, file with "name value" in each row (what is not there stays as it is in the plugin). Writes folder/name.wav: 48 kHz, float, mono, no room, starts at 0
// The dice of a line come from its name, so they are the same in every job, whoever sings beside it.
#include "../throng/Engine.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <future>
#include <iterator>
#include <map>
#include <sstream>
#include <string>
namespace fs = std::filesystem;
struct Number { const char* name; float lo, hi; const char* about; };
// as far as each may go: much further than is likely to be good. --ends sings them all
static const Number kNumbers[] = {
    { "pushLow", 100, 900, "Pa in the lungs at no effort" }, { "pushMore", 200, 2400, "Pa more at full effort" }, { "pushHer", .5f, 1.6f, "her lungs against his" },
    { "muchLow", .2f, 1.4f, "how far the folds swing at no effort" }, { "muchMore", 0, 1.6f, "more of it at full effort" }, { "muchHigh", -1, .4f, "and per octave above A3 (power of two)" },
    { "restLow", 0, .15f, "mm between the folds at rest, full effort" }, { "restSoft", 0, .4f, "mm more when soft" }, { "behindHim", 0, .6f, "mm at the back end, him" }, { "behindHer", 0, .8f, "the same, her" },
    { "zipHim", 0, 1.8f, "radians the back end closes later, him" }, { "zipHer", 0, 1.8f, "the same, her" }, { "skewHim", -.3f, .95f, "closes faster than it opens, him" }, { "skewHer", -.3f, .95f, "the same, her" },
    { "lagHim", .3f, 1.9f, "radians between lower and upper edge, him" }, { "lagHer", .3f, 1.9f, "the same, her" }, { "swingHim", .4f, 1.8f, "mm the folds swing, him" }, { "swingHer", .3f, 1.5f, "the same, her" },
    { "thickHim", 1, 6, "mm, him" }, { "thickHer", .7f, 5, "mm, her" }, { "rough", 0, 4, "noise of the air between the folds" }, { "jitter", 0, .015f, "one swing against the next, time" }, { "shimmer", 0, .15f, "one swing against the next, width" },
    { "wallGive", .1f, 3, "soft walls: how easily they move" }, { "wallSlow", .3f, 4, "how much they hold back" }, { "rub", .1f, 6, "losses along the way" }, { "soak", .1f, 8, "losses at the skin" }, { "plug", .5f, 1.6f, "how heavy the air between the lips is" },
    { "dullAt", 2000, 9000, "Hz: correction by hand from here (leave it out of a climb)" }, { "dullTo", .2f, 1.3f, "to this much (leave it out of a climb)" },
    { "depth", 0, 200, "cents of vibrato at full depth (the knob is at 40%)" }, { "comesAt", 0, 1.2f, "s until it begins" }, { "comesIn", .05f, 2, "s until it is all there" }, { "vibEffort", -.003f, .006f, "effort per cent of vibrato" }, { "carries", 0, 1, "1: goes on through the notes of one breath" },
    { "rateDrift", 0, 1.5f, "times a second it is quicker or slower" }, { "meets", 0, 1, "at a tied step the vibrato is steered so that the slide lands on a swing to its own side" }, { "meetsAt", 0, .15f, "s after the slide" }, { "modest", 0, 1, "a choir only: the more they are, the less each one swings" }, { "evenly", 0, 1, "a choir only: those on one key share out the swing between them" }, { "paces", 0, .5f, "a choir only: every singer's vibrato has its own speed" }, { "rateSwings", 0, .5f, "each swing of the vibrato longer or shorter, share of the rate" }, { "depthSwings", 0, 1, "and deeper or shallower, share of the depth" }, { "past", 0, .5f, "a slide goes past its note by this share of the way" }, { "pastFor", .05f, .5f, "s until it is back" },
    { "drift", 0, 25, "cents of slow wandering" }, { "driftEffort", 0, .3f, "effort of slow wandering" },
    { "under", 0, .9f, "a note begins this share under its effort" }, { "underIn", .05f, .8f, "s until it is up" }, { "swell", -.4f, .6f, "effort a note grows by" }, { "swellIn", .05f, 1.5f, "in s" }, { "eases", -.4f, .6f, "effort it gives back" }, { "easesIn", .2f, 4, "over s" }, { "higher", -.4f, .6f, "effort per octave above the middle of the voice" },
    { "moves", .006f, .12f, "s a mouth takes to follow" }, { "opensAt", 250, 900, "Hz: from here a high note opens the mouth" }, { "opensIn", 100, 1200, "Hz until it is as open as it gets" }, { "opens", 0, 1, "how far" },
    { "smallHim", 0, .025f, "head smaller per semitone up, him" }, { "smallHer", 0, .025f, "the same, her" }, { "sizeHim", .85f, 1.2f, "head, him" }, { "sizeHer", .88f, 1.2f, "head, her" }, { "fallHim", -.08f, .1f, "loudness taken back per semitone up, him (power of two)" }, { "fallHer", -.08f, .1f, "the same, her" },
    { "himI", -12, 12, "dB on top at i on the chart, him (for levelling, not for a climb)" }, { "himY", -12, 12, "dB on top at y on the chart, him (for levelling, not for a climb)" }, { "himU", -12, 12, "dB on top at u on the chart, him (for levelling, not for a climb)" }, { "himE", -12, 12, "dB on top at e on the chart, him (for levelling, not for a climb)" }, { "himOe", -12, 12, "dB on top at oe on the chart, him (for levelling, not for a climb)" }, { "himO", -12, 12, "dB on top at o on the chart, him (for levelling, not for a climb)" }, { "himEh", -12, 12, "dB on top at eh on the chart, him (for levelling, not for a climb)" }, { "himA", -12, 12, "dB on top at a on the chart, him (for levelling, not for a climb)" }, { "himOh", -12, 12, "dB on top at oh on the chart, him (for levelling, not for a climb)" }, { "herI", -12, 12, "dB on top at i on the chart, her (for levelling, not for a climb)" }, { "herY", -12, 12, "dB on top at y on the chart, her (for levelling, not for a climb)" }, { "herU", -12, 12, "dB on top at u on the chart, her (for levelling, not for a climb)" }, { "herE", -12, 12, "dB on top at e on the chart, her (for levelling, not for a climb)" }, { "herOe", -12, 12, "dB on top at oe on the chart, her (for levelling, not for a climb)" }, { "herO", -12, 12, "dB on top at o on the chart, her (for levelling, not for a climb)" }, { "herEh", -12, 12, "dB on top at eh on the chart, her (for levelling, not for a climb)" }, { "herA", -12, 12, "dB on top at a on the chart, her (for levelling, not for a climb)" }, { "herOh", -12, 12, "dB on top at oh on the chart, her (for levelling, not for a climb)" },
    { "moveEx", -.4f, .4f, "her eh: further back on the chart than his" },    { "moveEy", -.4f, .4f, "her eh: more open on the chart than his" },    { "moveOx", -.4f, .4f, "her oh: further back on the chart than his" },    { "moveOy", -.4f, .4f, "her oh: more open on the chart than his" },    { "moveUx", -.4f, .4f, "her oo: further back on the chart than his" },    { "moveUy", -.4f, .4f, "her oo: more open on the chart than his" }, { "warmHim", -6, 9, "dB around warmAt, him" }, { "warmHer", -6, 9, "the same, her" }, { "warmAt", 700, 2200, "Hz" }, { "warmWide", .5f, 4, "the smaller, the wider" }, { "pockets", 0, 1, "knob: how much deeper the hollows beside the larynx" }, { "attack", .01f, .5f, "knob: s" }, { "release", .02f, .6f, "knob: s" }, { "glide", .01f, .4f, "knob: s from note to note in one breath" }, { "vibrato", 0, 1, "knob: 0..1" }, { "rate", 4, 7, "knob: times a second" }, { "wander", 0, 1, "knob: the mouth by itself" }, { "breath", 0, .6f, "knob" },
    { "aX", .15f, .85f, "where on the chart a is: 0 front, 1 back" }, { "aY", .6f, 1, "0 closed, 1 open" }, { "eX", 0, .4f, "" }, { "eY", .2f, 1, "" }, { "iX", 0, .35f, "" }, { "iY", 0, .4f, "" }, { "oX", .6f, 1, "" }, { "oY", .2f, 1, "" }, { "uX", .6f, 1, "" }, { "uY", 0, .4f, "" },
    { "throat", 0, 7, "which of the throats on the command line" } };
struct Take { tg::Tune t; tg::Controls c; float throat = 0, spot[10] { .55f, 1, .13f, .5f, .14f, .27f, 1, .5f, 1, 0 }; Take() { c.people = 1; c.spread = 0; c.vibrato = .4f; c.wander = .2f; c.attack = .06f; c.release = .12f; c.glide = .11f; }
    float* find (const std::string& n) { if (auto* p = t.find (n.c_str())) return p; if (n == "attack") return &c.attack; if (n == "pockets") return &c.pockets; if (n == "release") return &c.release; if (n == "glide") return &c.glide; if (n == "vibrato") return &c.vibrato; if (n == "rate") return &c.rate; if (n == "wander") return &c.wander; if (n == "breath") return &c.breath; if (n == "throat") return &throat; static const std::string v = "aeiou"; if (n.size() == 2 && v.find (n[0]) != v.npos && (n[1] == 'X' || n[1] == 'Y')) return &spot[v.find (n[0]) * 2 + (n[1] == 'Y')]; return nullptr; } };
struct Note { double from, to; int key; float fine = 0; };
struct Line { std::string name; bool woman; int vowel; float effort; double secs; std::vector<Note> notes; std::vector<float> pitch; };
struct Job { fs::path to; Take take; };
static std::vector<std::string> cut (const std::string& s, char by) { std::vector<std::string> v; std::istringstream i (s); std::string a; while (std::getline (i, a, by)) v.push_back (a); return v; }
static void stop (const std::string& why) { std::fprintf (stderr, "%s\n", why.c_str()); std::exit (1); }
static std::vector<char> bytes (const std::string& f) { std::ifstream i (f, std::ios::binary); if (! i) stop ("cannot open " + f); return { std::istreambuf_iterator<char> (i), {} }; }
static bool save (const fs::path& f, const float* x, size_t n)
{
    std::ofstream o (f, std::ios::binary); const auto w = [&] (const void* p, size_t k) { o.write ((const char*) p, (std::streamsize) k); }; const auto u = [&] (uint32_t v) { w (&v, 4); }; const auto h = [&] (uint16_t v) { w (&v, 2); };
    const auto b = (uint32_t) (n * 4); w ("RIFF", 4); u (b + 36); w ("WAVEfmt ", 8); u (16); h (3); h (1); u (48000); u (192000); h (4); h (32); w ("data", 4); u (b); w (x, b); return (bool) o;
}
int main (int argc, char** argv)
{
    const std::string what = argc > 1 ? argv[1] : ""; if (what == "--numbers") { Take t; for (auto& n : kNumbers) std::printf ("%s\t%g\t%g\t%g\t%s\n", n.name, *t.find (n.name), n.lo, n.hi, n.about); return 0; }
    if (argc < 3) stop ("TgSing <lines.tsv> <jobs.tsv> [throats.bin ...] | --numbers | --ends <folder>");
    const bool ends = what == "--ends"; std::vector<Line> lines; std::vector<Job> jobs;
    if (ends)
    {
        int k = 0; for (const char* v : { "a", "i", "u" }) for (const bool w : { false, true }) { Line l; l.name = std::string (w ? "her-" : "him-") + v; l.woman = w; l.vowel = *v == 'a' ? 0 : *v == 'i' ? 2 : 4; l.effort = k++ % 3 == 0 ? .3f : .7f; l.secs = 2; const int b = w ? 67 : 48; l.notes = { { .05, .7, b }, { .7, 1.3, b + 12 }, { 1.4, 1.8, b - 7 } }; lines.push_back (l); }
        jobs.push_back ({ fs::path (argv[2]) / "today", {} }); for (auto& n : kNumbers) if (std::string (n.name) != "throat") for (const float v : { n.lo, n.hi }) { Job j { fs::path (argv[2]) / (std::string (n.name) + (v == n.lo ? "-lo" : "-hi")), {} }; *j.take.find (n.name) = v; jobs.push_back (j); }
    }
    else
    {
        std::ifstream f (argv[1]); if (! f) stop (std::string ("cannot open ") + argv[1]); std::string row;
        while (std::getline (f, row))
        {
            if (! row.empty() && row.back() == '\r') row.pop_back(); if (row.empty()) continue; const auto c = cut (row, '\t'); if (c.size() < 7) stop ("seven columns, not " + row); Line l; l.name = c[0]; l.woman = c[1] == "f"; const char v = c[2].empty() ? 'a' : c[2][0]; l.vowel = (int) std::string ("aeiou").find (v); if (l.vowel < 0) stop ("no such vowel: " + row);
            l.effort = (float) atof (c[3].c_str()); l.secs = atof (c[4].c_str()); for (auto& n : cut (c[5], ';')) { const auto q = cut (n, ','); if (q.size() < 3) stop ("a note is from,to,key: " + row); const double key = atof (q[2].c_str()); const int whole = (int) std::lround (key); l.notes.push_back ({ atof (q[0].c_str()), atof (q[1].c_str()), whole, (float) (key - whole) }); }
            if (c[6] != "-") { const auto b = bytes (c[6]); l.pitch.resize (b.size() / 4); std::memcpy (l.pitch.data(), b.data(), l.pitch.size() * 4); size_t last = l.pitch.size(); for (size_t i = 0; i < l.pitch.size(); ++i) { auto& p = l.pitch[i]; if (! (p > 20 && p < 3000)) continue; p = 69 + 12 * std::log2 (p / 440); for (size_t k = last == l.pitch.size() ? 0 : last + 1; k < i; ++k) l.pitch[k] = last == l.pitch.size() ? p : l.pitch[last] + (p - l.pitch[last]) * (float) (k - last) / (float) (i - last); last = i; } if (last == l.pitch.size()) stop ("nothing is sung in " + c[6]); for (size_t k = last + 1; k < l.pitch.size(); ++k) l.pitch[k] = l.pitch[last]; }
            lines.push_back (std::move (l));
        }
        std::ifstream g (argv[2]); if (! g) stop (std::string ("cannot open ") + argv[2]);
        while (std::getline (g, row))
        {
            if (! row.empty() && row.back() == '\r') row.pop_back(); if (row.empty()) continue; const auto c = cut (row, '\t'); Job j; j.to = fs::u8path (c[0]); if (c.size() > 1 && ! c[1].empty() && c[1] != "-") { std::ifstream t (fs::u8path (c[1])); if (! t) stop ("cannot open " + c[1]); std::string n, v; while (t >> n >> v) { auto* p = j.take.find (n); char* end = nullptr; const float x = std::strtof (v.c_str(), &end); if (! p) stop ("no such number: " + n + " in " + c[1]); if (end == v.c_str() || ! std::isfinite (x)) stop ("not a value: " + n + " " + v); *p = x; } }
            jobs.push_back (j);
        }
    }
    // the throats: one file after another, each with a man and a woman. Written together as one, for that is what the engine reads
    std::vector<char> all { 'T', 'G', 'T', '0', 0, 0, 0, 0 }; int people = 0; std::vector<std::string> files; for (int i = 3; i < argc; ++i) files.push_back (argv[i]); if (files.empty()) files.push_back (TG_THROATS); for (auto& f : files) { const auto b = bytes (f); int n = 0; if (b.size() >= 8) std::memcpy (&n, b.data() + 4, 4); std::vector<tg::Person> who; tg::read (b.data(), b.size(), who); if (n != 2 || who.size() != 2) stop ("not a throats file, or an old one from before the grid changed: " + f + " (bake it again)"); if (all[3] != '0' && all[3] != b[3]) stop ("throats with and without deep pockets do not go together: " + f); all[3] = b[3]; people += n; all.insert (all.end(), b.begin() + 8, b.end()); } std::memcpy (all.data() + 4, &people, 4);
    if (lines.empty() || jobs.empty()) stop ("nothing to sing"); for (auto& j : jobs) if ((int) j.take.throat * 2 + 1 >= people) stop ("there is no such throat"); if (people > 16) stop ("eight throats at most");
    tf::Stats stats; tg::Engine e (stats, all.data(), all.size()); e.lanes.resize (tg::Engine::kLanes); if (! e.prepare (48000, tg::kChunk)) stop ("no card: " + tf::Gpu::lastError());
    struct One { const Job* job; const Line* line; }; std::vector<One> todo; for (auto& j : jobs) { fs::create_directories (j.to); for (auto& l : lines) todo.push_back ({ &j, &l }); }
    std::stable_sort (todo.begin(), todo.end(), [] (const One& a, const One& b) { return a.line->secs > b.line->secs; });
    struct Lane { const One* one = nullptr; int64_t from = 0, until = 0; }; std::vector<Lane> lanes ((size_t) tg::Engine::kLanes); std::vector<std::future<void>> writing; size_t next = 0, done = 0; double sung = 0; const double t0 = tf::nowMs(); std::vector<float> l (tg::kChunk), r (tg::kChunk); std::atomic<int> bad { 0 };
    constexpr int kLate = 16; const tg::Controls idle;                                       // samples the filter on the way down to 48 kHz takes
    while (done < todo.size())
    {
        for (size_t k = 0; k < lanes.size(); ++k)
        {
            auto& a = lanes[k]; auto& h = e.lanes[k].heard;
            if (a.one && (int64_t) h.size() >= a.until + kLate)
            {
                auto x = std::make_shared<std::vector<float>> (h.begin() + a.from + kLate, h.begin() + a.until + kLate); const auto f = a.one->job->to / fs::u8path (a.one->line->name + ".wav"); const bool told = ends; const Line* w = a.one->line;
                writing.push_back (std::async (std::launch::async, [x, f, told, w, &bad]
                {
                    double sum = 0, top = 0; bool ok = true; for (float v : *x) { ok = ok && std::isfinite (v); sum += (double) v * v; top = std::max (top, (double) std::abs (v)); } const double db = 10 * std::log10 (sum / (double) x->size() + 1e-20);
                    if (! ok || top > 30 || db < -60) { ++bad; std::printf ("%s: %s (loud %.1f dB, peak %.2f)\n", f.parent_path().filename().string().c_str(), ok ? "too quiet or far too loud" : "NOT A NUMBER", db, top); } (void) told; (void) w;
                    if (! save (f, x->data(), x->size())) { ++bad; std::printf ("cannot write %s\n", f.string().c_str()); }
                }));
                if (writing.size() > 32) { for (auto& q : writing) q.get(); writing.clear(); }
                a.one = nullptr; ++done; if (next >= todo.size()) h.assign (h.size(), 0.f);
            }
            if (! a.one && next < todo.size() && (a.until == 0 || e.time() >= a.until + 4 * tg::kChunk))
            {
                a.one = &todo[next++]; const auto& w = *a.one->line; auto c = a.one->job->take.c; c.across = a.one->job->take.spot[w.vowel * 2]; c.open = a.one->job->take.spot[w.vowel * 2 + 1]; c.effort = w.effort; c.body = 1 + (w.woman ? 1 : 0) + 2 * (int) a.one->job->take.throat; uint32_t seed = 2166136261u; for (char q : w.name) seed = (seed ^ (uint8_t) q) * 16777619u;
                a.from = e.time(); a.until = a.from + (int64_t) std::llround (w.secs * 48000); e.begin ((int) k, c, a.one->job->take.t, seed, w.pitch.empty() ? nullptr : &w.pitch); sung += w.secs;
                for (size_t i = 0; i < w.notes.size(); ++i) { const auto& n = w.notes[i]; e.noteFor ((int) k, (int) std::llround (n.from * 48000), n.key, .7f, n.fine); e.noteFor ((int) k, (int) std::llround (n.to * 48000), n.key, 0, 0); }
            }
        }
        float* o[] = { l.data(), r.data() }; e.process (o, tg::kChunk, true, idle); if (e.gpu && e.gpu->lost()) stop ("the card is gone");
    }
    for (auto& q : writing) q.get(); const double took = (tf::nowMs() - t0) / 1000;
    std::printf ("%zu takes, %.0f s of singing in %.1f s (%.0f times as fast), %d of them bad\n", todo.size(), sung, took, sung / took, bad.load()); return bad ? 3 : 0;
}
