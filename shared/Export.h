#pragma once
// WAV files, for the plugins that make sound.
//
// Two ways to one. What you just played is always kept, a minute of it, exactly as it came out. A phrase, a loop or a single note is
// played again by a second plugin with the same settings that nobody hears, as fast as the card can, so your own playing goes on meanwhile.
#include <juce_audio_formats/juce_audio_formats.h>
#include <bitset>
#include <functional>
#include "FamBase.h"
#include "Player.h"

namespace tf
{
class Exporter : private juce::Thread, private juce::AsyncUpdater
{
public:
    enum What { Take = 1, Minute, Once, Loop, Note };
    using Maker = std::function<std::unique_ptr<fam::Base>()>;

    // held: how many seconds a single note is held down, if it hasn't died away before that
    Exporter (fam::Base& p, const std::vector<Phrase>& f, double held, Maker m) : Thread ("Throng WAV"), owner (p), phrases (f), hold (held), make (std::move (m)) {}
    ~Exporter() override { stopThread (10000); cancelPendingUpdate(); }

    // --- the audio thread, or while it stands still
    void prepare (double rate, bool exporting)
    {
        if (exporting) return;                                                    // the host's own export, or our second plugin: nobody asks for that again
        const juce::ScopedLock l (lock); down.reset();
        if (juce::exactlyEqual (rate, sr.load()) && size > 0) return;             // hosts prepare again whenever they start: what was played stays
        sr = rate; size = (int64_t) (rate * (kKeep + 2));                         // two seconds more than anybody reads, so reading never meets writing
        for (auto& c : ring) c.assign ((size_t) size, 0.f);
        written = 0; start = -1; lastAny = lastLoud = lastNote = 0;
    }
    void notes (const juce::MidiBuffer& m, juce::AudioPlayHead* head, bool exporting)             // everything that is about to be played
    {
        if (exporting) return;
        if (head != nullptr) if (auto p = head->getPosition()) if (auto t = p->getBpm(); t && *t > 1) bpm = *t;
        for (const auto x : m)
        {
            const auto e = x.getMessage();
            if (e.isNoteOn()) { struck (x.samplePosition, e.getNoteNumber(), e.getFloatVelocity()); down.set ((size_t) e.getNoteNumber()); }
            else if (e.isNoteOff()) down.reset ((size_t) e.getNoteNumber());
            else if (e.isAllNotesOff() || e.isAllSoundOff()) down.reset();
        }
    }
    void struck (int offset, int k, float v)
    {
        key = k; how = v;
        if (size == 0) return;
        // a new take begins with a note after silence, or after six seconds in which nobody played
        const int64_t now = written + offset, at = now + owner.getLatencySamples(); const double rate = sr;
        const bool quiet = (double) (now - lastLoud) > 0.5 * rate && (double) (at - lastNote) > 0.5 * rate, pause = down.none() && (double) (at - lastNote) > 6 * rate;
        if (start < 0 || quiet || pause) start = at;
        lastNote = at;
    }
    void keep (const juce::AudioBuffer<float>& b, bool exporting)                 // everything that came out
    {
        if (size == 0 || exporting || b.getNumChannels() < 2) return;
        const int64_t w = written; int64_t at = w % size, any = lastAny, loud = lastLoud; const auto* l = b.getReadPointer (0); const auto* r = b.getReadPointer (1);
        for (int i = 0; i < b.getNumSamples(); ++i)
        {
            ring[0][(size_t) at] = l[i]; ring[1][(size_t) at] = r[i]; if (++at == size) at = 0;
            const float a = std::max (std::abs (l[i]), std::abs (r[i])); if (a > kHush) { any = w + i; if (a > 0.001f) loud = w + i; }
        }
        lastAny = any; lastLoud = loud; written = w + b.getNumSamples(); if (down.any()) lastNote = std::max (lastNote, w + owner.getLatencySamples());
    }

