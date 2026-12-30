#pragma once
// Throng's engine: up to 44 people, each with the air in a throat of their own, simulated in three dimensions 144,000 times a second while the mouth moves.
// The throats were scanned from a man and a woman holding a vowel (Throats.h). There are no recordings, no filters and no vowels written down anywhere:
// the lungs push, the folds swing, and what comes out of the lips is the sound. (tg_sing.hlsl is where it happens.)
#include "../shared/Stream.h"
#include "../shared/Half.h"
#include "Letters.h"
#include "Tune.h"
#include <random>

namespace tg
{
#ifndef TG_MOST
#define TG_MOST 44
#endif
constexpr int kMost = TG_MOST, kChunk = 256, kLongest = 1024;      // singers; samples in a chunk at up to 60 kHz; steps in one, at most

// -1 to 1. Every maker's uniform_real_distribution rolls differently, and a song should have the same singers on every computer: this is how Microsoft's does it
inline float roll (std::minstd_rand& g) { uint32_t s; do s = (uint32_t) g() - 1u; while (s >= 127u << 24); return (float) (s / 127u) * (1 / 16777216.f) * 2.f - 1.f; }

struct Controls
{
    float across = 0.5f, open = 1;      // the spot on the vowel chart: front to back, closed to open
    float size = 1;                     // of the whole head
    float effort = 0.5f, breath = 0;    // how hard they sing; how much air slips through
    float pockets = 0;                  // how much further down the two hollows beside the larynx reach: darker, softer
    float twang = 0;                    // 0: folds that close like a zipper and open slowly, as real ones do. 1: all at once, which is pinched and bright
    float vibrato = 0.5f, rate = 5.3f;  // depth, times a second
    int people = 4;                     // for each note
    float spread = 0.5f;                // how much they differ: size, tuning, timing, mouths
    int body = 0;                       // 0: whoever the note suits. 1: the man. 2: the woman
    float attack = 0.06f, release = 0.1f, glide = 0.11f;
    float wander = 0.2f;                // the mouths move a little by themselves
    float width = 0.7f, level = 1;
    float hall = 0, loud = 1;           // not the engine's business: the plugin gets them back when the sound they belong to comes out (sung)
};

struct Singer                           // throat.hlsli has the same
{
    uint32_t slot, cells, links, nodes, seed, fresh, newest, node;
    float wx, wy, lam0, lam1, carry0, carry1, hz0, hz1, push0, push1, much0, much1, open0, open1, behind, lag, length, swing, thick, rough, start, zip, skew, jitter, shimmer, give, slow, rub, soak; uint32_t dice; float pockets, spare;
    uint32_t says0 = 0xffffffffu, says1 = 0xffffffffu, said = 0, gates = 0, nose = 0, gated = 0, opener = 0, sunk = 0; float mouth0 = 0, mouth1 = 0, velum0 = 0, velum1 = 0, sigh0 = 0, sigh1 = 0, hiss0 = 0, hiss1 = 0, tight = 1, beyond = 0, jet1 = 0, jet2 = 0, low = 0, high = 0, puff = 0, dark = 0.1f;
};

class Engine : private tf::Worker
{
public:
    Engine (tf::Stats& s, const void* throats, size_t size) : stats (s), tune (first) { if (other.empty()) read (throats, size, people); else read (other.data(), other.size(), people); }
    static inline Tune first; static inline std::vector<char> other;      // for the pretend host only: what an engine made from now on starts with (ThrongHost with TG_NUMBERS and TG_THROATS)
    ~Engine() override { if (line) line->drain(); }
    bool prepare (double sampleRate, int longestBlock);
    void note (int offset, int key, float velocity);       // velocity 0: let go
    void say (int offset, int key, float velocity, const Syllable& s);        // the same with words. The vowel comes after the consonants: leads (s) seconds later
    static float leads (const Syllable&);

