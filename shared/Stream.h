#pragma once
// Turns a host's odd-sized audio blocks into steady chunks for the card, and hands the answers back a fixed time later.
//
// A chunk is sent the moment it is full. Its answer is not needed until `grace` chunks later, so normally the card is
// done long before anyone asks. If it is not done in time that is counted and covered up: a late chunk is never waited
// for beyond a fraction of a block, because that would stall the whole project instead of one plugin.
//
// Now and then something else on the computer holds the card up for 40 or 50 ms; nothing a plugin does can prevent it.
// So the cover matters: the last moment of sound is played on, backwards and forwards, which for a room or a crowd is
// very hard to tell from the real thing. A plugin that knows better can say so (see Worker::cover).
// When the host renders to a file nothing is ever late: it simply waits.
#include "Gpu.h"
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <vector>

namespace tf
{
// what the window shows about the card, written by the audio thread
struct Stats
{
    static constexpr int kHistory = 256;
    std::array<std::atomic<float>, kHistory> run {}, round {};
    std::atomic<int> at { 0 }, late { 0 };
    std::atomic<float> budget { 1.f };      // how long a chunk of sound lasts, ms
    void add (float runMs, float roundMs)
    {
        const int i = at.load();
        run[(size_t) i] = runMs; round[(size_t) i] = roundMs;
        at = (i + 1) % kHistory;
    }
};

// One sample that is not a number, from a broken plugin earlier in the chain, would stay in a room or a compressor for good.
// Asked of the bits, because the engines are built with /fp:fast, which takes it for granted that there is no such thing
inline float sane (float v) { return (std::bit_cast<uint32_t> (v) & 0x7f800000u) == 0x7f800000u ? 0.f : std::clamp (v, -1000.f, 1000.f); }

struct Worker
{
    virtual ~Worker() = default;
    virtual void fill (int slot, const float* const* in) = 0;       // a chunk of input is ready: write this slot's numbers
    virtual void finish (int slot, float* const* out) = 0;          // the card is done: make a chunk of output from this slot
    // it is not done, or the card is gone. `dry` is the sound that went in, as late as the answer would have been. True: made something up
    virtual bool cover (const float* const* dry, float* const* out) { (void) dry; (void) out; return false; }
    // nothing goes in, nothing rings: then the card can rest, and a plugin in a silent track costs nothing. Asked once for every chunk
    virtual bool resting (const float* const* in) { (void) in; return false; }
    virtual int settles() const { return 0; }                       // after a gap, this many samples of `finish` are still mixed up with what came before it
    virtual int extraDelay() const { return 0; }                    // how much later than the chunks themselves this worker's sound is
};

class Stream
{
public:
    Stream (Line& l, Worker& w, Stats& st, int chunkSize, int graceChunks, double sampleRate)
        : line (l), worker (w), stats (st), chunk (chunkSize), grace (graceChunks), chunkMs (chunkSize / sampleRate * 1000.0),
          pending ((size_t) (graceChunks + 1), kRest)          // nothing has been asked for yet, so nothing is late: the first chunk is not faded in as after a gap
    {
        for (auto& b : in) b.assign ((size_t) chunk, 0.f);
        for (auto& b : out) b.assign ((size_t) chunk, 0.f);
        for (auto& b : went) b.assign ((size_t) (latency() + w.extraDelay()), 0.f);
        stats.budget = (float) chunkMs;
    }

    // A host with long blocks hands over several chunks at the same instant. The later ones must not need the earlier ones
    // at once, or there is no time left to work in: measured, that made exactly one chunk late in every block
    // And never less than two for something that is played or lies on a whole mix: a card with little to do is clocked down by its
    // driver, and the same job was seen to go from 0.23 to 1.60 ms from one minute to the next
    // A Mac's chip slows down even more to save power: on an M4 Pro 14 of 4,675 chunks came back later than after two, so it gets three
   #if defined (__APPLE__)
    static constexpr int kLeast = 3;
   #else
    static constexpr int kLeast = 2;
   #endif
    static int graceFor (int block, int chunkSize, int least = kLeast) { return std::max (least, (block + chunkSize - 1) / chunkSize); }
    static std::atomic<int>& testLate() { static std::atomic<int> n { 0 }; return n; }     // checks only: treat this many chunks as late
    static bool pretendLate() { int n = testLate().load(); return n > 0 && testLate().compare_exchange_strong (n, n - 1); }
    static int slotsFor (int graceChunks) { return graceChunks + 3; }
    int latency() const { return chunk * (1 + grace); }
    int64_t turns() const { return count; }          // chunks finished before the one being filled in now