    // --- the window
    double seconds (int what) const { int64_t a, b; span (what, a, b); return (double) std::max<int64_t> (0, b - a) / sr; }      // how much of what you played there is
    int lastKey() const { return key; }
    double tempo() const { return bpm; }
    bool busy() const { return isThreadRunning() || isUpdatePending(); }
    float progress() const { return done; }
    void cancel() { signalThreadShouldExit(); }
    juce::File latest() const { return file; }                                    // the last one made
    juce::String trouble() const { return problem; }                              // or why there is none
    juce::File folder() const { return elsewhere != juce::File() ? elsewhere : juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile (owner.getName()); }
    juce::File elsewhere;                                                         // checks only
    std::function<void()> onDone;

    bool begin (int what, int phrase)
    {
        if (busy()) return false;
        job = { what, juce::jlimit (0, (int) phrases.size() - 1, phrase), juce::jmax (0, key.load()), juce::jlimit (0.05f, 1.f, how.load()), size > 0 ? sr.load() : 48000.0, juce::jlimit (20.0, 400.0, bpm.load()), {}, owner.pickup() };
        const auto preset = owner.userPresetName.isNotEmpty() ? owner.userPresetName : owner.getProgramName (owner.getCurrentProgram());
        const auto speed = " " + juce::String (job.bpm, juce::exactlyEqual (job.bpm, std::round (job.bpm)) ? 0 : 1) + " bpm"; const juce::String tune (phrases[(size_t) job.phrase].name);
        job.name = juce::File::createLegalFileName (preset + " - " + (what == Take ? juce::String ("take") : what == Minute ? juce::String ("last minute") : what == Note ? keyName (job.key) : tune + speed + (what == Loop ? " loop" : "")));
        problem = {}; done = 0;
        if (what >= Once)
        {
            second = make(); second->setPlayHead (&song); juce::MemoryBlock mb; owner.getStateInformation (mb); second->setStateInformation (mb.getData(), (int) mb.getSize());
            second->setNonRealtime (true); second->setPlayConfigDetails (0, 2, job.rate, kBlock);
        }
        return startThread (juce::Thread::Priority::normal);
    }
    static juce::String keyName (int k) { return juce::MidiMessage::getMidiNoteName (k, true, true, 3); }         // as the keyboard in the window calls it

private:
    static constexpr int kKeep = 60, kBlock = 512; static constexpr float kHush = 1e-4f;
    struct Job { int what, phrase, key; float how; double rate, bpm; juce::String name; int pickup; };

    void span (int what, int64_t& a, int64_t& b) const
    {
        const int64_t w = written, s = start; const double rate = sr; a = b = 0; if (size == 0 || s < 0) return;
        b = std::min (w, lastAny + (int64_t) (0.05 * rate)); a = std::max ({ (int64_t) 0, w - (int64_t) (kKeep * rate), what == Take ? s : (int64_t) 0 });
    }

    void run() override
    {
        std::array<std::vector<float>, 2> s; double beats = 0;
        if (job.what < Once) copy (s); else render (s, beats);
        const auto ill = threadShouldExit() || second == nullptr ? juce::String() : second->ailing();
        if (! threadShouldExit() && ill.isEmpty())
        {
            float peak = 0; for (auto& c : s) for (float x : c) peak = std::max (peak, std::abs (x));
            made = peak < 1e-5f ? juce::File() : write (s, beats, peak);
            wrong = peak < 1e-5f ? "Nothing to save: it was silent" : made == juce::File() ? "The file could not be written" : "";
        }
        else if (ill.isNotEmpty()) { made = juce::File(); wrong = ill; }
        else { made = juce::File(); wrong = ""; }
        done = 1; triggerAsyncUpdate();
    }
    void handleAsyncUpdate() override                                             // plugins are made and thrown away on the window's thread
    {
        waitForThreadToExit (5000); second.reset(); if (made != juce::File()) file = made; problem = wrong; if (onDone) onDone();
    }