    // Singing ahead: every key is answered 0.32 s later than it could be, and that is known beforehand. So the consonants begin early enough for the vowel to be there
    // on time, and whoever sang the note before stops for them. The host makes up for the 0.32 s. The knobs wait as long as the notes do
    void ahead (bool yes);
    int early() const { return beforehand * kChunk * (halved ? 2 : 1); }      // samples of the host
    const Controls& sung() const { return kept.c; }                           // what the sound that is being made now was asked for
    bool speaks() const { return ! people.empty() && people[0].speaks; }
    void allOff();
    void silence();
    void bend (float semitones) { bendBy = semitones; }
    void process (float* const* out, int n, bool offline, const Controls&);
    int latency() const { return stream ? stream->latency() + kReach * (halved ? 2 : 1) + (halved ? tf::HalfUp::kDelay : 0) : 0; }

    std::shared_ptr<tf::Gpu> gpu;
    struct Picture { std::shared_ptr<tf::Gpu> gpu; tf::Buffer state, nodes, maps; };
    Picture forPicture() const { std::lock_guard<std::mutex> l (pictureLock); return { gpu, state, nodes, maps }; }
    struct Seen { std::atomic<bool> on { false }; std::atomic<int> key { -1 }, body { 0 }; std::atomic<float> loud { 0 }, across { 0.5f }, open { 1 }, size { 1 }, pockets { 0 }; };
    std::array<Seen, kMost> seen;          // for the window
    std::atomic<int> sounding { 0 };
    std::vector<Person> people;

    // For the test program only (tools/TgSing.cpp), empty in the plugin: lines that are sung side by side, two throats for each, so that a new breath can begin while the last one fades.
    // Each has its own settings, numbers, dice and, if wanted, pitch (MIDI keys, a hundred a second), and is heard alone
    struct Lane { Controls c; Tune t; std::minstd_rand rng { 1 }; int64_t born = 0; const std::vector<float>* follow = nullptr; std::vector<float> heard, mix; std::array<float, 2> soft {}; std::array<float, 4> thump {}; };
    static constexpr int kLanes = kMost / 2;
    std::vector<Lane> lanes;
    void begin (int lane, const Controls& c, const Tune& t, uint32_t seed, const std::vector<float>* follow) { auto& l = lanes[(size_t) lane]; l.c = c; l.t = t; l.rng.seed (seed % 2147483646u + 1); l.born = now; l.follow = follow; for (int k = lane; k < kMost; k += kLanes) voices[(size_t) k] = {}; }
    void sayFor (int lane, int offset, int key, float velocity, float fine, const Syllable& s) { events.push_back ({ now + offset, key, velocity, lane, fine, true, s }); }
    void noteFor (int lane, int offset, int key, float velocity, float fine) { events.push_back ({ now + offset, key, velocity, lane, fine }); }       // fine: semitones beside the key
    int64_t time() const { return now; }
    std::vector<uint32_t> nodesAt;         // where each person's mouths begin on the card, and (32 cells each way, numbers of 16 bits) their maps are one after another

private:
    static constexpr int kReach = 16;                             // samples the filter on the way down to the host's rate looks ahead
    void fill (int slot, const float* const* in) override;
    void finish (int slot, float* const* out) override;
    int settles() const override { return kReach * 2; }
    bool resting (const float* const* in) override;
    void letGo();
    bool carry();
    void begin (int key, float velocity, float late, int only, float fine, const Syllable* word, float room);        // late: s into the chunk. room: s from there to the vowel, if somebody has worked it out
    struct Event { int64_t at; int key; float velocity; int only = -1; float fine = 0; bool words = false; Syllable word {}; float room = -1; };
    void put (Event);                                            // at: when the key moved
    void place (const Event&);
    void remember();
    static float plain (const Controls& c, bool slides) { return std::min (0.2f, slides && c.glide > 0.005f ? 0.5f * c.glide : 0.02f + 1.4f * c.attack); }       // a vowel by itself: half way to its note, or to half its strength, on the beat
    static float needs (const Syllable& s, const Controls& c, bool cold) { return cold && ! s.on[0] ? std::max (leads (s), plain (c, false)) : leads (s); }
    struct Voice
    {
        bool on = false, held = false, fresh = false, began = false, over = false; int key = -1, body = 0, order = 0; uint32_t seed = 1; float velocity = 0.7f;
        float from = 60, to = 60, slid = 9, since = 0, sings = 0, let = 9, wait = 0; // the tune, in semitones and seconds
        float size = 1, off = 0, pan = 0, dx = 0, dy = 0, shake = 1, eager = 0, arc = 0, dip = 0;      // what makes this one different
        float x = 0.5f, y = 1, x1 = 0.5f, y1 = 1, loud = 0, wob = 0; std::array<float, 5> drift {}; double age = 0; int newest = 0;
        int swings = 0; float steer = 0, steerFor = 0, deep = 1, pockets = 0, lam = 0, carry = 0, hz = 0, push = 0, much = 0, open = 0, left = 0, right = 0, gain = 0;
        bool talks = false, cold = false; int gate = -1; Syllable word {}; float tick = 0, tock = 0, ahead = 0, fromX = 0.5f, fromY = 1, atX = 0.5f, atY = 1, velum = 0, sigh = 0, hiss = 0; bool opener = false;       // tick: s from its vowel. tock: s since it was let go
    };
    static float gone (const Voice&, const Controls&, const Tune&);      // how much of the way to its note a slide has gone
    float unthump (float x, std::array<float, 4>& z) const;      // without what lies below 60 Hz: the push of a p is wind, not sound
    const float* warm (const float* from, int singer, int body, bool fresh, const Tune&);
    float stray (const Voice&, int which) const;                  // slow, never the same twice, about -1 to 1

