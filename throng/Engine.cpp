#include "Engine.h"
#include "tg_mouth.h"
#include "tg_sing.h"
#include "tg_talk.h"
#include <cstring>

#ifdef TG_TRIALS
  #define TG_TRIAL(word) , word.trial, word.start
  #define TG_FINISH(word) , word.finish
#else
  #define TG_TRIAL(word)
  #define TG_FINISH(word)
#endif
namespace tg
{
static constexpr float kPi = 3.14159265f, kSpeed = 350, kDense = 1.14f;                 // warm, damp air
struct Steady { uint32_t steps, room; float dt, give, slow, rub, soak, dense, speed, sp1, sp2; uint32_t talkers; };
static constexpr uint64_t kWho = 256, kSizes = kWho + kMost * sizeof (Singer), kLoad = kSizes + 256;
static_assert (sizeof (Singer) == 256); static constexpr uint64_t kHeld = 128 * 4;
static float at (const std::vector<float>& a, double x) { const double y = std::clamp (x, 0., (double) a.size() - 1); const auto i = (size_t) y; return a[i] + (float) (y - (double) i) * (a[std::min (i + 1, a.size() - 1)] - a[i]); }
static float ease (float x) { x = std::clamp (x, 0.f, 1.f); return x * x * (3 - 2 * x); }

void Engine::letGo()
{
    std::lock_guard<std::mutex> l (pictureLock);
    for (auto* b : { &state, &mouths, &heard, &folds, &links, &nodes, &maps }) *b = {};
    kMouth = {}; kSing = {}; kTalk = {}; gpu.reset();
}

bool Engine::carry()
{
    uint64_t a = 0, b = 0; const uint64_t one = 32 * 32 * 32 * 2, m = one * people.size(); linksAt.clear(); nodesAt.clear(); for (auto& p : people) { linksAt.push_back ((uint32_t) a); nodesAt.push_back ((uint32_t) b); a += (uint64_t) p.cells * (12 + (p.speaks ? 4 * kLetters + 4 : 0)); b += p.doors.size() * 2; }
    links = gpu->onCard (a); auto boat = gpu->toCard (a + b + m), n = gpu->onCard (b), w = gpu->onCard (m); { std::lock_guard<std::mutex> l (pictureLock); nodes = n; maps = w; } if (! links || ! nodes || ! maps || ! boat) return false;
    for (size_t k = 0; k < people.size(); ++k)
    {
        const auto& p = people[k]; std::memcpy (boat.as<uint8_t>() + linksAt[k], p.links.data(), p.links.size() * 2); if (p.speaks) { auto* to = boat.as<uint8_t>() + linksAt[k] + p.links.size() * 2; std::memcpy (to, p.gates.data(), p.gates.size() * 4); std::memcpy (to + p.gates.size() * 4, p.nose.data(), p.nose.size() * 4); } std::memcpy (boat.as<uint8_t>() + a + nodesAt[k], p.doors.data(), p.doors.size() * 2); std::vector<uint16_t> whole (32 * 32 * 32, 0xffff);
        for (int z = 0; z < std::min (32, p.nz); ++z) for (int y = 0; y < std::min (32, p.ny); ++y) for (int x = 0; x < std::min (32, p.nx); ++x) if (const auto c = p.map[(size_t) ((z * p.ny + y) * p.nx + x)]; c < p.cells) whole[(size_t) ((z * 32 + y) * 32 + x)] = c;
        std::memcpy (boat.as<uint8_t>() + a + b + one * k, whole.data(), one);
    }
    tf::Line trip (gpu, gpu->picture.Get(), 1, 256, 256); if (! trip.good()) return false;
    trip.record ([&] (tf::Recorder& r, int) { r.carry (links, 0, boat, 0, a); r.carry (nodes, 0, boat, a, b); r.carry (maps, 0, boat, a + b, m); });
    trip.send (0); return trip.wait (0, 4000, false);
}

bool Engine::prepare (double rate, int longestBlock)
{
    if (line) line->drain();
    stream.reset(); line.reset(); if (people.empty()) { tf::Gpu::complain ("its throats are missing"); return false; }
    if (gpu && gpu->lost()) letGo();
    if (! gpu) { auto g = tf::Gpu::get(); std::lock_guard<std::mutex> l (pictureLock); gpu = g; }
    if (! gpu) return false;
    // the folds are added up by the first 32 threads together, which takes a card that runs at least 32 side by side
    if (! gpu->wide()) { tf::Gpu::complain ("this one takes fewer than 32 numbers at a time, and the throats need 32"); return false; }
    const int refused = gpu->fails;
    halved = rate > 60000; sr = halved ? rate * 0.5 : rate; perSample = sr < 47000 ? 4 : 3; steps = kChunk * perSample; const int chunk = kChunk * (halved ? 2 : 1);
    kMouth = gpu->kernel (g_tg_mouth, sizeof (g_tg_mouth)); kSing = gpu->kernel (g_tg_sing, sizeof (g_tg_sing)); if (speaks()) kTalk = gpu->kernel (g_tg_talk, sizeof (g_tg_talk));
    if (! links && ! carry()) { links = {}; tf::Gpu::complain ("its memory is full"); return false; }
    { auto a = gpu->onCard ((uint64_t) kMost * 5 * kRoom * 4), b = gpu->onCard ((uint64_t) kMost * 3 * kRoom * 20); std::lock_guard<std::mutex> l (pictureLock); state = a; mouths = b; }
    heard = gpu->onCard ((uint64_t) kMost * kLongest * 4); folds = gpu->onCard (kMost * kHeld);
    const int grace = tf::Stream::graceFor (longestBlock, chunk); line = std::make_unique<tf::Line> (gpu, gpu->sound.Get(), tf::Stream::slotsFor (grace), (kLoad + 255) & ~255ull, (uint64_t) kMost * kLongest * 4);
    if (gpu->fails != refused) { line.reset(); tf::Gpu::complain ("its memory is full"); return false; }
    line->record ([this] (tf::Recorder& r, int s)
    {
        const uint64_t at = line->inAt (s); r.settings (line->inBuf, at); r.read (1, line->inBuf, at + kWho);
        r.use (kMouth); r.read (0, nodes); r.write (3, mouths); r.runFrom (line->inBuf, at + kSizes);
        r.wait(); r.toRead (mouths);
        r.use (kSing); r.read (0, links); r.read (2, mouths); r.write (0, state); r.write (1, heard); r.write (2, folds); r.runFrom (line->inBuf, at + kSizes + 12);
        if (kTalk) { r.use (kTalk); r.read (0, links); r.read (2, mouths); r.write (0, state); r.write (1, heard); r.write (2, folds); r.runFrom (line->inBuf, at + kSizes + 24); }
        r.wait(); r.toWrite (mouths);
        r.copy (line->outBuf, line->outAt (s), heard, 0, (uint64_t) kMost * kLongest * 4);
    });
    stream = std::make_unique<tf::Stream> (*line, static_cast<tf::Worker&> (*this), stats, chunk, grace, rate);
    events.clear(); events.reserve (512); sent.assign ((size_t) line->slots(), {}); for (auto& v : voices) v = {}; for (auto& s : seen) { s.on = false; s.key = -1; s.loud = 0; }
    // down from the steps to the host's samples
    const int h = kReach * perSample; fir.assign ((size_t) (2 * h + 1), 0.f); double all = 0; const double cut = std::min (0.45 * sr, 21000.0) / (sr * perSample);
    for (int k = -h; k <= h; ++k) { const double x = 2 * cut * k, u = (double) k / (h + 1); const double w = (k ? std::sin (3.14159265358979 * x) / (3.14159265358979 * x) : 1) * (0.42 + 0.5 * std::cos (3.14159265358979 * u) + 0.08 * std::cos (2 * 3.14159265358979 * u)); fir[(size_t) (k + h)] = (float) w; all += w; }
    for (auto& x : fir) x = (float) (x / all);
    for (auto& m : mix) m.assign ((size_t) (steps + 2 * h), 0.f);
    for (auto& m : half) m.assign (kChunk, 0.f);
    for (auto& l : lanes) { l.mix.assign ((size_t) (steps + 2 * h), 0.f); l.heard.clear(); l.soft = {}; }
    for (auto& u : up) u.prepare (kChunk);
    beforehand = std::min (kMostAhead - 1, (int) std::ceil (kAhead * sr / kChunk)); blank = true; plan = {}; down.fill (false); again.fill (false); turnOf.fill (0);
    rng.seed (11); soft = {}; now = 0; count = 0; bendNow = bendBy; sounding = 0; return true;
}

void Engine::note (int offset, int key, float velocity) { put ({ (now + offset) / (halved ? 2 : 1), key, velocity }); }
void Engine::say (int offset, int key, float velocity, const Syllable& s) { put ({ (now + offset) / (halved ? 2 : 1), key, velocity, -1, 0, true, s }); }
void Engine::allOff() { events.clear(); down.fill (false); again.fill (false); plan.any = false; for (auto& v : voices) v.held = false; }

void Engine::ahead (bool yes) { if (yes == planned) return; allOff(); planned = yes; blank = true; }

// in order of time, and whoever lets go does so before anybody begins
void Engine::place (const Event& e) { events.insert (std::find_if (events.begin(), events.end(), [&] (const Event& o) { return o.at > e.at || (o.at == e.at && o.velocity > 0 && e.velocity <= 0); }), e); }

void Engine::put (Event e)
{
    if (events.size() >= 500 || e.key < 0 || e.key > 127) return;
    if (! planned) { events.push_back (e); return; }
    const auto s = [this] (float secs) { return (int64_t) (secs * sr); }; const int64_t when = e.at, late = (int64_t) beforehand * kChunk; const auto key = (size_t) e.key;
    if (e.velocity <= 0)
    {
        // Fingers overlap, and some programs send the new note before the end of the old one. If the next syllable has been struck a moment ago, this one ends where that begins
        const bool older = turnOf[key] != plan.turn && when - plan.struck < s (0.1f); if (! down[key]) return;
        if (std::exchange (again[key], false) && when - plan.struck < s (0.1f)) return;          // the end of the note before on the same key, which has been let go already
        down[key] = false; plan.let = when; e.at = older ? std::max (when, plan.start) : when + late; place (e); return;
    }
    const auto& c = live; const float loose = c.spread * 0.03f;
    if (! plan.any || when - plan.struck > s (0.07f))          // keys that go down together are one syllable
    {
        bool holding = plan.any && when - plan.let < s (0.1f); for (const bool d : down) holding = holding || d;
        e.word.flow = e.words && e.word.flows ? flowing (c.people) : 0; const bool carries = holding && plan.any && plan.words && e.words; float lead = e.words ? needs (e.word, c, true) : plain (c, false); if (carries) lead = std::max (lead, leads (joined (plan.word, e.word))); else if (holding && ! e.words) lead = std::max (lead, plain (c, true));
        const int64_t vowel = when + late; float room = std::min (lead + loose, (float) (late / sr)); if (plan.any) room = std::min (room, 0.65f * (float) ((double) (vowel - plan.vowel) / sr));          // in a hurry the consonants share the time with the vowel before them
        plan.any = true; plan.words = e.words; plan.word = e.word; plan.room = room; plan.start = vowel - s (room); ++plan.turn;
        for (auto& o : events) if (o.velocity <= 0 && o.at > plan.start) o.at = plan.start;           // nobody holds a vowel and says the next consonant
    }
    if (down[key]) { again[key] = true; place ({ plan.start, e.key, 0.f }); }
    plan.struck = when; plan.vowel = when + late; turnOf[key] = plan.turn; down[key] = true; e.room = plan.room; e.at = plan.vowel - s (plan.room); place (e);
}

// once for every chunk: the knobs as they were when the notes of this moment were struck
void Engine::remember()
{
    if (! planned) { kept.c = live; kept.bend = bendBy; return; }
    if (std::exchange (blank, false)) past.fill ({ live, bendBy });
    const auto n = stream->turns(); past[(size_t) (n % kMostAhead)] = { live, bendBy }; kept = past[(size_t) ((n + kMostAhead - beforehand) % kMostAhead)];
}
void Engine::silence() { events.clear(); down.fill (false); again.fill (false); plan.any = false; for (auto& v : voices) { v.held = false; if (v.on) { v.let = 99; v.began = true; v.loud = std::min (v.loud, 0.02f); } } }

void Engine::process (float* const* out, int n, bool offline, const Controls& c)
{
    live = c; if (! stream) { for (int ch = 0; ch < 2; ++ch) std::fill_n (out[ch], n, 0.f); return; }
    stream->process (nullptr, out, n, offline); now += n;
}

bool Engine::resting (const float* const*)
{
    remember();
    if (! lanes.empty()) return false;
    if (! events.empty()) return false;
    for (auto& v : voices) if (v.on) return false;
    for (auto& m : mix) std::fill (m.begin(), m.end(), 0.f);
    for (auto& u : up) u.clear();
    soft = {}; sounding = 0; return true;
}

float Engine::stray (const Voice& v, int off) const
{
    static constexpr float turn[5] { 0.31f, 0.83f, 1.9f, 3.3f, 6.7f }; float s = 0;
    for (int k = 0; k < 5; ++k) s += (float) std::sin (std::fmod (6.283185307 * turn[k] * v.age * (1 + 0.07 * off), 6.283185307) + v.drift[(size_t) k] * (1 + off)) / (1 + 0.6f * k); return s * 0.5f;
}

float Engine::gone (const Voice& v, const Controls& c, const Tune& t)
{
    const float g = std::max (0.01f, c.glide), there = ease (v.slid / g); if (t.past == 0) return there;
    return there + t.past * ease (2 * v.slid / g - 1) * (1 - ease ((v.slid - g) / std::max (0.02f, t.pastFor)));
}

// for each swing of the vibrato, a number from about -1 to 1 that stays its own
static float swing (uint32_t seed, int which) { uint32_t h = seed * 2654435761u + (uint32_t) which * 40503u; h ^= h >> 15; h *= 2246822519u; h ^= h >> 13; h *= 3266489917u; h ^= h >> 16; return (float) h / 2147483648.f - 1; }

// from the first movement to the vowel
float Engine::leads (const Syllable& s) { float t = 0; const int n = (int) std::strlen (s.on); for (int k = 0; k + 1 < n; ++k) t += before (s.on[k], s.on[k + 1], s.flow); return s.lead >= 0 ? s.lead : (n ? tg::leads (s.on[0], s.on[1], (s.roll - 1) * s.every) + t : 0.06f) * s.quick; }

void Engine::begin (int key, float velocity, float late, int only, float fine, const Syllable* word, float room)
{
    // With time to spare: whoever needs less of it begins later, and whoever needs more says it faster, so that every vowel is there at once
    const auto fit = [&] (Voice& v, float needs) { if (room < 0) return 1.f; const float loose = (only < 0 ? kept.c : lanes[(size_t) only].c).spread * 0.03f, have = std::max (0.02f, room - loose); v.wait += std::max (0.f, room - loose - needs); return needs > have ? have / needs : 1.f; };
    const auto speak = [&] (Voice& v, bool cold, const Controls& c1) { if (! word && ! v.talks) return; Syllable now1 = ! word ? Syllable {} : cold || ! v.talks ? *word : joined (v.word, *word); now1.flow = now1.flows ? flowing (c1.people) : 0; float ahead = ! word ? 0.f : room < 0 ? leads (now1) : needs (now1, c1, cold); const float quick = word ? fit (v, ahead) : 1.f; ahead *= quick; v.opener = ! v.talks; if (! v.talks) { v.atX = v.x; v.atY = v.y; } v.talks = true; v.cold = cold; v.fromX = v.atX; v.fromY = v.atY; v.word = now1; v.word.quick *= quick; v.word.every *= 1 - 0.15f * (float) (v.seed >> 7 & 255) / 255;          // nobody rolls quite as fast as the next. Never slower, or the first strike would come before the key
        if (v.body % 2 == 1 && v.word.hx >= 0) { v.word.x = v.word.hx; v.word.y = v.word.hy; }
        v.atX = v.word.x < 0 ? c1.across : v.word.x; v.atY = v.word.y < 0 ? c1.open : v.word.y; if (cold) { v.fromX = v.atX; v.fromY = v.atY; } v.tick = -ahead; v.ahead = ahead; v.tock = 0; v.since = -ahead; };
    const auto& c = only < 0 ? kept.c : lanes[(size_t) only].c; const auto& t = only < 0 ? tune : lanes[(size_t) only].t; auto& luck = only < 0 ? rng : lanes[(size_t) only].rng; const auto dice = [&] { return roll (luck); }; const auto mine = [&] (int k) { return only < 0 || k % kLanes == only; }; const int want = std::clamp (c.people, 1, kMost); int found = 0; const auto sing = [&] (Voice& v) { v.key = key; v.velocity = velocity; v.held = true; v.began = v.over = false; v.order = ++count; v.wait = late + c.spread * 0.03f * (1 + dice()); };
    // whoever has just let go of another note slides over to this one, in the same breath
    if (c.glide > 0.005f) for (auto& v : voices) if (found < want && mine ((int) (&v - voices.data())) && v.on && ! v.held && v.let < 0.12f && std::abs (v.to - key) < 13 && ! (v.talks && v.word.off[0] && v.tock > 0.012f)) { v.from = v.from + (v.to - v.from) * gone (v, c, t); v.to = (float) key + fine; v.slid = 0; sing (v); v.since = 0; ++found; v.steerFor = 0; if (v.talks || word) { speak (v, false, c); v.slid = std::min (0.f, 0.07f - v.ahead); } if (! word) fit (v, plain (c, true));
        if (t.meets > 0 && std::abs (v.to - v.from) > 0.3f)
        {
            // singers' vibrato goes on through a step and is at its height towards the new note just after they get there (240 steps in VocalSet).
            // The more they are, the less they do it: eleven of them swung as one, and so did a chord that moved together
            int crowd = 0; for (int k = 0; k < kMost; ++k) if (const auto& o = voices[(size_t) k]; mine (k) && o.on && (o.held || o.let < 0.12f)) ++crowd;
            const float until = v.wait + std::max (0.01f, c.glide) + t.meetsAt, pace = c.rate * (1 + t.paces * c.spread * swing (v.seed, 7001)), off = (v.to > v.from ? 0.25f : 0.75f) - v.wob - pace * until; v.steerFor = until; v.steer = std::clamp (t.meets / (float) std::max (want, crowd) * (off - std::round (off)) / until, -0.65f * c.rate, 0.65f * c.rate);
        }
    }
    float lead = 0;
    for (; found < want; ++found)
    {
        // somebody silent, or else the quietest who has let go, or else whoever has sung longest
        int best = 0; float least = 1e9f; for (int k = 0; k < kMost; ++k) { if (! mine (k)) continue; const auto& v = voices[(size_t) k]; const float worth = ! v.on ? -1.f : ! v.held ? v.loud : 1000.f - (float) std::min (v.age, 900.0) + (v.key == key ? 2000.f : 0.f); if (worth < least) { least = worth; best = k; } if (! v.on) break; }
        auto& v = voices[(size_t) best]; const float d = c.spread; v = {}; v.on = v.fresh = true; v.dip = t.under; v.seed = (uint32_t) luck(); v.body = c.body == 0 ? (key + (found % 3 == 1 ? 2 : 0) < 59 ? 0 : 1) : std::min (c.body - 1, (int) people.size() - 1);
        v.size = (v.body % 2 == 0 ? t.sizeHim * std::clamp (1.f - t.smallHim * (key - 48), 0.88f, 1.16f) : t.sizeHer * std::clamp (1.f - t.smallHer * (key - 67), 0.86f, 1.08f)) * (1 + d * 0.1f * dice());
        v.off = d * 13 * dice(); v.pan = found == 0 && want == 1 ? 0.f : (want > 1 ? (float) (found * 2 + 1 - want) / want * (count & 1 ? 1.f : -1.f) : 0) + 0.25f * dice(); v.dx = d * 0.22f * dice(); v.dy = d * 0.16f * dice(); v.shake = 1 + d * 0.8f * dice(); v.eager = d * 0.12f * dice(); v.wob = 0.5f + 0.5f * dice(); if (found == 0) lead = v.wob; else if (t.evenly > 0) { const float to = lead + ((float) found + 0.3f * (v.wob - 0.5f)) / (float) want, off = to - v.wob; v.wob += t.evenly * (off - std::round (off)); v.wob -= std::floor (v.wob); } for (auto& x : v.drift) x = kPi * dice();
        v.to = (float) key + fine; v.from = v.to - 0.35f * d * std::abs (dice()); v.x = v.x1 = c.across; v.y = v.y1 = c.open; sing (v); if (word) { speak (v, true, c); v.x = v.x1 = v.atX; v.y = v.y1 = v.atY; } else fit (v, plain (c, false));
    }
}

void Engine::fill (int slot, const float* const*)
{
    auto* to = line->in<uint8_t> (slot); const int64_t end = (stream->turns() + 1) * kChunk; const float len = (float) (kChunk / sr), dt = (float) (1 / (sr * perSample));
    auto& steady = *reinterpret_cast<Steady*> (to); steady = { (uint32_t) steps, (uint32_t) kLongest, dt, dt * kDense * kSpeed / 15, dt * 16000 / 15, 38.4f * dt, 0.003f, kDense, kSpeed, 1 - std::pow (0.82f, 192000 * dt), 1 - std::pow (0.98f, 192000 * dt), 0 }; std::array<Singer, kMost> talk; int talkers = 0;
    for (size_t i = 0; i < events.size();)
    {
        const auto e = events[i]; if (e.at >= end) { ++i; continue; }
        if (e.velocity > 0) begin (e.key, e.velocity, (float) (std::max<int64_t> (0, e.at - (end - kChunk)) / sr), e.only, e.fine, e.words && speaks() ? &e.word : nullptr, e.room); else for (int k = 0; k < kMost; ++k) if (voices[(size_t) k].key == e.key && (e.only < 0 || k % kLanes == e.only)) voices[(size_t) k].held = false;
        events.erase (events.begin() + (long) i);
    }
    bendNow += (kept.bend - bendNow) * 0.4f;
    auto* who = reinterpret_cast<Singer*> (to + kWho); auto& note1 = sent[(size_t) slot]; note1.n = 0; const auto toward = [len] (float s) { return 1 - std::exp (-len / std::max (0.001f, s)); }; int crowd = 0; for (const auto& v : voices) crowd += v.on && v.held;
    for (int k = 0; k < kMost; ++k)
    {
        const Lane* own = lanes.empty() || k >= 2 * kLanes ? nullptr : &lanes[(size_t) (k % kLanes)]; const auto& c = own ? own->c : kept.c; const auto& t = own ? own->t : tune; auto& v = voices[(size_t) k]; auto& w = seen[(size_t) k]; if (! v.on) { w.on = false; w.key = -1; w.loud = 0; continue; }
        const auto& p = people[(size_t) v.body]; auto& q = v.talks ? talk[(size_t) talkers++] : who[note1.n - talkers]; const bool woman = v.body % 2 == 1; v.age += len; const bool go = v.wait < len; const float start = go ? std::clamp (v.wait / len, 0.f, 0.99f) : 0.f; v.wait = go ? 0.f : v.wait - len; if (go) { v.since += len; v.sings += len; v.slid += len; if (v.talks) { v.tick += len; v.tock = v.held ? 0 : v.tock + len; } v.began = v.began || v.since > 0.08f; }
        // what the mouth is doing for the words
        Doing does; float mx = c.across, my = c.open; bool breath1 = true, ends = false, hissing = false, puffs = false;
        if (v.talks)
        {
            if (v.word.x < 0) v.atX = c.across;
            if (v.word.y < 0) v.atY = c.open;
            const float quick = std::max (0.2f, v.word.quick); const int n = (int) std::strlen (v.word.on); float at1 = 0; for (int j = n - 1; j >= 0; --j) { if (j < n - 1) at1 -= before (v.word.on[j], v.word.on[j + 1], v.word.flow); act (v.word.on[j], j > 0 ? v.word.on[j - 1] : 0, v.word.on[j + 1], v.tick / quick - at1 - slides (v.word.on[j], v.word.on[j + 1], v.word.flow), v.cold && j == 0, woman, v.x, v.y, v.word.roll, v.word.every, does, opening (v.word, j, v.cold && j == 0, woman) TG_TRIAL (v.word)); if (j < n - 1 && silent (v.word.on[j]) && silent (v.word.on[j + 1])) { const float gap = before (v.word.on[j], v.word.on[j + 1], v.word.flow), t1 = v.tick / quick - at1; if (t1 > -0.03f && t1 < gap - 0.1f) { does.voice = 0; if (v.word.on[j] != 'k') does.apart = std::max (does.apart, 0.5f); } } }          // no voice between s and p
            breath1 = ! v.cold || n == 0 || v.tick / quick > at1 - breathes (v.word.on[0], v.word.on[1], (v.word.roll - 1) * v.word.every) - 0.03f; const auto from = moves (n ? v.word.on[0] : 0).first + at1, to1 = moves (n ? v.word.on[n - 1] : 0).second; const float there = ease ((v.tick / quick - from) / std::max (0.03f, to1 - from)); mx = v.fromX + (v.atX - v.fromX) * there; my = v.fromY + (v.atY - v.fromY) * there;
            if (! v.held && v.word.off[0] && v.began) { float from1 = 0; for (int j = 0; j < 3 && v.word.off[j]; ++j) { const char one = v.word.off[j]; const bool more = v.word.off[j + 1] != 0; const float* next = more ? ending (v.word, j + 1, woman) : nullptr; const float then = ! more ? 9.f : next != nullptr && next[15] > 0 ? next[15] : until (one); const char last = j > 0 ? v.word.off[j - 1] : 0; const float* shuts = ending (v.word, j, woman); close (one, v.tock - from1, then, last, woman, does, shuts TG_FINISH (v.word)); if (more) from1 += then; else { ends = v.tock < lasts (one, last, woman, shuts) + from1; hissing = hisses (one); puffs = one == 't' && (! last || glides (last)); } } }
            if (does.pull > 0) { mx += (does.pullX - mx) * does.pull; my += (does.pullY - my) * does.pull; }
            const auto dark = [] (float x, float y) { return (x > 0.6f || y < 0.4f) && y < 0.6f ? 1.f : 0.f; }; const float to2 = dark (v.atX, v.atY); does.calm = std::pow (woman ? 0.30f : 0.44f, v.held ? 0.5f * (dark (v.fromX, v.fromY) + to2) : to2);           // u, i and y are softer than the others, and next to them the same s sticks out. Between one of each it is half way, and stays there
        }
        const bool on = go && breath1 && (v.held || ! v.began || ends); v.let = v.held ? 0.f : v.let > 90 ? v.let : v.let + len; if (v.held) v.let = 0;
        v.loud += ((on ? 1.f : go ? 0.f : v.loud) - v.loud) * toward (v.let > 90 ? 0.004f : on ? c.attack : hissing ? std::min (c.release, 0.07f) : puffs ? std::min (c.release, kEndFade) : c.release);
        // the tune
        if (t.modest > 0) v.deep += (1 - t.modest * (1 - 1 / std::sqrt ((float) std::max (1, own ? 1 : crowd))) - v.deep) * toward (0.25f);
        v.wob += (c.rate * (1 + t.paces * c.spread * swing (v.seed, 7001)) * (1 + t.rateSwings * swing (v.seed, 2 * v.swings)) + t.rateDrift * stray (v, 3)) * len; if (v.steerFor > 0) { v.wob += v.steer * std::min (len, v.steerFor); v.steerFor -= len; } if (v.wob >= 1) ++v.swings; v.wob -= std::floor (v.wob);
        const auto* led = own && own->follow && ! own->follow->empty() ? own->follow : nullptr; const auto comes = [&] (float s) { return ease ((s - t.comesAt) / std::max (0.01f, t.comesIn)); };
        const float shake = led ? 0 : t.depth * (1 + t.depthSwings * (swing (v.seed, 2 * v.swings + 1) + (swing (v.seed, 2 * v.swings + 3) - swing (v.seed, 2 * v.swings + 1)) * ease (v.wob))) * c.vibrato * v.shake * v.deep * (comes (v.since) + t.carries * (comes (v.sings) - comes (v.since))) * std::sin (2 * kPi * v.wob), midi = led ? at (*led, (double) (end - own->born) / sr * 100) : v.from + (v.to - v.from) * gone (v, c, t), hz = 440 * std::exp2 ((midi + bendNow - 69) / 12 + ((led ? 0 : v.off + (t.drift + t.driftMore * c.spread) * stray (v, 0)) + shake) / 1200), octave = std::log2 (hz / 220);
        // the body
        v.arc += (t.swell * ease (v.since / std::max (0.02f, t.swellIn)) - t.eases * std::clamp ((v.since - t.swellIn) / std::max (0.02f, t.easesIn), 0.f, 1.f) - v.arc) * toward (0.06f);
        v.dip += (t.under * (1 - ease ((v.since + v.ahead) / std::max (0.02f, t.underIn * std::clamp (c.attack / 0.06f, 0.1f, 1.f)))) - v.dip) * toward (std::min (0.06f, c.attack));        // a quick attack stays quick
        const float e = std::clamp ((c.effort + 0.5f * (v.velocity - 0.7f) + v.eager + t.driftEffort * stray (v, 1) + t.vibEffort * shake + v.arc + t.higher * (midi - (woman ? 67 : 50)) / 12) * (1 - v.dip), 0.03f, 1.f), size = std::clamp (v.size * c.size, 0.75f, 4.f);
        const float push = (t.pushLow + t.pushMore * e) * v.loud * (woman ? t.pushHer : 1.f), much = does.voice * std::pow (v.loud, 0.7f) * (t.muchLow + t.muchMore * e) * std::exp2 (t.muchHigh * octave), open = (t.restLow + t.restSoft * (1 - e) + 0.3f * c.breath * c.breath) * 1e-3f + (1 - v.loud) * (1 - does.apart) * 0.35e-3f + does.apart * (woman ? t.wideHer : t.wideHim) * 1e-3f;
        // the mouth goes where it is asked to, with some weight; a high note opens it, or its lowest resonance would lie below the note
        const auto hat = [] (float a) { return std::max (0.f, 1 - 2 * std::abs (a)); }; const float wE = woman ? hat (mx) * hat ((my - 0.5f) * 2.2f) : 0.f, wO = woman ? hat (mx - 1) * hat (my - 0.5f) : 0.f, wU = woman ? hat (mx - 1) * hat (my) : 0.f;
        const float high = t.opens * ease ((hz - t.opensAt) / t.opensIn), tx = mx + wE * t.moveEx + wO * t.moveOx + wU * t.moveUx + v.dx + 0.16f * c.wander * stray (v, 2), ty0 = my + wE * t.moveEy + wO * t.moveOy + wU * t.moveUy + v.dy + 0.16f * c.wander * stray (v, 4), ty = ty0 + (1 - ty0) * high, k1 = toward (v.talks ? 0.008f : t.moves * (1 + 0.6f * v.shake)); v.x1 += (std::clamp (tx, 0.f, 1.f) - v.x1) * k1; v.y1 += (std::clamp (ty, 0.f, 1.f) - v.y1) * k1; v.x += (v.x1 - v.x) * k1; v.y += (v.y1 - v.y) * k1;
        const float gx = std::clamp (v.x, 0.f, 1.f) * (kAcross - 1), gy = std::clamp (v.y, 0.f, 1.f) * (kDown - 1); const int ix = std::min ((int) gx, kAcross - 2), iy = std::min ((int) gy, kDown - 2); const float ax = gx - ix, ay = gy - iy; const int node = iy * kAcross + ix; float mouth = (1 - ay) * ((1 - ax) * p.mouth[(size_t) node] + ax * p.mouth[(size_t) node + 1]) + ay * ((1 - ax) * p.mouth[(size_t) (node + kAcross)] + ax * p.mouth[(size_t) (node + kAcross) + 1]);
        if (v.talks && p.speaks) for (int j = 0; j < 2; ++j) if (does.which[j] >= 0)
        {
            const float cx = gx * 0.25f, cy = gy * 0.25f; const int jx = std::min ((int) cx, 1), jy = std::min ((int) cy, 1); const float bx = cx - (float) jx, by = cy - (float) jy; const float* a = p.areas.data() + does.which[j] * 9 + jy * 3 + jx; mouth += does.much[j] * ((1 - by) * ((1 - bx) * a[0] + bx * a[1]) + by * ((1 - bx) * a[3] + bx * a[4]) - mouth);
        }
        const float lam = std::min (0.577f, (float) (kSpeed * dt / (kCell * 1e-3 * size))), carry = t.plug * lam * std::sqrt (2 * kPi / std::max (0.5f, mouth)), per = hz * dt;
        if (std::exchange (afresh[(size_t) k], false)) v.fresh = true;
        v.newest = (v.newest + 1) % 3; const auto was = [&] (float& old, float x) { const float a = v.fresh ? x : old; old = x; return a; };
        q = {}; q.slot = (uint32_t) k; q.cells = (uint32_t) p.cells; q.links = linksAt[(size_t) v.body]; q.nodes = nodesAt[(size_t) v.body]; q.seed = v.seed * 2654435761u + (uint32_t) ((stream->turns() - (own ? own->born / kChunk : 0)) * 7919); if (v.fresh) q.seed = v.seed; q.fresh = v.fresh; q.newest = (uint32_t) v.newest; q.node = (uint32_t) node; q.wx = ax; q.wy = ay;
        q.lam0 = was (v.lam, lam); q.lam1 = lam; q.carry0 = was (v.carry, carry); q.carry1 = carry; q.hz0 = was (v.hz, per); q.hz1 = per; q.push0 = v.fresh ? 0 : v.push; q.push1 = v.push = push; q.much0 = v.fresh ? 0 : v.much; q.much1 = v.much = much; q.open0 = was (v.open, open); q.open1 = open;
        q.start = start; const float real = 1 - std::clamp (c.twang, 0.f, 1.f); q.zip = real * (woman ? t.zipHer : t.zipHim); q.skew = real * (woman ? t.skewHer : t.skewHim); q.behind = 0.12e-3f + real * ((woman ? t.behindHer : t.behindHim) * 1e-3f - 0.12e-3f) + open; q.jitter = t.jitter; q.shimmer = t.shimmer; q.give = t.wallGive; q.slow = t.wallSlow; q.rub = t.rub; q.soak = t.soak; q.dice = v.seed; q.pockets = v.pockets = v.fresh ? c.pockets : v.pockets + (c.pockets - v.pockets) * toward (0.03f); if (std::abs (v.pockets - c.pockets) < 1e-4f) q.pockets = v.pockets = c.pockets;            // set against 20 real singers, see IDEAS.md
        if (v.talks && p.speaks)
        {
            const uint32_t cells = (uint32_t) p.cells; q.said = q.nodes + 2 * kNodes * cells * kSides * 2; q.nose = q.links + cells * (12 + 4 * kLetters); if (does.which[0] >= 0) { q.says0 = (uint32_t) does.which[0]; q.mouth0 = does.much[0]; } if (does.which[1] >= 0) { q.says1 = (uint32_t) does.which[1]; q.mouth1 = does.much[1]; } if (q.says1 != 0xffffffffu && q.mouth1 < q.mouth0) { std::swap (q.says0, q.says1); std::swap (q.mouth0, q.mouth1); } if (does.both) q.mouth1 = -q.mouth1;
            // the narrow place of whichever mouth is closest to being one
            int gate = -1; float most = 0; for (int j = 0; j < 2; ++j) if (const int w1 = does.which[j]; w1 >= 0 && p.facts[(size_t) w1 * 8 + 1] > 0 && kLetter[w1] != 'l' && kLetter[w1] != 'm' && does.much[j] > most) { most = does.much[j]; gate = w1; }
            for (int j = 0; j < 2; ++j) if (gate >= 0 && kLetter[gate] == 't' && does.which[j] >= 0 && hisses (kLetter[does.which[j]]) && does.much[j] > 0.5f) gate = does.which[j];        // t lets go through an s: its narrow place takes over while the mouth is still shut, or the change is a tick
            if (does.both) for (int j = 0; j < 2; ++j) if (does.which[j] >= 0 && kLetter[does.which[j]] == 'k' && does.much[j] > 0.98f) gate = does.which[j];        // the back of the tongue holds the breath for as long as it is up
            // What a narrow place holds back comes in and goes out over one step (5 ms), never all at once: that was a bang of a hundredth of a second, as loud as it gets, when one letter's place was still nearly shut as the next one's took over ("lake fell", one singer).
            // So from one that is open to another: first the old one goes, then the new one comes. While the mouth is shut they may change at once
            bool enters = false, goes = false; { const int was1 = v.gate; const bool atOnce = gate >= 0 && most >= 0.98f && ! does.both; if (was1 >= 0 && was1 != gate && ! atOnce) { goes = true; gate = was1; } else enters = was1 < 0 && gate >= 0; v.gate = goes ? -1 : gate; }
            q.opener = v.opener; q.sunk = (uint32_t) ((3 * kMost + 2 * k) * kRoom); v.opener = false; q.gated = gate < 0 ? 0 : goes ? 2 : enters ? 3 : 1; float loud1 = 0; if (gate >= 0) { const float* a = p.facts.data() + gate * 8; q.gates = q.links + cells * (12 + 4 * (uint32_t) gate); q.tight = a[0]; q.beyond = a[1]; q.jet1 = a[2]; q.jet2 = a[3]; q.low = std::max (std::min (a[4], does.base), does.floor); q.high = std::min (a[5], does.top); loud1 = a[6] * (kLetter[gate] == 'S' ? std::sqrt (does.calm) : does.calm) * does.pop[(size_t) gate] * t.loudHiss; if (kLetter[gate] == 'k') { const float front = 1 + 0.8f * (1 - std::clamp (v.x, 0.f, 1.f)); q.low *= front; q.high *= front; } }
            if (goes) loud1 = 0;
            q.velum0 = was (v.velum, t.port * does.velum); q.velum1 = v.velum; q.sigh0 = was (v.sigh, t.loudSigh * std::min (1.f, does.apart * 4)); q.sigh1 = v.sigh; q.hiss0 = was (v.hiss, loud1); q.hiss1 = loud1; q.puff = t.loudPuff * does.puff; q.dark = t.darkSigh;
        }
        q.lag = woman ? t.lagHer : t.lagHim; q.length = woman ? 10e-3f : 14e-3f; q.swing = (woman ? t.swingHer : t.swingHim) * 1e-3f; q.thick = (woman ? t.thickHer : t.thickHim) * 1e-3f; q.rough = 2.5e-6f * (t.rough + 6 * c.breath);
        // Singers in a choir listen to each other: high notes and open mouths, which carry further, hold back a little
        const float* spot = woman ? &t.herI : &t.himI; const float sx = 2 * std::clamp (v.x, 0.f, 1.f), sy = 2 * std::clamp (v.y, 0.f, 1.f); const int px = std::min ((int) sx, 1), py = std::min ((int) sy, 1); const auto row = [&] (int j) { return spot[j * 3 + px] + (spot[j * 3 + px + 1] - spot[j * 3 + px]) * (sx - (float) px); }; const float extra = row (py) + (row (py + 1) - row (py)) * (sy - (float) py), more = extra == 0 ? 1.f : std::pow (10.f, extra * 0.05f);
        const float pan = std::clamp (v.pan * c.width, -1.f, 1.f) * 0.8f, g = v.over ? 0.f : 3.f * c.level * std::pow ((float) std::max (1, c.people), -0.4f) * (woman ? std::exp2 (-t.fallHer * (midi - 67)) : std::exp2 (-t.fallHim * (midi - 50))) * more * (1.6f - 0.6f * std::clamp (v.y, 0.f, 1.f)), l = g * std::cos ((pan + 1) * kPi / 4), r = g * std::sin ((pan + 1) * kPi / 4); const auto n = (size_t) note1.n++;
        note1.slot[n] = k; note1.body[n] = v.body; note1.fresh[n] = v.fresh; note1.l0[n] = v.fresh ? l : v.left; note1.l1[n] = v.left = l; note1.r0[n] = v.fresh ? r : v.right; note1.r1[n] = v.right = r; note1.g0[n] = v.fresh ? g : v.gain; note1.g1[n] = v.gain = g; v.fresh = false;
        w.on = true; w.key = v.key; w.body = v.body; w.loud = v.loud; w.across = v.x; w.open = v.y; w.size = size; w.pockets = v.pockets;
        if (v.over) { v.on = v.over = false; v.key = -1; } else if (! on && v.loud < 0.002f && v.since > 0) v.over = true;
    }
    note1.talkers = talkers; sounding = note1.n; const uint32_t n = (uint32_t) note1.n, m = (uint32_t) talkers, plain = n - m, sizes[9] { kRoom / 64, n, n ? 1u : 0u, plain, plain ? 1u : 0u, 1, m, m ? 1u : 0u, 1 }; std::memcpy (to + kSizes, sizes, 36); steady.talkers = plain; std::copy_n (talk.begin(), talkers, who + plain);
}

// a singer's own sound, a little stronger around 1.2 kHz if the numbers say so. Straight from the card if not
const float* Engine::warm (const float* from, int singer, int body, bool fresh, const Tune& t)
{
    const float dB = body % 2 ? t.warmHer : t.warmHim; if (dB == 0) return from;
    auto& z = warmth[(size_t) singer]; if (fresh) z = {}; const float a = std::pow (10.f, dB / 40), g = std::tan (kPi * t.warmAt / (float) (sr * perSample)), k = 1 / (t.warmWide * a), a1 = 1 / (1 + g * (g + k)), a2 = g * a1, a3 = g * a2, much = k * (a * a - 1);
    for (int i = 0; i < steps; ++i) { const float v3 = from[i] - z[1], v1 = a1 * z[0] + a2 * v3, v2 = z[1] + a2 * z[0] + a3 * v3; z[0] = 2 * v1 - z[0]; z[1] = 2 * v2 - z[1]; warmed[(size_t) i] = from[i] + much * v1; }
    return warmed.data();
}

float Engine::unthump (float x, std::array<float, 4>& z) const
{
    const float g = std::tan (kPi * 60 / (float) sr); int j = 0; for (const float r : { 1.8478f, 0.7654f }) { auto &a = z[(size_t) j], &b = z[(size_t) j + 1]; const float h = 1 / (1 + g * (g + r)), v1 = h * (a + g * (x - b)), v2 = b + g * v1; a = 2 * v1 - a; b = 2 * v2 - b; x = x - r * v1 - v2; j += 2; } return x;
}

void Engine::finish (int slot, float* const* out)
{
    const float* x = line->out<float> (slot); const auto& s = sent[(size_t) slot]; if (s.talkers > 0) spoke = true; else if (s.n == 0 && spoke) { spoke = false; thump = {}; } const int h = kReach * perSample;
    for (auto& m : mix) { std::copy (m.begin() + steps, m.end(), m.begin()); std::fill (m.end() - steps, m.end(), 0.f); }
    // Nobody should ever blow up. But one number that is none would stay in every filter behind it, and the plugin would be silent for good: so that singer is left out, and takes a new breath
    for (int k = 0; k < s.n; ++k) { const auto one = (size_t) s.slot[(size_t) k]; const float* from = x + one * kLongest; bool fine = true; for (int i = 0; i < steps; ++i) fine &= std::abs (from[i]) < 2e4f; broken[one] = ! fine; if (! fine) { afresh[one] = true; warmth[one] = {}; } }
    for (int k = 0; k < s.n; ++k)
    {
        const auto j = (size_t) k; if (broken[(size_t) s.slot[j]]) continue; const float* from = lanes.empty() ? warm (x + (size_t) s.slot[j] * kLongest, s.slot[j], s.body[j], s.fresh[j], tune) : x + (size_t) s.slot[j] * kLongest; float *l = mix[0].data() + 2 * h, *r = mix[1].data() + 2 * h; const float dl = (s.l1[j] - s.l0[j]) / steps, dr = (s.r1[j] - s.r0[j]) / steps, l0 = s.l0[j], r0 = s.r0[j];
        for (int i = 0; i < steps; ++i) { l[i] += from[i] * (l0 + dl * (float) i); r[i] += from[i] * (r0 + dr * (float) i); }
    }
    const float dull = 1 - std::exp (-2 * kPi * tune.dullAt / (float) sr), top0 = topNow; topNow = tune.dullTo - 0.18f * std::clamp (kept.c.twang, 0.f, 1.f);
    for (size_t c = 0; c < 2; ++c)
    {
        float* to = halved ? half[c].data() : out[c];
        for (int i = 0; i < kChunk; ++i)
        {
            const float* m = mix[c].data() + i * perSample; float v = 0; for (int k = 0; k <= 2 * h; ++k) v += fir[(size_t) k] * m[k];
            // Above about 5 kHz these throats are some 4 to 7 dB brighter than recordings of singers: real skin and folds are softer. Corrected by hand
            soft[c][0] += (v - soft[c][0]) * dull; soft[c][1] += (soft[c][0] - soft[c][1]) * dull; to[i] = soft[c][1] + (top0 + (topNow - top0) * (float) i / kChunk) * (v - soft[c][1]);
        }
        if (spoke) for (int i = 0; i < kChunk; ++i) to[i] = unthump (to[i], thump[c]);
        if (halved) up[c].run (half[c].data(), 1, out[c]);
    }
    for (int j = 0; j < (int) lanes.size(); ++j)
    {
        auto& z = lanes[(size_t) j]; auto& m = z.mix; std::copy (m.begin() + steps, m.end(), m.begin()); std::fill (m.end() - steps, m.end(), 0.f); const float soften = 1 - std::exp (-2 * kPi * z.t.dullAt / (float) sr);
        for (int k = 0; k < s.n; ++k) if (s.slot[(size_t) k] % kLanes == j && ! broken[(size_t) s.slot[(size_t) k]]) { const float *from = warm (x + (size_t) s.slot[(size_t) k] * kLongest, s.slot[(size_t) k], s.body[(size_t) k], s.fresh[(size_t) k], z.t), g0 = s.g0[(size_t) k], dg = (s.g1[(size_t) k] - g0) / steps; for (int i = 0; i < steps; ++i) m[(size_t) (2 * h + i)] += from[i] * (g0 + dg * (float) i); }
        for (int i = 0; i < kChunk; ++i) { const float* a = m.data() + i * perSample; float v = 0; for (int k = 0; k <= 2 * h; ++k) v += fir[(size_t) k] * a[k]; z.soft[0] += (v - z.soft[0]) * soften; z.soft[1] += (z.soft[0] - z.soft[1]) * soften; const float y = z.soft[1] + z.t.dullTo * (v - z.soft[1]); z.heard.push_back (spoke ? unthump (y, z.thump) : y); }
    }
}
} // namespace tg
