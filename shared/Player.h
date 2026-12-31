#pragma once
// Play: the plugin plays something by itself, so you can listen with both hands on the knobs. It follows the song's tempo, and the song
// itself while that is running. As in the rest of the family it is never saved as on, and it stays out of whatever the host exports.
//
//  Player     phrases of notes, for instruments
//  DemoLoop   a clap, drums or plucked strings on the way in, for effects
//  Arp        turns held keys into a run of notes
#include <juce_audio_processors/juce_audio_processors.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <vector>

namespace tf
{
struct Beat { double at = 0, perSample = 0; bool rolling = false; };        // where the song is, in quarter notes

inline Beat beatOf (juce::AudioPlayHead* head, double sr)
{
    Beat b; double bpm = 100;
    if (head != nullptr) if (auto p = head->getPosition())
    {
        if (auto t = p->getBpm(); t && *t > 1) bpm = *t;
        if (p->getIsPlaying()) if (auto q = p->getPpqPosition()) { b.at = *q; b.rolling = true; }
    }
    b.perSample = bpm / 60.0 / sr;
    return b;
}

struct PhraseNote { double at, len; int key; float vel; };
struct Phrase { const char* name; double beats; std::vector<PhraseNote> notes; std::vector<std::pair<double, double>> foot {}; };      // foot: when the pedal goes down, and when it comes up

class Player
{
public:
    explicit Player (const std::vector<Phrase>& p) : phrases (p) { sounding.reserve (64); }
    std::atomic<bool> on { false };
    std::atomic<int> which { 0 };
    const std::vector<Phrase>& phrases;

    void run (juce::MidiBuffer& out, int n, double sr, juce::AudioPlayHead* head, bool exporting)
    {
        const bool playing = on.load() && ! exporting; const int now = juce::jlimit (0, (int) phrases.size() - 1, which.load());
        if (! playing) { stop (out); beat = 0; return; }
        auto b = beatOf (head, sr);
        if (! b.rolling) b.at = beat;
        if (now != seen || std::abs (b.at - beat) > 0.05) stop (out);
        seen = now;
        const double end = b.at + n * b.perSample;
        auto place = [&] (double t) { return juce::jlimit (0, n - 1, (int) ((t - b.at) / b.perSample)); };
        for (size_t i = 0; i < sounding.size();) if (sounding[i].until < end) { out.addEvent (juce::MidiMessage::noteOff (1, sounding[i].key), place (sounding[i].until)); sounding[i] = sounding.back(); sounding.pop_back(); } else ++i;
        const auto& p = phrases[(size_t) now];
        for (const auto& [down, up] : p.foot) for (const bool d : { false, true })
        {
            const double x = d ? down : up, t = x + std::ceil ((b.at - x) / p.beats - 1e-9) * p.beats;
            if (t < end - 1e-9 * p.beats && d != foot) { out.addEvent (juce::MidiMessage::controllerEvent (1, 64, d ? 127 : 0), place (t)); foot = d; }
        }
        for (const auto& x : p.notes)
        {
            const double t = x.at + std::ceil ((b.at - x.at) / p.beats - 1e-9) * p.beats;
            if (t < end - 1e-9 * p.beats && sounding.size() < 60) { out.addEvent (juce::MidiMessage::noteOn (1, x.key, x.vel), place (t)); sounding.push_back ({ x.key, t + x.len }); }
        }
        beat = end;
    }

private:
    void stop (juce::MidiBuffer& out) { for (auto& s : sounding) out.addEvent (juce::MidiMessage::noteOff (1, s.key), 0); sounding.clear(); if (foot) out.addEvent (juce::MidiMessage::controllerEvent (1, 64, 0), 0); foot = false; }
    struct Sounding { int key; double until; };
    std::vector<Sounding> sounding;
    double beat = 0; int seen = 0; bool foot = false;
};

class DemoLoop
{
public:
    static juce::StringArray names() { return { "A clap", "Drums", "Strings" }; }
    std::atomic<bool> on { false };
    std::atomic<int> which { 1 };