    void copy (std::array<std::vector<float>, 2>& s)
    {
        const juce::ScopedLock l (lock); int64_t a, b; span (job.what, a, b); if (b <= a) return;
        // it begins with the first note, to the sample, unless something older still rings there: that is faded in just before.
        // (Looked for a little earlier: the filters let a note be heard a few samples ahead of itself)
        a = std::max<int64_t> (0, a - job.pickup); if (job.pickup > 0) { const auto hush = [&] (int64_t i) { return std::max (std::abs (ring[0][(size_t) (i % size)]), std::abs (ring[1][(size_t) (i % size)])) <= kHush; }; const int64_t most = std::min (b, a + job.pickup); while (a < most && hush (a)) ++a; }          // sung ahead: from the first consonant on
        const int64_t lead = std::min (a, (int64_t) (0.005 * job.rate)); bool rings = false;
        for (int64_t i = a - lead; i < a - lead / 2; ++i) for (auto& c : ring) rings = rings || std::abs (c[(size_t) (i % size)]) > 1e-5f;
        if (rings) a -= lead;
        for (size_t c = 0; c < 2; ++c) { s[c].resize ((size_t) (b - a)); for (int64_t i = a; i < b; ++i) s[c][(size_t) (i - a)] = ring[c][(size_t) (i % size)]; }
        soften (s, rings ? (int) lead : 0, (int) (0.03 * job.rate));
    }

    void render (std::array<std::vector<float>, 2>& s, double& beats)
    {
        constexpr int kFoot = -1; struct Event { int64_t at; int key; float vel; }; std::vector<Event> all; const double perBeat = 60 / job.bpm * job.rate; int64_t last = 0, loop = 0;
        if (job.what == Note) { last = (int64_t) (hold * job.rate); all = { { 0, job.key, job.how }, { last, job.key, 0.f } }; }
        else
        {
            const auto& p = phrases[(size_t) job.phrase]; for (auto& x : p.notes) { all.push_back ({ std::llround (x.at * perBeat), x.key, x.vel }); all.push_back ({ std::llround ((x.at + x.len) * perBeat), x.key, 0.f }); }
            for (auto& [put, let] : p.foot) { all.push_back ({ std::llround (put * perBeat), kFoot, 1.f }); all.push_back ({ std::llround (let * perBeat), kFoot, 0.f }); }
            for (auto& e : all) last = std::max (last, e.at);
            if (job.what == Loop) { loop = std::llround (p.beats * perBeat); beats = p.beats; }
        }
        std::stable_sort (all.begin(), all.end(), [] (const Event& a, const Event& b) { return a.at != b.at ? a.at < b.at : a.vel < b.vel; });        // let go first, then strike
        song.bpm = job.bpm; song.beat = 0; auto& p = *second; p.prepareToPlay (job.rate, kBlock); const int64_t early = p.getLatencySamples() - p.pickup(), before = p.pickup(), most = last + (int64_t) (45 * job.rate);
        juce::AudioBuffer<float> b (2, kBlock); size_t next = 0; int64_t loud = 0; bool cut = true, ending = false;
        for (int64_t at = 0; at < most + early && ! threadShouldExit(); at += kBlock)
        {
            if (p.ailing().isNotEmpty()) return;
            song.beat = (double) at / perBeat;
            if (at > last && ! ending) { ending = true; p.set ("always", 0); }            // what sounds without keys would never end
            juce::MidiBuffer m; for (; next < all.size() && all[next].at < at + kBlock; ++next) { const auto& e = all[next]; m.addEvent (e.key == kFoot ? juce::MidiMessage::controllerEvent (1, 64, e.vel > 0 ? 127 : 0) : e.vel > 0 ? juce::MidiMessage::noteOn (1, e.key, e.vel) : juce::MidiMessage::noteOff (1, e.key), (int) (e.at - at)); }
            p.processBlock (b, m);
            for (int i = 0; i < kBlock; ++i) if (at + i >= early) { for (size_t c = 0; c < 2; ++c) { const float x = b.getSample ((int) c, i); s[c].push_back (x); if (std::abs (x) > kHush) loud = at + i - early - before; } }
            const int64_t have = at + kBlock - early - before; done = 0.99f * (float) std::clamp ((double) have / (double) (last + (int64_t) (2 * job.rate)), 0.0, 1.0);
            if (have > (job.what == Note ? (int64_t) job.rate : last) && have - loud > (int64_t) (0.5 * job.rate)) { cut = false; break; }           // rung out
        }
        p.releaseResources(); if (threadShouldExit()) return;
        if (! cut) for (auto& c : s) c.resize ((size_t) std::min<int64_t> ((int64_t) c.size(), std::max<int64_t> (0, loud + before) + (int64_t) (0.05 * job.rate)));
        if (before > 0 && loop == 0) { size_t from = 0; const auto most1 = std::min (s[0].size(), (size_t) before); while (from < most1 && std::max (std::abs (s[0][from]), std::abs (s[1][from])) <= kHush) ++from; for (auto& c : s) c.erase (c.begin(), c.begin() + (std::ptrdiff_t) from); }
        soften (s, 0, (int) ((cut ? 1.0 : 0.03) * job.rate));
        if (loop > 0) for (auto& c : s)                                           // what rings on after the end is laid over the beginning, as it is when it goes round
        {
            std::vector<float> round ((size_t) loop, 0.f); for (size_t i = 0; i < c.size(); ++i) round[(size_t) (((int64_t) i - before % loop + loop) % loop)] += c[i];          // and what comes before the first beat, over the end
            c.swap (round);
        }
    }