    void process (const float* const* src, float* const* dst, int n, bool offline)
    {
        int at = 0;
        while (at < n)
        {
            const int m = std::min (n - at, chunk - fill);
            for (int c = 0; c < 2; ++c)
            {
                if (src != nullptr) std::transform (src[c] + at, src[c] + at + m, in[(size_t) c].data() + fill, sane); else std::fill_n (in[(size_t) c].data() + fill, m, 0.f);
                std::copy_n (out[(size_t) c].data() + fill, m, dst[c] + at);
            }
            fill += m; at += m;
            if (fill == chunk) { turn (offline); fill = 0; }
        }
    }

private:
    void turn (bool offline)
    {
        // Not every host says so when it exports. One that has been handed much more sound than time has passed is not playing
        // to anybody, so there is no hurry: wait for the card as in an announced export
        const double clock = nowMs(); ahead = std::max (0.0, ahead - (clock - lastTurn)) + chunkMs; lastTurn = clock;
        offline = offline || ahead > 150.0 + 4 * chunkMs;
        // send this chunk
        const float* ins[] = { in[0].data(), in[1].data() };
        for (size_t c = 0; c < 2; ++c) { std::copy (went[c].begin() + chunk, went[c].end(), went[c].begin()); std::copy (in[c].begin(), in[c].end(), went[c].end() - chunk); }
        // An export hands in one chunk at a time. With a row of them waiting the card never got to other programs: one that played live beside it
        // had nine chunks in ten late, and Windows restarted the driver's engine. This way: none, and the export takes a tenth longer
        const int slot = next;
        int sent = kRest;
        const bool here = ! line.lost();
        if (! worker.resting (ins)) sent = -1;
        if (here && sent != kRest && line.wait (slot, offline ? 4000.0 : 0.0)) { worker.fill (slot, ins); line.send (slot); if (offline) line.wait (slot, 4000.0); sent = slot; next = (next + 1) % line.slots(); }
        // the row of chunks under way; the oldest is the one due now
        std::rotate (pending.begin(), pending.begin() + 1, pending.end());
        pending.back() = sent;
        const int due = pending.front();
        ++count;

        float* outs[] = { out[0].data(), out[1].data() };
        if (due == kRest)
        {
            for (auto& b : out) std::fill (b.begin(), b.end(), 0.f);
            for (auto& p : past) p.fill (0.f);
            stats.add (0, 0); gap = false; back = 0;
            return;
        }
        const bool ok = ! pretendLate() && here && due >= 0 && line.wait (due, offline ? 4000.0 : chunkMs * 0.4) && ! line.lost();
        if (ok)
        {
            worker.finish (due, outs);
            const auto t = line.times (due);
            stats.add ((float) t.run, (float) t.round);
            if (gap)
            {
                const int wait = std::min (chunk / 2, worker.settles()), over = std::min (chunk - wait, 192);
                for (int i = 0; i < wait + over; ++i) { const float w = i < wait ? 0.f : (i - wait + 0.5f) / over; const auto k = again(); for (size_t c = 0; c < 2; ++c) out[c][(size_t) i] = out[c][(size_t) i] * w + k[c] * (1 - w); }
            }
            gap = false; back = 0; tired = 1;
            for (int i = 0; i < chunk; ++i) { for (size_t c = 0; c < 2; ++c) past[c][(size_t) mark] = out[c][(size_t) i]; mark = (mark + 1) % kPast; }
        }
        else
        {
            ++stats.late;
            const float* dry[] = { went[0].data(), went[1].data() };
            if (! worker.cover (dry, outs)) { for (int i = 0; i < chunk; ++i) { const auto k = again(); for (size_t c = 0; c < 2; ++c) out[c][(size_t) i] = k[c]; } gap = true; }
        }
    }

    // the next sample of the last moment, played back and forth, and fading away if the card never returns
    std::array<float, 2> again()
    {
        // It turns round like something with weight: slower, back, faster. Turning from one sample to the next is a corner one can hear
        constexpr int kEnd = kPast - 4, kSoft = 40, kLet = 64;
        const int lap = back % (2 * kEnd), turn = lap < kEnd / 2 ? 0 : lap < kEnd + kEnd / 2 ? kEnd : 2 * kEnd; float away = (float) std::abs (lap - turn);
        if (away < kSoft && back > kSoft) away = (away * away + kSoft * kSoft) / (2.f * kSoft);
        const float from = 1 + (turn == kEnd ? (float) kEnd - away : away); const int whole = (int) from; const float f = from - (float) whole;
        std::array<float, 2> got {};
        for (size_t c = 0; c < 2; ++c)
        {
            auto x = [&] (int k) { return past[c][(size_t) ((mark - 1 - k + 2 * kPast) % kPast)]; };
            const float a = x (whole - 1), b = x (whole), d = x (whole + 1), e = x (whole + 2), m = 0.5f * (d - a), n = 0.5f * (e - b);
            got[c] = b + f * (m + f * (3 * (d - b) - 2 * m - n + f * (2 * (b - d) + m + n)));
            // and at the very start it first goes on the way it was going
            if (back < kLet) { const float t = (back + 0.5f) / kLet, w = t * t * (3 - 2 * t), on = x (0) + (x (0) - x (1)) * 8 * (1 - std::exp (-(float) (back + 1) / 8)); got[c] = on * (1 - w) + got[c] * w; }
            got[c] *= tired;
        }
        if (++back > kPast * 2) tired *= 0.9993f;
        return got;
    }

    static constexpr int kPast = 2048, kRest = -2;
    Line& line; Worker& worker; Stats& stats;
    int chunk, grace, fill = 0, next = 0;
    int64_t count = 0;
    double chunkMs, ahead = 0, lastTurn = 0;
    std::vector<int> pending;
    std::array<std::vector<float>, 2> in, out, went;         // went: what came in, as far back as the answers are
    std::array<std::array<float, kPast>, 2> past {};
    int mark = 0, back = 0; float tired = 1;
    bool gap = false;
};
} // namespace tf