    void prepare (double rate)
    {
        if (rate == sr && ! loops[0].empty()) return;
        sr = rate; at = 0; level = 0;
        const double beat = 60.0 / 96;
        juce::Random rnd (7);
        auto voice = [&] (std::vector<float>& to, double start, double secs, auto&& f) { const auto a = (size_t) (start * sr); for (size_t i = 0; i < (size_t) (secs * sr); ++i) to[(a + i) % to.size()] += (float) f ((double) i / sr); };
        loops[0].assign ((size_t) (sr * beat * 4), 0.f); for (int k = 1; k < 3; ++k) loops[(size_t) k].assign ((size_t) (sr * beat * 8), 0.f);
        for (double late : { 0.0, 0.009, 0.019 }) { double lp = 0, hp = 0; voice (loops[0], late, 0.12, [&] (double t) { const double w = rnd.nextDouble() * 2 - 1; lp += (w - lp) * 0.35; hp += (lp - hp) * 0.08; return 1.1 * (lp - hp) * std::exp (-t * (late > 0.015 ? 45 : 160)); }); }
        for (int s = 0; s < 32; ++s)
        {
            const double t0 = s * beat / 4; const int k = s % 16;
            if (k == 0 || k == 7 || k == 10) { double ph = 0; voice (loops[1], t0, 0.4, [&] (double t) { ph += (46 + 150 * std::exp (-t * 40)) / sr; return (k ? 0.5 : 0.65) * std::sin (6.28318 * ph) * std::exp (-t * 9) * std::min (1.0, t * 2000); }); }
            if (k == 4 || k == 12) { double lp = 0; voice (loops[1], t0, 0.25, [&] (double t) { const double w = rnd.nextDouble() * 2 - 1; lp += (w - lp) * 0.5; return 0.5 * (0.6 * (w - 0.5 * lp) * std::exp (-t * 21) + 0.6 * std::sin (6.28318 * 188 * t) * std::exp (-t * 27)); }); }
            { double a = 0, b = 0; const double len = k % 4 == 2 ? 0.045 : 0.014, g = k % 4 == 2 ? 0.14 : k % 2 ? 0.05 : 0.08; voice (loops[1], t0, 0.2, [&] (double t) { const double w = rnd.nextDouble() * 2 - 1, h = w - 2 * a + b; b = a; a = w; return g * h * std::exp (-t / len); }); }
        }
        const int line[] = { 57, 64, 69, 72, 71, 64, 60, 64, 53, 60, 65, 69, 67, 60, 57, 60 };
        for (int s = 0; s < 16; ++s) { const double f = 440 * std::exp2 ((line[s] - 69) / 12.0); voice (loops[2], s * beat / 2, 1.3, [&] (double t) { double v = 0; for (int h = 1; h < 9; ++h) v += std::sin (6.28318 * f * h * (1 + 0.0004 * h * h) * t) * std::exp (-t * (2.5 + h * 1.9)) / h; return 0.28 * v * std::min (1.0, t * 900) * std::min (1.0, (1.3 - t) * 40); }); }
    }

    void run (juce::AudioBuffer<float>& b, bool exporting)
    {
        const float to = on.load() && ! exporting ? 1.f : 0.f;
        if (to == 0 && level < 1e-4f) { level = 0; at = 0; return; }
        const auto& l = loops[(size_t) juce::jlimit (0, 2, which.load())]; if (l.empty()) return;
        for (int i = 0; i < b.getNumSamples(); ++i) { level += (to - level) * 0.003f; const float v = l[at % l.size()] * level; ++at; for (int ch = 0; ch < juce::jmin (2, b.getNumChannels()); ++ch) b.addSample (ch, i, v); }
    }

private:
    std::array<std::vector<float>, 3> loops; double sr = 0; size_t at = 0; float level = 0;
};

class Arp
{
public:
    static juce::StringArray ways() { return { "As played", "Up", "Down", "Up and down", "At random" }; }
    static juce::StringArray rates() { return { "1/4", "1/8", "1/8 T", "1/16", "1/16 T", "1/32" }; }
    void reset() { held.clear(); ringing = -1; beat = 0; next = 0; step = 0; }