    static void soften (std::array<std::vector<float>, 2>& s, int in, int out)
    {
        for (auto& c : s) { const auto n = (int) c.size(); for (int i = 0; i < std::min (in, n); ++i) c[(size_t) i] *= (float) i / (float) in; for (int i = 0; i < std::min (out, n); ++i) c[(size_t) (n - 1 - i)] *= (float) i / (float) out; }
    }

    juce::File write (std::array<std::vector<float>, 2>& s, double beats, float peak)
    {
        const auto to = folder(); if (! to.createDirectory()) return {};
        const auto f = to.getChildFile (job.name + ".wav").getNonexistentSibling (true);
        if (peak > 0.99f) for (auto& c : s) for (auto& x : c) x *= 0.99f / peak;
        juce::StringPairArray about; using W = juce::WavAudioFormat;             // a loop tells its tempo to whoever reads it, a note which one it is
        if (beats > 0) { about.set (W::acidBeats, juce::String (juce::roundToInt (beats))); about.set (W::acidNumerator, "4"); about.set (W::acidDenominator, "4"); about.set (W::acidTempo, juce::String (job.bpm, 4)); }
        else if (job.what == Note) { about.set (W::acidOneShot, "1"); about.set (W::acidRootSet, "1"); about.set (W::acidRootNote, juce::String (job.key)); }
        bool fine = false;
        if (auto out = f.createOutputStream())
        {
            W wav; std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (out.get(), job.rate, 2, 24, about, 0));
            if (w != nullptr) { out.release(); const float* both[] = { s[0].data(), s[1].data() }; fine = w->writeFromFloatArrays (both, 2, (int) s[0].size()) && w->flush(); }
        }
        if (! fine) { f.deleteFile(); return {}; }
        return f;
    }

    // tells the second plugin what time it is: it has no host, and its arpeggio needs the song's tempo
    struct Song : juce::AudioPlayHead
    {
        double bpm = 100, beat = 0;
        juce::Optional<PositionInfo> getPosition() const override { PositionInfo i; i.setBpm (bpm); i.setPpqPosition (beat); i.setIsPlaying (true); return i; }
    };

    fam::Base& owner; const std::vector<Phrase>& phrases; double hold; Maker make;
    std::array<std::vector<float>, 2> ring; int64_t size = 0; juce::CriticalSection lock;
    std::atomic<double> sr { 48000 }, bpm { 100 };
    std::atomic<int64_t> written { 0 }, start { -1 }, lastAny { 0 }; int64_t lastLoud = 0, lastNote = 0; std::bitset<128> down;
    std::atomic<int> key { 48 }; std::atomic<float> how { 0.8f }, done { 0 };
    Job job {}; Song song; std::unique_ptr<fam::Base> second; juce::File made, file; juce::String wrong, problem;
};
} // namespace tf