    mutable std::mutex pictureLock;
    tf::Stats& stats;
    double sr = 48000; bool halved = false; int perSample = 3, steps = 768;
    std::unique_ptr<tf::Line> line; std::unique_ptr<tf::Stream> stream;
    tf::Buffer state, mouths, heard, folds, links, nodes, maps;
    tf::Kernel kMouth, kSing, kTalk;
    std::vector<Event> events; std::array<Voice, kMost> voices;
    struct Sent { int n = 0, talkers = 0; std::array<int, kMost> slot, body; std::array<bool, kMost> fresh; std::array<float, kMost> l0, l1, r0, r1, g0, g1; }; std::vector<Sent> sent;
    std::vector<float> fir; std::array<std::vector<float>, 2> mix, half; std::array<tf::HalfUp, 2> up; std::array<std::array<float, 2>, 2> soft {}; std::array<std::array<float, 4>, 2> thump {}; bool spoke = false;
    std::vector<uint32_t> linksAt; std::array<std::array<float, 2>, kMost> warmth {}; std::array<float, kLongest> warmed {}; std::array<bool, kMost> broken {}, afresh {};          // singers whose chunk is no sound any more, and those who have to begin again for it
    int64_t now = 0; int count = 0; float bendBy = 0, bendNow = 0, topNow = 0.6f;
    std::minstd_rand rng { 11 };
    float dice() { return roll (rng); }
    Controls live; Tune tune;
    // singing ahead
    static constexpr float kAhead = 0.32f; static constexpr int kMostAhead = 128;                 // s; chunks
    struct Then { Controls c; float bend = 0; }; Then kept; std::array<Then, kMostAhead> past; bool blank = true;       // the knobs, chunk by chunk
    struct Plan { bool any = false, words = false; int64_t struck = 0, let = 0, start = 0, vowel = 0; float room = 0; int turn = 0; Syllable word {}; } plan;      // the syllable struck last: its last key, the last key let go, when its consonants begin, its last vowel
    std::array<int, 128> turnOf {}; std::array<bool, 128> down {}, again {};                    // which syllable a key belongs to; and whether it was struck again before it was let go
    int beforehand = 60; bool planned = false;
};
} // namespace tg