    // `in` becomes what the instrument should hear
    void run (juce::MidiBuffer& in, int n, double sr, juce::AudioPlayHead* head, int way, int rate)
    {
        if (way == 0) { if (was != 0) { out.clear(); if (ringing >= 0) out.addEvent (juce::MidiMessage::noteOff (1, ringing), 0); reset(); out.addEvents (in, 0, n, 0); in.swapWith (out); was = 0; } return; }
        if (was == 0) { out.clear(); for (int k = 0; k < 128; ++k) out.addEvent (juce::MidiMessage::noteOff (1, k), 0); held.clear(); } else out.clear();
        was = way;
        static const double lengths[] = { 1, 0.5, 1.0 / 3, 0.25, 1.0 / 6, 0.125 };
        const double each = lengths[juce::jlimit (0, 5, rate)];
        auto b = beatOf (head, sr); if (! b.rolling) b.at = beat;
        if (std::abs (b.at - beat) > 0.05 || std::exchange (last, each) != each) next = std::ceil (b.at / each - 1e-6) * each;
        const double end = b.at + n * b.perSample;
        auto place = [&] (double t) { return juce::jlimit (0, n - 1, (int) ((t - b.at) / b.perSample)); };
        for (const auto m : in)
        {
            const auto e = m.getMessage();
            if (e.isNoteOn())
            {
                if (held.empty()) { step = 0; if (! b.rolling) next = b.at + m.samplePosition * b.perSample; }      // begin with the key, unless there is a song to be in time with
                std::erase_if (held, [&] (const Key& k) { return k.key == e.getNoteNumber(); });
                if (held.size() < 32) held.push_back ({ e.getNoteNumber(), e.getFloatVelocity() });
                std::sort (held.begin(), held.end(), [] (const Key& x, const Key& y) { return x.key < y.key; });
            }
            else if (e.isNoteOff()) std::erase_if (held, [&] (const Key& k) { return k.key == e.getNoteNumber(); });
            else { if (e.isAllNotesOff() || e.isAllSoundOff()) held.clear(); out.addEvent (e, m.samplePosition); }
        }
        if (ringing >= 0 && (off < end || held.empty())) { out.addEvent (juce::MidiMessage::noteOff (1, ringing), held.empty() ? n - 1 : place (off)); ringing = -1; }
        if (next < b.at - each) next = std::ceil (b.at / each - 1e-6) * each;
        for (; next < end; next += each)
        {
            if (held.empty()) continue;
            const int c = (int) held.size(), round = way == 3 ? juce::jmax (1, 2 * c - 2) : c; const int s = step++ % round;
            const auto k = held[(size_t) (way == 1 ? s : way == 2 ? c - 1 - s : way == 3 ? (s < c ? s : round - s) : rnd.nextInt (c))];
            const int at = place (next);
            if (ringing >= 0) out.addEvent (juce::MidiMessage::noteOff (1, ringing), at);
            out.addEvent (juce::MidiMessage::noteOn (1, k.key, k.vel), at); ringing = k.key; off = next + each * 0.92;
            if (off < end) { out.addEvent (juce::MidiMessage::noteOff (1, ringing), juce::jmax (at + 1, place (off))); ringing = -1; }
        }
        beat = end; in.swapWith (out);
    }

private:
    struct Key { int key; float vel; };
    std::vector<Key> held; juce::MidiBuffer out; juce::Random rnd { 11 };
    double beat = 0, next = 0, off = 0, last = 0; int ringing = -1, step = 0, was = 0;
};
} // namespace tf
