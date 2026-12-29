// A pretend host for the real plugin, processor and window. The plugin's sources are built into it.
//   <Name>Host live <secs> <block>     plays in real time on its own thread, window open, and counts what came late
//   <Name>Host shot <folder> [preset]  the same while taking pictures of the window
//   <Name>Host demo <folder>           renders something to listen to with every preset, as a host exporting a file would
//   <Name>Host phrase <folder> <phrase> [secs] [presets ...]    an instrument plays one of its own Play phrases, with every preset or some; 3:force=0.8,ring=4 turns some knobs first
//   <Name>Host score <out.wav> <score.txt>    plays a small score, knobs turning included (the listening page is made of these, see demos/)
//   <Name>Host drag <folder> <preset> <strokes ...>    a pretend mouse, and pictures of what it did
//   <Name>Host mishaps                 stops, broken input, a crashed graphics driver, windows opened and closed at bad moments
//   <Name>Host wavs <folder> [preset] [switch]  the WAV files an instrument makes, read back and compared with what was played
//   <Name>Host state                   saved projects come back the same, odd block sizes and rates work
#include PLUGIN_HEADER
#include "Music.h"
#include "../shared/Player.h"
#include "../shared/Verb.h"
#include <complex>
#if JUCE_WINDOWS
 #include <avrt.h>
 #pragma comment (lib, "avrt.lib")
#endif
using Proc = PLUGIN_SPACE::Processor;
using Ed = PLUGIN_SPACE::Editor;

// the effects' demos are all turned down by the same amount: comparable, and nothing is cut off at full scale
static constexpr float kQuieter = 0.42f;
static void pump (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); }
[[maybe_unused]] static juce::String tf_ways (int k) { return tf::Arp::ways()[k].toLowerCase(); }
static double lufsish (const tool::Sound& s) { double e = 0; for (size_t i = 0; i < s.size(); ++i) e += s.l[i] * s.l[i] + s.r[i] * s.r[i]; return 10 * std::log10 (e / (double) std::max<size_t> (1, s.size()) + 1e-12); }

struct Player : juce::Thread
{
    Player (Proc& p, int b) : Thread ("audio"), proc (p), block (b), in (PLUGIN_SYNTH ? tool::Sound() : tool::drums (12)) {}
    void run() override
    {
       #if JUCE_WINDOWS
        DWORD task = 0; AvSetMmThreadCharacteristicsW (L"Pro Audio", &task);
       #endif
        juce::AudioBuffer<float> buf (2, block);
        std::printf ("started %s\n", juce::Time::getCurrentTime().formatted ("%H:%M:%S").toRawUTF8());
        double next = tf::nowMs(); long at = 0; const double each = block / 48.0;
        while (! threadShouldExit())
        {
            juce::MidiBuffer midi; buf.clear();
            if (PLUGIN_SYNTH) notes (midi, at); else for (int i = 0; i < block; ++i) { const auto k = (size_t) ((at + i) % (long) in.size()); buf.setSample (0, i, in.l[k]); buf.setSample (1, i, in.r[k]); }
            const double t0 = tf::nowMs();
            proc.processBlock (buf, midi);
            const double took = tf::nowMs() - t0;
            worst = std::max (worst, took); total += took; ++count; over += took > each; peak = std::max (peak, (double) buf.getMagnitude (0, block));
            if (const int l = proc.stats.late.load(); l != lateWas) { if (when.size() < 24) when.push_back ({ at / 48000.0, l - lateWas, took }); lateWas = l; }
            at += block; next += each;
            while (tf::nowMs() < next) { if (next - tf::nowMs() > 2.5) juce::Thread::sleep (1); else tf::breathe(); }
        }
    }
    void notes (juce::MidiBuffer& m, long at)
    {
        static const int chords[4][4] = { { 45, 57, 64, 72 }, { 41, 57, 65, 69 }, { 48, 55, 64, 71 }, { 43, 55, 62, 69 } };
        const long bar = 48000 * 2;
        if (at / bar != (at + block) / bar || at == 0) { const long k = at == 0 ? 0 : (at + block) / bar; for (int n : chords[(k + 3) % 4]) m.addEvent (juce::MidiMessage::noteOff (1, n), 0); for (int n : chords[k % 4]) m.addEvent (juce::MidiMessage::noteOn (1, n, 0.75f), 1); }
    }
    Proc& proc; int block; tool::Sound in; double worst = 0, total = 0, peak = 0; int count = 0, over = 0, lateWas = 0; struct When { double at; int n; double took; }; std::vector<When> when;
};

static void png (juce::Component& c, const juce::File& f, float scale = 1.f)
{
    f.deleteFile(); juce::FileOutputStream o (f); juce::PNGImageFormat().writeImageToStream (c.createComponentSnapshot (c.getLocalBounds(), true, scale), o);
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    const juce::String part = argc > 1 ? argv[1] : "live";
    [] (auto kind)                                              // other numbers or throats than its own
    {
        using P = typename decltype (kind)::type;
        if constexpr (requires (P& x) { x.engine.first; x.engine.other; })
        {
            using E = decltype (P::engine); const auto told = [] (const char* n) { return juce::SystemStats::getEnvironmentVariable (n, {}); };
            if (const auto f = told ("TG_NUMBERS"); f.isNotEmpty()) for (const auto& l : juce::StringArray::fromLines (juce::File (f).loadFileAsString())) { const auto w = juce::StringArray::fromTokens (l.trim(), " \t", {}); if (w.size() < 2) continue; if (auto* v = E::first.find (w[0].toRawUTF8())) *v = w[w.size() - 1].getFloatValue(); else std::printf ("not in the engine: %s\n", l.toRawUTF8()); }
            if (const auto f = told ("TG_THROATS"); f.isNotEmpty()) { juce::MemoryBlock b; if (! juce::File (f).loadFileAsData (b)) { std::printf ("cannot read %s\n", f.toRawUTF8()); std::exit (1); } E::other.assign ((const char*) b.getData(), (const char*) b.getData() + b.getSize()); }
        }
    } (std::type_identity<Proc> {});
    if (part == "live" || part == "shot")
    {
        const int block = part == "live" && argc > 3 ? atoi (argv[3]) : 512;
        Proc p; p.setPlayConfigDetails (PLUGIN_SYNTH ? 0 : 2, 2, 48000, block); p.prepareToPlay (48000, block);
        const int first = part == "shot" && argc > 3 ? atoi (argv[3]) : 0;
        p.setCurrentProgram (first);
        auto ed = std::make_unique<Ed> (p);
        Player play (p, block); play.startThread (juce::Thread::Priority::highest);
        const double secs = part == "live" ? (argc > 2 ? atof (argv[2]) : 8) : 0;
        if (part == "live") pump ((int) (secs * 1000));
        else
        {
            const auto dir = juce::File::getCurrentWorkingDirectory().getChildFile (argv[2]); dir.createDirectory();
            pump (2600); png (*ed, dir.getChildFile (juce::String (PLUGIN_TITLE) + "-" + juce::String (first) + "a.png"));
            pump (900); png (*ed, dir.getChildFile (juce::String (PLUGIN_TITLE) + "-" + juce::String (first) + "b.png"));
        }
        play.stopThread (2000);
        std::printf ("%s: %d blocks of %d, the audio thread was busy %.3f ms on average, %.2f ms at worst (a block lasts %.2f ms), %d too slow, peak %.2f, late chunks %d\n", PLUGIN_TITLE, play.count, block, play.total / play.count, play.worst, block / 48.0, play.over, play.peak, p.stats.late.load());
        for (auto& w : play.when) std::printf ("   late at %.2f s: %d (block took %.2f ms)\n", w.at, w.n, w.took);
        float run = 0; int n = 0; for (auto& r : p.stats.run) if (r > 0) { run += r; ++n; }
        std::printf ("   the card worked %.2f ms of every %.2f ms, and %.2f ms on each picture\n", run / (float) std::max (1, n), p.stats.budget.load(), ed->pictureMs());
    }
    if (part == "drag")
    {
        // <Name>Host drag <folder> <preset> <stroke> ...    a pretend mouse. A stroke: l or r (which button), or d for a double click, then x,y x,y ... in the window; pictures after each
        Proc p; p.setPlayConfigDetails (PLUGIN_SYNTH ? 0 : 2, 2, 48000, 512); p.prepareToPlay (48000, 512); p.setCurrentProgram (atoi (argv[3])); auto ed = std::make_unique<Ed> (p); ed->setVisible (true); Player play (p, 512); play.startThread (juce::Thread::Priority::highest); pump (1500);
        const auto dir = juce::File::getCurrentWorkingDirectory().getChildFile (argv[2]); dir.createDirectory(); int shot = 0;
        for (int k = 4; k < argc;)
        {
            const char how = argv[k++][0]; std::vector<juce::Point<float>> at; while (k < argc && juce::String (argv[k]).containsChar (',')) { const juce::String s (argv[k++]); at.push_back ({ s.upToFirstOccurrenceOf (",", false, false).getFloatValue(), s.fromFirstOccurrenceOf (",", false, false).getFloatValue() }); }
            if (at.empty()) continue;
            auto* c = ed->getComponentAt (at[0].toInt()); if (c == nullptr) continue; const auto src = juce::Desktop::getInstance().getMainMouseSource(); const juce::ModifierKeys keys (how == 'r' ? juce::ModifierKeys::rightButtonModifier : juce::ModifierKeys::leftButtonModifier);
            auto event = [&] (juce::Point<float> q, int clicks, bool moved) { return juce::MouseEvent (src, c->getLocalPoint (ed.get(), q), keys, 0.f, 0.f, 0.f, 0.f, 0.f, c, c, juce::Time::getCurrentTime(), c->getLocalPoint (ed.get(), at[0]), juce::Time::getCurrentTime(), clicks, moved); };
            c->mouseMove (event (at[0], 0, false)); c->mouseDown (event (at[0], how == 'd' ? 2 : 1, false)); if (how == 'd') c->mouseDoubleClick (event (at[0], 2, false));
            for (size_t i = 1; i < at.size(); ++i) for (int step = 1; step <= 8; ++step) { c->mouseDrag (event (at[i - 1] + (at[i] - at[i - 1]) * (step / 8.f), 1, true)); pump (4); }
            png (*ed, dir.getChildFile (juce::String (PLUGIN_TITLE) + "-drag" + juce::String (shot) + "a.png")); c->mouseUp (event (at.back(), how == 'd' ? 2 : 1, at.size() > 1)); pump (3000); png (*ed, dir.getChildFile (juce::String (PLUGIN_TITLE) + "-drag" + juce::String (shot++) + "b.png"));
        }
        play.stopThread (2000); if (p.stats.late > 0) { std::printf ("%d late\n", p.stats.late.load()); [] (auto& x) { if constexpr (requires { x.engine.gpu->autopsy(); }) { if (auto g = x.engine.gpu) std::printf ("%s\n", g->autopsy().c_str()); } } (p); }
    }
    if (part == "speed")
    {
        // flat out, as when exporting: how long does the card need for a chunk of sound?
        for (int k = 2; k < argc; ++k)
        {
            Proc p; p.setNonRealtime (true); p.setPlayConfigDetails (PLUGIN_SYNTH ? 0 : 2, 2, 48000, 512); p.setCurrentProgram (atoi (argv[k])); p.prepareToPlay (48000, 512);
            Player x (p, 512); juce::AudioBuffer<float> b (2, 512); const double t0 = tf::nowMs(); const int n = 400;
            for (int i = 0; i < n; ++i) { juce::MidiBuffer m; b.clear(); if (PLUGIN_SYNTH) x.notes (m, i * 512); else for (int s = 0; s < 512; ++s) { b.setSample (0, s, x.in.l[(size_t) (i * 512 + s)]); b.setSample (1, s, x.in.r[(size_t) (i * 512 + s)]); } p.processBlock (b, m); }
            const double took = tf::nowMs() - t0; std::vector<float> v; for (auto& r : p.stats.run) if (r > 0) v.push_back (r); std::sort (v.begin(), v.end());
            std::printf ("%-26s card %.3f ms of every %.2f (%.1f%%); all in all %.1f times faster than real time\n", p.getProgramName (atoi (argv[k])).toRawUTF8(), v[v.size() / 2], p.stats.budget.load(), 100 * v[v.size() / 2] / p.stats.budget.load(), n * 512 / 48.0 / took);
        }
    }
    if (part == "demo")
    {
        const auto dir = juce::File::getCurrentWorkingDirectory().getChildFile (argv[2]); dir.createDirectory();
        const int only = argc > 3 ? atoi (argv[3]) : -1;
        Proc probe; const int all = probe.getNumPrograms();
        for (int k = 0; k < all; ++k)
        {
            if (only >= 0 && k % 3 != only) continue;
            Proc p; p.setNonRealtime (true); p.setCurrentProgram (k); p.setPlayConfigDetails (PLUGIN_SYNTH ? 0 : 2, 2, 48000, 512); p.prepareToPlay (48000, 512);
            tool::Sound in; const double secs = 14;
            if (! PLUGIN_SYNTH) { in = tool::drums (4.4); auto q = tool::plucks (secs, 9.0); tool::Sound m; m.resize ((size_t) (secs * 48000)); for (size_t i = 0; i < m.size(); ++i) { if (i < in.size() - 4800) { m.l[i] += in.l[i]; m.r[i] += in.r[i]; } if (i > 48000 * 5) { m.l[i] += q.l[i - 48000 * 5] ; m.r[i] += q.r[i - 48000 * 5]; } } in = m; }
            tool::Sound out; out.resize ((size_t) (secs * 48000));
            Player notes (p, 512);
            for (size_t i = 0; i + 512 <= out.size(); i += 512)
            {
                juce::AudioBuffer<float> b (2, 512); b.clear(); juce::MidiBuffer m;
                if (PLUGIN_SYNTH) { if (i < 48000 * 10) notes.notes (m, (long) i); else if (i < 48000 * 10 + 512) for (int n = 0; n < 128; ++n) m.addEvent (juce::MidiMessage::noteOff (1, n), 0); }
                else for (int s = 0; s < 512; ++s) { b.setSample (0, s, in.l[i + (size_t) s]); b.setSample (1, s, in.r[i + (size_t) s]); }
                p.processBlock (b, m);
                std::copy_n (b.getReadPointer (0), 512, out.l.data() + i); std::copy_n (b.getReadPointer (1), 512, out.r.data() + i);
            }
            double peak = 0; bool ok = true; for (size_t i = 0; i < out.size(); ++i) { peak = std::max ({ peak, (double) std::abs (out.l[i]), (double) std::abs (out.r[i]) }); ok = ok && std::isfinite (out.l[i]) && std::isfinite (out.r[i]); }
            if (! PLUGIN_SYNTH) for (auto* v : { &out.l, &out.r }) for (auto& x : *v) x *= kQuieter;
            const auto name = juce::String (k + 1).paddedLeft ('0', 2) + " " + p.getProgramName (k);
            std::printf ("%-34s %6.1f dB rms, peak %.2f%s, late %d%s\n", name.toRawUTF8(), lufsish (out), peak, peak > 1 ? " OVER" : "", p.stats.late.load(), ok ? "" : "  NOT A NUMBER");
            if (! PLUGIN_SYNTH && k == 0) for (auto* v : { &in.l, &in.r }) for (auto& x : *v) x *= kQuieter;
            if (! PLUGIN_SYNTH && k == 0) tool::save (dir.getChildFile ("00 without it.wav").getFullPathName().toStdString(), in);
            tool::save (dir.getChildFile (juce::File::createLegalFileName (name) + ".wav").getFullPathName().toStdString(), out);
        }
    }
    if (part == "phrase")
    {
        [&] (auto kind)
        {
            using P = typename decltype (kind)::type;
            if constexpr (requires (P& x) { x.player.phrases; })
            {
                const juce::File dir (juce::File::getCurrentWorkingDirectory().getChildFile (argc > 2 ? argv[2] : "out/phrases")); dir.createDirectory();
                const int which = argc > 3 ? atoi (argv[3]) : 0; const double secs = argc > 4 ? atof (argv[4]) : 10, beat = 48000 * 0.6;
                juce::StringArray some; for (int k = 5; k < argc; ++k) some.add (argv[k]);
                if (some.isEmpty()) for (int k = 0; k < P().getNumPrograms(); ++k) some.add (juce::String (k));
                for (const auto& what : some)
                {
                    const int k = what.getIntValue(); const auto turned = what.fromFirstOccurrenceOf (":", false, false);
                    P p; p.setNonRealtime (true); p.setCurrentProgram (k); for (const auto& t : juce::StringArray::fromTokens (turned, ",", "")) p.set (t.upToFirstOccurrenceOf ("=", false, false).toRawUTF8(), t.fromFirstOccurrenceOf ("=", false, false).getFloatValue());
                    p.setPlayConfigDetails (0, 2, 48000, 512); p.prepareToPlay (48000, 512);
                    tool::Sound out; out.resize ((size_t) (secs * 48000)); juce::AudioBuffer<float> b (2, 512); const auto& f = p.player.phrases[(size_t) which];
                    for (size_t i = 0; i + 512 <= out.size(); i += 512)
                    {
                        juce::MidiBuffer m; const double from = (double) i, to = from + 512;
                        for (int go = 0; go * f.beats * beat < to; ++go) for (auto& x : f.notes)
                        {
                            const double on = (go * f.beats + x.at) * beat, off = on + x.len * beat;
                            if (off >= from && off < to) m.addEvent (juce::MidiMessage::noteOff (1, x.key), (int) (off - from));
                            if (on >= from && on < to) m.addEvent (juce::MidiMessage::noteOn (1, x.key, x.vel), (int) (on - from));
                        }
                        for (int go = 0; go * f.beats * beat < to; ++go) for (auto& [down, up] : f.foot) for (const bool d : { false, true }) if (const double at = (go * f.beats + (d ? down : up)) * beat; at >= from && at < to) m.addEvent (juce::MidiMessage::controllerEvent (1, 64, d ? 127 : 0), (int) (at - from));
                        p.processBlock (b, m); for (size_t s = 0; s < 512; ++s) { out.l[i + s] = b.getSample (0, (int) s); out.r[i + s] = b.getSample (1, (int) s); }
                    }
                    tool::save (dir.getChildFile (juce::String (k).paddedLeft ('0', 2) + " " + p.getProgramName (k) + (turned.isEmpty() ? "" : " " + turned) + ".wav").getFullPathName().toStdString(), out);
                }
            }
        } (std::type_identity<Proc> {});
    }
    if (part == "score" && argc > 3)
    {
        static const double rate = std::getenv ("RATE") != nullptr ? atof (std::getenv ("RATE")) : 48000;          // the file always says 48000
        // One thing a line, times in seconds:  secs 20 | preset 3 | set id value | slide t0 t1 id from to | note t len key vel | wheel t -1..1
        // phrase n [from] [until] [bpm]  |  tempo bpm  |  file path (for what takes a sound)  |  cc t number 0..1  |  voice gain path (a sound file, 48 kHz, at the input)
        const auto here = juce::File::getCurrentWorkingDirectory(); juce::StringArray lines; here.getChildFile (argv[3]).readLines (lines);
        struct Note { double on, off; int key; float vel; }; struct Slide { double a, b; juce::String id; float from, to; }; struct Wheel { double at; float v; int cc = -1; }; tool::Sound sung;
        std::vector<Note> notes; std::vector<Slide> slides; std::vector<Wheel> wheels; double secs = 20; Proc p; p.setNonRealtime (true);
        struct Song : juce::AudioPlayHead { double bpm = 0; int64_t at = 0; juce::Optional<PositionInfo> getPosition() const override { PositionInfo i; i.setBpm (bpm); i.setIsPlaying (true); i.setTimeInSamples (at); i.setPpqPosition ((double) at / rate * bpm / 60); return i; } } song;
        for (const auto& line : lines)
        {
            const auto w = juce::StringArray::fromTokens (line, " ", "\""); if (w.isEmpty() || w[0].isEmpty() || w[0].startsWith ("#")) continue;
            auto num = [&] (int k, double other = 0) { return k < w.size() ? w[k].getDoubleValue() : other; };
            if (w[0] == "secs") secs = num (1);
            else if (w[0] == "tempo") { song.bpm = num (1); p.setPlayHead (&song); }
            else if (w[0] == "preset") p.setCurrentProgram ((int) num (1));
            else if (w[0] == "set") p.set (w[1].toRawUTF8(), (float) num (2));
            else if (w[0] == "slide") slides.push_back ({ num (1), num (2), w[3], (float) num (4), (float) num (5) });
            else if (w[0] == "note") notes.push_back ({ num (1), num (1) + num (2), (int) num (3), (float) num (4, .7) });
            else if (w[0] == "wheel") wheels.push_back ({ num (1), (float) num (2) });
            else if (w[0] == "cc") wheels.push_back ({ num (1), (float) num (3), (int) num (2) });
            else if (w[0] == "voice")
            {
                juce::AudioFormatManager f; f.registerBasicFormats(); std::unique_ptr<juce::AudioFormatReader> r (f.createReaderFor (here.getChildFile (line.fromFirstOccurrenceOf (" ", false, false).trim().fromFirstOccurrenceOf (" ", false, false).trim()))); if (r == nullptr) { std::printf ("cannot read %s\n", line.toRawUTF8()); return 1; }
                juce::AudioBuffer<float> x (2, (int) r->lengthInSamples); r->read (&x, 0, x.getNumSamples(), 0, true, true); sung.resize ((size_t) x.getNumSamples()); for (int s = 0; s < x.getNumSamples(); ++s) { sung.l[(size_t) s] = (float) num (1) * x.getSample (0, s); sung.r[(size_t) s] = (float) num (1) * x.getSample (1, s); }
            }
            else if (w[0] == "phrase") [&] (auto& x) { if constexpr (requires { x.player.phrases; }) { const auto& f = x.player.phrases[(size_t) num (1)]; const double from = num (2), until = num (3, secs), beat = 60 / num (4, 100); for (int go = 0; from + go * f.beats * beat < until; ++go) for (auto& n : f.notes) if (const double on = from + (go * f.beats + n.at) * beat; on < until) notes.push_back ({ on, std::min (until, on + n.len * beat), n.key, n.vel }); for (int go = 0; from + go * f.beats * beat < until; ++go) for (auto& [down, up] : f.foot) { const double on = from + (go * f.beats + down) * beat, off = from + (go * f.beats + up) * beat; if (on < until) { wheels.push_back ({ on, 1.f, 64 }); wheels.push_back ({ std::min (until, off), 0.f, 64 }); } } } } (p);
            else if (w[0] == "file") [&] (auto& x) { if constexpr (requires { x.open (here); }) x.open (here.getChildFile (line.fromFirstOccurrenceOf (" ", false, false).trim())); } (p);
            else { std::printf ("what is \"%s\"?\n", line.toRawUTF8()); return 1; }
        }
        for (auto& x : slides) if (x.a <= 0) p.set (x.id.toRawUTF8(), x.from);
        if (sung.size() > 0) { p.enableAllBuses(); p.setRateAndBufferSizeDetails (rate, 256); } else p.setPlayConfigDetails (PLUGIN_SYNTH ? 0 : 2, 2, rate, 256); p.prepareToPlay (rate, 256);
        const size_t late = (size_t) p.getLatencySamples(), total = (size_t) (secs * rate); tool::Sound out; out.resize (total + late); juce::AudioBuffer<float> b (2, 256);
        for (size_t i = 0; i + 256 <= out.size(); i += 256)
        {
            const double t = (double) i / rate, to = (double) (i + 256) / rate; juce::MidiBuffer m; song.at = (int64_t) i;
            for (auto& x : slides) if (to > x.a && t < x.b + 0.02) p.set (x.id.toRawUTF8(), x.from + (x.to - x.from) * (float) juce::jlimit (0.0, 1.0, (t - x.a) / std::max (1e-6, x.b - x.a)));
            auto at = [&] (double when) { return juce::jlimit (0, 255, (int) ((when - t) * rate)); };
            for (auto& x : notes) if (x.off >= t && x.off < to) m.addEvent (juce::MidiMessage::noteOff (1, x.key), at (x.off));
            for (auto& x : wheels) if (x.at >= t && x.at < to) m.addEvent (x.cc >= 0 ? juce::MidiMessage::controllerEvent (1, x.cc, juce::jlimit (0, 127, juce::roundToInt (127 * x.v))) : juce::MidiMessage::pitchWheel (1, juce::jlimit (0, 16383, (int) (8192 + 8191 * x.v))), at (x.at));
            for (auto& x : notes) if (x.on >= t && x.on < to) m.addEvent (juce::MidiMessage::noteOn (1, x.key, x.vel), at (x.on));
            b.clear(); for (size_t s = 0; s < 256 && i + s < sung.size(); ++s) { b.setSample (0, (int) s, sung.l[i + s]); b.setSample (1, (int) s, sung.r[i + s]); }
            p.processBlock (b, m); for (size_t s = 0; s < 256; ++s) { out.l[i + s] = b.getSample (0, (int) s); out.r[i + s] = b.getSample (1, (int) s); }
        }
        out.l.erase (out.l.begin(), out.l.begin() + (std::ptrdiff_t) late); out.r.erase (out.r.begin(), out.r.begin() + (std::ptrdiff_t) late);
        const auto f = here.getChildFile (argv[2]); f.getParentDirectory().createDirectory(); tool::save (f.getFullPathName().toStdString(), out);
    }
    if (part == "holdup")
    {
        // the same music twice, the second time with the card held up for 48 ms once a second: how different does it get?
        const auto dir = juce::File::getCurrentWorkingDirectory().getChildFile (argc > 2 ? argv[2] : "out/holdup"); dir.createDirectory();
        tool::Sound got[2]; const size_t len = 48000 * 8;
        for (int turn = 0; turn < 2; ++turn)
        {
            Proc p; p.setNonRealtime (true); p.setPlayConfigDetails (PLUGIN_SYNTH ? 0 : 2, 2, 48000, 512); p.setCurrentProgram (argc > 3 ? atoi (argv[3]) : 0); p.prepareToPlay (48000, 512);
            Player x (p, 512); auto& o = got[turn]; o.resize (len);
            for (size_t i = 0; i + 512 <= len; i += 512)
            {
                juce::AudioBuffer<float> b (2, 512); b.clear(); juce::MidiBuffer m;
                if (PLUGIN_SYNTH) x.notes (m, (long) i); else for (size_t s = 0; s < 512; ++s) { b.setSample (0, (int) s, x.in.l[i + s]); b.setSample (1, (int) s, x.in.r[i + s]); }
                if (turn == 1 && i / 48000 != (i + 512) / 48000) tf::Stream::testLate() = (int) std::ceil (48.0 / p.stats.budget.load());
                p.processBlock (b, m); std::copy_n (b.getReadPointer (0), 512, o.l.data() + i); std::copy_n (b.getReadPointer (1), 512, o.r.data() + i);
            }
            tf::Stream::testLate() = 0;
            tool::save (dir.getChildFile (juce::String (PLUGIN_TITLE) + (turn ? " held up once a second.wav" : " undisturbed.wav")).getFullPathName().toStdString(), o);
            std::printf ("%s: %d late\n", PLUGIN_TITLE, p.stats.late.load());
        }
        // around each hold-up: loudness against the undisturbed one, and the sharpest corner against the sharpest the music has itself
        auto rms = [] (const std::vector<float>& v, size_t a, size_t n) { double e = 0; for (size_t i = a; i < a + n; ++i) e += v[i] * v[i]; return std::sqrt (e / (double) n); };
        auto corner = [] (const std::vector<float>& v, size_t a, size_t n) { double m = 0; for (size_t i = a + 2; i < a + n; ++i) m = std::max (m, (double) std::abs (v[i] - 2 * v[i - 1] + v[i - 2])); return m; };
        double worstDip = 0, worstJump = -99; const double usual = corner (got[0].l, 48000, len - 96000);
        for (size_t s = 1; s < 7; ++s) { const size_t a = s * 48000, n = 4800; worstDip = std::max (worstDip, std::abs (20 * std::log10 (rms (got[1].l, a, n) / rms (got[0].l, a, n)))); worstJump = std::max (worstJump, 20 * std::log10 (corner (got[1].l, a, n) / usual)); }
        std::printf ("   the 100 ms around a hold-up: loudness off by at most %.1f dB, sharpest corner %.1f dB against the music's own sharpest\n", worstDip, worstJump);
    }
    if (part == "mishaps")
    {
        auto say = [] (bool ok, const juce::String& what) { std::printf ("%s  %s\n", ok ? "ok  " : "FAIL", what.toRawUTF8()); std::fflush (stdout); };
        auto start = [] (Proc& p, double rate = 48000) { p.setPlayConfigDetails (PLUGIN_SYNTH ? 0 : 2, 2, rate, 512); p.prepareToPlay (rate, 512); };
        const auto loop = tool::drums (12);
        // plays on for a while; gives back the level in dB, or 999 for something that is not a number
        auto play = [&] (Proc& p, double secs, bool music, float bad = 0.f, bool key = false)
        {
            double e = 0; long n = 0; bool fine = true;
            for (long i = 0; i < (long) (secs * 48000); i += 512)
            {
                juce::AudioBuffer<float> b (2, 512); b.clear(); juce::MidiBuffer m;
                if (music && ! PLUGIN_SYNTH) for (int s = 0; s < 512; ++s) { b.setSample (0, s, loop.l[(size_t) (i + s)]); b.setSample (1, s, loop.r[(size_t) (i + s)]); }
                if (bad != 0.f && i == 512) b.setSample (0, 99, bad);
                if (key && i == 0) for (int k : { 45, 57, 64 }) m.addEvent (juce::MidiMessage::noteOn (1, k, 0.8f), 0);
                p.processBlock (b, m);
                for (int s = 0; s < 512; ++s) for (int c = 0; c < 2; ++c) { const float v = b.getSample (c, s); fine = fine && std::isfinite (v); e += v * v; ++n; }
            }
            return fine ? 10 * std::log10 (e / (double) n + 1e-20) : 999.0;
        };
        {
            Proc p; p.setNonRealtime (true); p.set ("mix", 1.f); p.set ("decay", 12.f); start (p); play (p, 3, true, 0, true);
            start (p); const double a = play (p, 0.5, false); say (a < -90, "silent after stop and prepare: " + juce::String (a, 1) + " dB");
            [&] (auto& e) { if constexpr (requires { e.reset(); }) { play (p, 3, true); p.reset(); const double r = play (p, 0.5, false); say (r < -90, "silent after reset: " + juce::String (r, 1) + " dB"); } } (p.engine);
        }
        if (! PLUGIN_SYNTH) for (float bad : { std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity(), 1e30f })
        {
            Proc p, q; for (auto* x : { &p, &q }) { x->setNonRealtime (true); start (*x); }
            const double a = play (p, 1, true, bad), a2 = play (p, 6, true); play (q, 1, true); const double b2 = play (q, 6, true);
            say (a != 999.0 && std::abs (a2 - b2) < 3, "one sample of " + juce::String (bad) + ": " + juce::String (a2, 1) + " dB afterwards, " + juce::String (b2, 1) + " without it");
        }
        {
            Proc p; p.setNonRealtime (true); start (p); const double before = play (p, 2, true, 0, true);
            auto g = tf::Gpu::get(); const bool can = g->testLose(), lost = g->lost(); g.reset();
            play (p, 1, true); const double after = play (p, 1, true);
            say (can && lost && after != 999.0 && (PLUGIN_SYNTH ? after < before - 35 /* only the hall rings on */ : after < before + 6 && after > -60), "card gone: " + juce::String (before, 1) + " dB before, " + juce::String (after, 1) + " a second later");
            start (p); const double back = play (p, 2, true, 0, true); say (p.ready && std::abs (back - before) < 1.5, "and back after prepare: " + juce::String (back, 1) + " dB  " + p.trouble);
            // the same with a window open
            auto ed = std::make_unique<Ed> (p); pump (600);
            g = tf::Gpu::get(); g->testLose(); g.reset(); pump (500);
            start (p); const double again = play (p, 2, true, 0, true); say (p.ready && std::abs (again - before) < 1.5, "the same with the window open: " + juce::String (again, 1) + " dB  " + p.trouble);
            ed.reset(); ed = std::make_unique<Ed> (p); pump (900); say (ed->pictureMs() > 0, "a new window draws");
        }
        {
            // a full card: refuse the first piece of memory, then the second, and so on until everything is given
            int n = 1, wrong = 0; bool through = false;
            for (; n < 60 && ! through; ++n)
            {
                Proc p; tf::Gpu::testRefuse() = n; start (p); through = tf::Gpu::testRefuse() > 0; tf::Gpu::testRefuse() = 0;
                // either it says that it can't, or it plays and the card is still well
                const double heard = play (p, 0.3, true, 0, true); auto g = tf::Gpu::get();
                wrong += p.ready ? heard < -60 || heard == 999.0 || g == nullptr || g->lost() : through || p.trouble.isEmpty() || heard == 999.0;
                if (! through) { start (p); wrong += ! p.ready; }
            }
            say (through && wrong == 0, "a full card, at each of " + juce::String (n - 2) + " places: says so and carries on");
            Proc p; start (p); for (int k = 1; k < 9; ++k) { tf::Gpu::testRefuse() = k; auto ed = std::make_unique<Ed> (p); pump (150); } tf::Gpu::testRefuse() = 0; say (play (p, 0.5, true, 0, true) != 999.0, "no room for the window's picture");
        }
        {
            Proc p; start (p); int n = 0;
            for (; n < 40; ++n) { auto ed = std::make_unique<Ed> (p); pump (3 + n * 3); if (n % 4 == 0) start (p, n % 8 ? 48000 : 44100); pump (n % 5 * 7); }
            auto ed = std::make_unique<Ed> (p); for (int k = 0; k < 20; ++k) { start (p, k % 2 ? 48000 : 44100); pump (20); }
            say (true, "40 windows opened and closed, 20 changes of rate under an open one");
        }
    }
    if (part == "typed")
    {
        // what a knob shows can be typed back, and gives the same knob position; and the ways people write numbers
        Proc p; int knobs = 0, bad = 0;
        for (auto* q : p.getParameters()) if (auto* w = dynamic_cast<juce::RangedAudioParameter*> (q))
        {
            ++knobs; int off = 0; juce::String eg;
            for (int i = 0; i <= 400; ++i) { const float v = i / 400.f, back = w->getValueForText (w->getText (v, 64)); if (w->getText (back, 64) != w->getText (v, 64) && std::abs (back - v) > .004f) { ++off; eg = w->getText (v, 64) + " gives " + w->getText (back, 64); } }
            if (off > 0) { ++bad; std::printf ("   %s: %d of 401, such as %s\n", w->paramID.toRawUTF8(), off, eg.toRawUTF8()); }
        }
        std::printf ("%s  %s: %d of %d knobs don't understand what they show\n", bad ? "FAIL" : "ok  ", PLUGIN_TITLE, bad, knobs);
        struct Case { int kind; const char* typed; float lo, hi, is; }; int wrong = 0, all = 0;
        for (const auto& c : { Case { fam::Pct, "40%", 0, 1, .4f }, { fam::Pct, " 40 ", 0, 1, .4f }, { fam::Pct, "250%", 0, 1, 1 }, { fam::Pct, "160 %", .75f, 4, 1.6f }, { fam::Pct, "hello", 0, 1, .7f }, { fam::Bip, "-30%", -1, 1, -.3f }, { fam::Sec, "250 ms", .01f, 4, .25f }, { fam::Sec, "250", .01f, 4, .25f }, { fam::Sec, "0,5 s", .01f, 4, .5f }, { fam::Sec, "2", .01f, 4, 2 },
                               { fam::Hz, "1.5 kHz", 20, 20000, 1500 }, { fam::Hz, "open", 20, 20000, 20000 }, { fam::Db, "-12,5", -30, 6, -12.5f }, { fam::Metres, "45 cm", .15f, 3, .45f }, { fam::FineMs, "1.2 s", 5, 2000, 1200 }, { fam::Ratio, "4 : 1", 1, 100, 4 }, { fam::Powers, "65,536", 0, 20, 16 }, { fam::Far, "1.5 km", 100, 8000, 1500 } })
        { ++all; const float got = fam::read (c.kind, c.typed, c.lo, c.hi, .7f); if (std::abs (got - c.is) > .001f * std::max (1.f, std::abs (c.is))) { ++wrong; std::printf ("   \"%s\" is read as %g, not %g\n", c.typed, got, c.is); } }
        std::printf ("%s  %d of %d ways to write a number are misread\n", wrong ? "FAIL" : "ok  ", wrong, all);
    }
    if (part == "knobs")
    {
        // every knob jerked from one end to the other while a chord sounds (knobs [preset] [id]): does it click? The sharpest corner right then, against the sharpest
        // the sound has by itself, before and a moment later
        const int preset = argc > 2 ? atoi (argv[2]) : 0; const juce::String only (argc > 3 ? argv[3] : ""); const auto loop = tool::drums (12); int bad = 0; std::vector<std::pair<double, juce::String>> all; juce::StringArray ids; { Proc p; for (auto* q : p.getParameters()) if (auto* w = dynamic_cast<juce::RangedAudioParameter*> (q)) ids.add (w->paramID); }
        for (const auto& id : ids)
        {
            if ((only.isNotEmpty() && id != only) || id.containsIgnoreCase ("play") || id.containsIgnoreCase ("phrase") || id == "bypass") continue;
            for (int way = 0; way < 2; ++way)
            {
                Proc p; p.setNonRealtime (true); p.setCurrentProgram (preset); juce::RangedAudioParameter* w = nullptr; for (auto* q : p.getParameters()) if (auto* x = dynamic_cast<juce::RangedAudioParameter*> (q); x != nullptr && x->paramID == id) w = x;
                const float was = w->getValue(), goes = way == 0 ? (was < .5f ? 1.f : 0.f) : (was < .5f ? .0f : 1.f); if (std::abs (goes - was) < .02f) continue;
                p.setPlayConfigDetails (PLUGIN_SYNTH ? 0 : 2, 2, 48000, 512); p.prepareToPlay (48000, 512); std::vector<float> l, r; const int late = p.getLatencySamples(), turn = 48000 * 3 / 2 / 512 * 512, end = turn + 48000;
                for (int i = 0; i < end; i += 512)
                {
                    juce::AudioBuffer<float> b (2, 512); b.clear(); juce::MidiBuffer m; if (PLUGIN_SYNTH && i == 0) for (int k : { 48, 55, 60, 64 }) m.addEvent (juce::MidiMessage::noteOn (1, k, .8f), 0);
                    if (! PLUGIN_SYNTH) for (int k = 0; k < 512; ++k) { const double t = (i + k) / 48000.0; const float x = .12f * (float) (std::sin (1300 * t) + std::sin (1951 * t) + std::sin (2467 * t)); b.setSample (0, k, x); b.setSample (1, k, x); }
                    if (i == turn) w->setValueNotifyingHost (goes); p.processBlock (b, m); l.insert (l.end(), b.getReadPointer (0), b.getReadPointer (0) + 512); r.insert (r.end(), b.getReadPointer (1), b.getReadPointer (1) + 512);
                }
                auto corner = [&] (int from, int to) { double top = 0; for (const auto* v : { &l, &r }) for (int i = std::max (3, from); i < std::min (to, (int) v->size()); ++i) top = std::max (top, (double) std::abs ((*v)[(size_t) i] - 3 * (*v)[(size_t) i - 1] + 3 * (*v)[(size_t) i - 2] - (*v)[(size_t) i - 3])); return top; };
                const double then = corner (turn, turn + late + 3000), usual = std::max ({ corner (turn - 24000, turn), corner (turn + late + 6000, end), 1e-5 }), sticks = 20 * std::log10 (then / usual); all.push_back ({ then < .002 ? -99. : sticks, id + " " + w->getText (was, 20) + " to " + w->getText (goes, 20) + ": corner " + juce::String (then, 4) + ", usually " + juce::String (usual, 4) });
            }
        }
        std::sort (all.begin(), all.end(), [] (auto& x, auto& y) { return x.first > y.first; }); for (auto& x : all) { if (x.first > 9) ++bad; if (x.first > 9 || only.isNotEmpty()) std::printf ("   %+5.1f dB  %s\n", x.first, x.second.toRawUTF8()); }
        std::printf ("%s  %s, preset %d: %d of %d jerks stick out by more than 9 dB\n", bad ? "FAIL" : "ok  ", PLUGIN_TITLE, preset, bad, (int) all.size());
    }
    if (part == "after")
    {
        // another preset chosen in silence, then a chord, at once or half a second later: is it the same as if that preset had been there from the start?
        const auto loop = tool::drums (12); int bad = 0, all = 0; const int many = [] { Proc p; return p.getNumPrograms(); }();
        auto play = [&] (int first, int then, double wait)
        {
            Proc p; p.setNonRealtime (true); p.setCurrentProgram (first < 0 ? then : first); p.setPlayConfigDetails (PLUGIN_SYNTH ? 0 : 2, 2, 48000, 512); p.prepareToPlay (48000, 512);
            const int off = 48000 / 512, quiet1 = 5 * 48000 / 512, turn = quiet1, on = turn + (int) (wait * 48000 / 512), end = on + 48000 / 512; std::vector<float> x;
            for (int i = first < 0 ? turn : 0; i < end; ++i)
            {
                juce::AudioBuffer<float> b (2, 512); b.clear(); juce::MidiBuffer m; if (i == turn) p.setCurrentProgram (then);
                if (PLUGIN_SYNTH) { for (int k : { 48, 55, 60, 64 }) { if (i == 0 || i == on) m.addEvent (juce::MidiMessage::noteOn (1, k, .8f), 0); if (i == off) m.addEvent (juce::MidiMessage::noteOff (1, k), 0); } if (i == off + 2) m.addEvent (juce::MidiMessage::allSoundOff (1), 0); }
                else if (i < off || i >= on) for (int k = 0; k < 512; ++k) { const double t = (i * 512 + k) / 48000.0 - (i >= on ? on * 512 / 48000.0 : 0); const float s = .2f * (float) (std::sin (1300 * t) + std::sin (1951 * t) + std::sin (2467 * t)); b.setSample (0, k, s); b.setSample (1, k, s); }
                p.processBlock (b, m); if (i >= on) for (int k = 0; k < 512; ++k) x.push_back (.5f * (b.getSample (0, k) + b.getSample (1, k)));
            }
            auto db = [&] (double a, double z) { double e = 1e-9; for (size_t k = (size_t) (a * 48000); k < std::min (x.size(), (size_t) (z * 48000)); ++k) e += x[k] * (double) x[k]; return 10 * std::log10 (e / ((z - a) * 48000)); };
            const double late = p.getLatencySamples() / 48000.0; return std::array<double, 2> { db (late, late + .15), db (late + .15, .95) };
        };
        for (int then = argc > 2 ? atoi (argv[2]) : 1; then < many; then += argc > 2 ? 1000 : 3)
        {
            for (const double wait : { 0.0, .5 }) { const auto right = play (-1, then, wait), got = play (0, then, wait); ++all; const bool fine = got[0] - right[0] > -4 && std::abs (got[1] - right[1]) < (PLUGIN_SYNTH ? 4 : 6);          /* a few dB may be luck: no two rounds are played alike. And a wind that has not died down yet may be louder for a moment */ bad += ! fine; if (! fine) std::printf ("   preset %d, %s: the first 150 ms %+.1f dB (should be %.1f), then %+.1f dB (%.1f)\n", then, wait > 0 ? "half a second later" : "at once", got[0] - right[0], right[0], got[1] - right[1], right[1]); }
        }
        std::printf ("%s  %s: %d of %d first chords after another preset are not as they should be\n", bad ? "FAIL" : "ok  ", PLUGIN_TITLE, bad, all);
    }
    if (part == "extras")
    {
        // Play, resting in silence, and the singers themselves
        auto say = [] (bool ok, const juce::String& what) { std::printf ("%s  %s\n", ok ? "ok  " : "FAIL", what.toRawUTF8()); std::fflush (stdout); };
        auto start = [] (Proc& p) { p.set ("hall", 0); /* it rings on long after the singers */ p.setPlayConfigDetails (PLUGIN_SYNTH ? 0 : 2, 2, 48000, 512); p.prepareToPlay (48000, 512); };
        const auto loop = tool::drums (12);
        auto play = [&] (Proc& p, double secs, bool music, tool::Sound* keep = nullptr, bool key = false, bool off = false)
        {
            double e = 0; long n = 0;
            for (long i = 0; i < (long) (secs * 48000); i += 512)
            {
                juce::AudioBuffer<float> b (2, 512); b.clear(); juce::MidiBuffer m;
                if (music && ! PLUGIN_SYNTH) for (int s = 0; s < 512; ++s) { b.setSample (0, s, loop.l[(size_t) ((i + s) % 480000)]); b.setSample (1, s, loop.r[(size_t) ((i + s) % 480000)]); }
                if (key && i == 0) for (int k : { 45, 57, 64 }) m.addEvent (juce::MidiMessage::noteOn (1, k, 0.8f), 0);
                if (off && i == 0) for (int k : { 45, 57, 64 }) m.addEvent (juce::MidiMessage::noteOff (1, k), 0);
                p.processBlock (b, m);
                for (int s = 0; s < 512; ++s) for (int c = 0; c < 2; ++c) { const float v = b.getSample (c, s); e += v * v; ++n; if (keep) (c ? keep->r : keep->l).push_back (v); }
            }
            return 10 * std::log10 (e / (double) n + 1e-20);
        };
        auto resting = [] (Proc& p) { return p.stats.run[(size_t) ((p.stats.at + tf::Stats::kHistory - 1) % tf::Stats::kHistory)].load() == 0.f; };
        {
            Proc p; p.setNonRealtime (true); start (p); const double a = play (p, 3, true, nullptr, true); const bool busy = ! resting (p); play (p, 0.1, false, nullptr, false, true);
            double after = 0; for (; after < 60 && ! resting (p); after += 1) play (p, 1, false);
            play (p, 2, false); const double hush = play (p, 1, false); double b = play (p, 3, true, nullptr, true);
            for (int k = 0; k < 3; ++k) { play (p, 0.1, false, nullptr, false, true); play (p, 3, false); b += (play (p, 3, true, nullptr, true) - b) / (k + 2); }          // every note is sung by other heads, half a dB louder or softer: the average of four
            say (busy && after < 45 && hush < -110 && std::abs (a - b) < 1.0, "rests " + juce::String (after, 0) + " s after the sound ends (" + juce::String (hush, 0) + " dB), and wakes: " + juce::String (a, 1) + " dB before, " + juce::String (b, 1) + " after");
        }
        [&] (auto& p)
        {
            using P = std::decay_t<decltype (p)>;
            if constexpr (requires { p.demo.on; }) for (int k = 0; k < 3; ++k) { P q; start (static_cast<Proc&> (q)); q.demo.which = k; q.demo.on = true; const double v = play (static_cast<Proc&> (q), 3, false); q.demo.on = false; say (v > -45, "Play sounds: " + tf::DemoLoop::names()[k] + " " + juce::String (v, 1) + " dB"); }
            if constexpr (requires { p.player.on; }) for (int k = 0; k < (int) p.player.phrases.size(); ++k)
            {
                P q; q.setNonRealtime (false); start (static_cast<Proc&> (q)); q.player.which = k; q.player.on = true; tool::Sound s; const double v = play (static_cast<Proc&> (q), 6, false, &s); double peak = 0; for (float x : s.l) peak = std::max (peak, (double) std::abs (x)); q.player.on = false; play (static_cast<Proc&> (q), 6, false); const double end = play (static_cast<Proc&> (q), 0.5, false);
                say (v > -40 && peak < 1 && end < v - 22, "Play sounds: " + juce::String (p.player.phrases[(size_t) k].name) + " " + juce::String (v, 1) + " dB, peak " + juce::String (peak, 2) + ", stops: " + juce::String (end, 0));
            }
            P q; q.setNonRealtime (true); start (static_cast<Proc&> (q)); if constexpr (requires { p.demo.on; }) q.demo.on = true; if constexpr (requires { p.player.on; }) q.player.on = true; say (play (static_cast<Proc&> (q), 2, false) < -100, "Play stays out of an export");
            juce::MemoryBlock mb; q.getStateInformation (mb); P r; r.setStateInformation (mb.getData(), (int) mb.getSize()); bool saved = false; if constexpr (requires { p.demo.on; }) saved = r.demo.on; if constexpr (requires { p.player.on; }) saved = r.player.on; say (! saved, "and is never saved as on");
        } (*std::make_unique<Proc>());
        if (std::unique_ptr<Proc> any = std::make_unique<Proc>(); any->apvts.getParameter ("arp") != nullptr)
            for (int way = 1; way < 5; ++way)
            {
                Proc p; p.setNonRealtime (true); p.set ("arp", (float) way); p.set ("attack", 0.002f); p.set ("release", 0.05f); p.set ("valley", 0.f); start (p); tool::Sound s; const double v = play (p, 4, false, &s, true); play (p, 1, false, nullptr, false, true); const double end = play (p, 1, false);
                say (v > -40 && end < -70, "arpeggio " + tf_ways (way) + ": " + juce::String (v, 1) + " dB, and silence after: " + juce::String (end, 0));
            }
        if (PLUGIN_SYNTH)
        {
            // a hall that is turned down and up again must not play what was in it. In a pause, and with the echo cut short by a smaller hall
            for (float small1 : { 0.f, 0.05f })
            {
                tf::Verb hall; hall.prepare (48000); juce::Random dice (3); double before = 0, after = 0; std::array<float, 512> l, r;
                for (int i = 0; i < 1100; ++i)
                {
                    const double t = i * 512 / 48000.0; for (size_t k = 0; k < 512; ++k) l[k] = r[k] = t < 1 ? dice.nextFloat() - 0.5f : 0.f;
                    const float want = t < 3 ? 0.5f : t < 6 ? small1 : 0.5f; hall.run (l.data(), r.data(), 512, want, t < 3 || t >= 6 ? 6.f : 0.5f, 0.6f);
                    for (float v : l) { if (t > 2.8 && t < 3) before = std::max (before, (double) std::abs (v)); if (t > 6) after = std::max (after, (double) std::abs (v)); }
                }
                say (before > 0.01 && after < before * 0.03, "the hall forgets while it is " + juce::String (small1 > 0 ? "small" : "off") + ": " + juce::String (before, 3) + " before, " + juce::String (after, 5) + " when it comes back");
            }
        }
        [&] (auto kind)
        {
            using P = typename decltype (kind)::type;
            if constexpr (requires (P& x) { x.mouthX; })
            {
                // one singer, dry and steady, and `moves` says where the tongue is at every moment
                auto sing = [&] (int key, double secs, double held, int body, auto&& moves)
                {
                    P p; p.setNonRealtime (true); for (auto* id : { "spread", "wander", "vibrato", "hall" }) p.set (id, 0); p.set ("people", 1); p.set ("body", (float) body); p.set ("level", 0); p.setPlayConfigDetails (0, 2, 48000, 512); p.prepareToPlay (48000, 512); std::vector<double> to;
                    for (long i = 0; i < (long) (secs * 48000); i += 512) { juce::AudioBuffer<float> b (2, 512); b.clear(); juce::MidiBuffer m; if (i == 0) m.addEvent (juce::MidiMessage::noteOn (1, key, 0.7f), 0); if (i <= (long) (held * 48000) && i + 512 > (long) (held * 48000)) m.addEvent (juce::MidiMessage::noteOff (1, key), 0); moves (p, (double) i / 48000); p.processBlock (b, m); for (int k = 0; k < 512; ++k) to.push_back (b.getSample (0, k)); }
                    return to;
                };
                auto level = [] (const std::vector<double>& x, size_t a, size_t n, double hz) { std::complex<double> s; for (size_t i = 0; i < n; ++i) s += x[a + i] * (0.5 - 0.5 * std::cos (6.283185307 * (double) i / (double) n)) * std::polar (1.0, -6.283185307 * hz * (double) i / 48000); return std::abs (s) / (double) n; };
                auto stay = [] (float x, float y) { return [x, y] (P& p, double) { p.set ("front", x); p.set ("open", y); }; };
                for (auto [key, body] : { std::pair (33, 1), { 45, 1 }, { 57, 2 }, { 76, 2 } }) { const auto x = sing (key, 1.2, 9, body, stay (0.5f, 1)); const double hz = 440 * std::exp2 ((key - 69) / 12.0); double best = 0, top = 0; for (double c = -60; c <= 60; c += 2) { double v = 0; for (int h = 1; h < 6; ++h) v += level (x, 24000, 28800, h * hz * std::exp2 (c / 1200)); if (v > top) { top = v; best = c; } } say (std::abs (best) < 9, "key " + juce::String (key) + " is in tune: " + juce::String (best, 0) + " cents"); }
                // ah, ee and oo: where the loudest harmonics are, below and above 1 kHz
                double low[3], mid[3]; int v = 0; for (auto [x, y] : { std::pair (0.5f, 1.f), { 0.f, 0.f }, { 1.f, 0.f } }) { const auto s = sing (45, 1.2, 9, 1, stay (x, y)); double most = 0, m = 0; low[v] = mid[v] = 0; for (int h = 1; h < 30; ++h) { const double a = level (s, 24000, 28800, 110.0 * h); if (h < 9 && a > most) { most = a; low[v] = 110.0 * h; } if (h > 14) m += a * a; } mid[v] = 10 * std::log10 (m / (most * most)); ++v; }
                say (low[0] > 450 && low[1] < 350 && low[2] < 350 && mid[1] > mid[2] + 6, "ah, ee and oo are what they should be: loudest at " + juce::String (low[0], 0) + ", " + juce::String (low[1], 0) + ", " + juce::String (low[2], 0) + " Hz, above 1.5 kHz " + juce::String (mid[0], 0) + ", " + juce::String (mid[1], 0) + ", " + juce::String (mid[2], 0) + " dB");
                // a tongue thrown about: no ticks. The sharpest corner of every hundredth of a second, against the one of its neighbours
                {
                    const auto x = sing (45, 5, 9, 1, [] (P& p, double t) { const int k = (int) (t * 5) % 5; static const float at[5][2] { { .5f, 1 }, { 1, .5f }, { 0, 0 }, { 1, 0 }, { 0, 1 } }; p.set ("front", at[k][0]); p.set ("open", at[k][1]); });
                    std::vector<double> c; for (size_t i = 24000; i + 480 < x.size(); i += 480) { double m = 0; for (size_t k = 0; k < 480; ++k) { const size_t j = i + k; m = std::max (m, std::abs (x[j + 2] - 4 * x[j + 1] + 6 * x[j] - 4 * x[j - 1] + x[j - 2])); } c.push_back (m); }
                    double worst = 0; for (size_t i = 5; i + 5 < c.size(); ++i) { auto n = std::vector<double> (c.begin() + (long) i - 5, c.begin() + (long) i + 6); std::sort (n.begin(), n.end()); worst = std::max (worst, c[i] / (n[5] + 1e-6)); } say (worst < 9, "a tongue thrown from vowel to vowel five times a second: no ticks, the sharpest corner is " + juce::String (worst, 1) + " times the usual");
                }
                { const auto x = sing (57, 2.5, 1, 2, stay (0.5f, 1)); double a = 0, b = 0, last = 0; for (size_t i = 0; i < 9600; ++i) { a += x[36000 + i] * x[36000 + i]; b += x[96000 + i] * x[96000 + i]; } for (size_t i = 72000; i < x.size(); ++i) last = std::max (last, std::abs (x[i] - x[i - 1])); say (a > 1e-3 && b < 1e-12 * a, "she stops when you let go, " + juce::String (10 * std::log10 (b / a + 1e-30), 0) + " dB a second later"); }
                { P p; p.setNonRealtime (true); p.set ("people", 11); p.setPlayConfigDetails (0, 2, 48000, 512); p.prepareToPlay (48000, 512); double peak = 0; int most = 0; bool fine = true; juce::Random r (3);
                  for (int i = 0; i < 600; ++i) { juce::AudioBuffer<float> b (2, 512); b.clear(); juce::MidiBuffer m; if (i < 560) { m.addEvent (juce::MidiMessage::noteOn (1, r.nextInt (128), 1.f), r.nextInt (512)); m.addEvent (juce::MidiMessage::noteOff (1, r.nextInt (128)), r.nextInt (512)); if (i % 7 == 0) for (auto* id : { "front", "open", "size", "effort", "breath", "spread", "vibrato", "wander" }) p.getParameters()[p.apvts.getParameter (id)->getParameterIndex()]->setValueNotifyingHost (r.nextFloat()); } else if (i == 560) m.addEvent (juce::MidiMessage::allSoundOff (1), 0); p.processBlock (b, m); most = std::max (most, p.engine.sounding.load()); for (int s = 0; s < 512; ++s) { const float q = b.getSample (0, s); fine = fine && std::isfinite (q); peak = std::max (peak, (double) std::abs (q)); } }
                  say (fine && most == 44 && peak < 1 && p.engine.sounding == 0, "a cat on the keys and all knobs turned at once: " + juce::String (most) + " sing, peak " + juce::String (peak, 2) + ", and all of them stop"); }
            }
        } (std::type_identity<Proc> {});
    }
    if (part == "wavs")
    {
        // the files the instruments make, read back
        [&] (auto kind)
        {
            using P = typename decltype (kind)::type;
            if constexpr (requires (P& x) { x.wavs; })
            {
                using E = tf::Exporter; auto say = [] (bool ok, const juce::String& what) { std::printf ("%s  %s\n", ok ? "ok  " : "FAIL", what.toRawUTF8()); std::fflush (stdout); };
                const auto dir = juce::File::getCurrentWorkingDirectory().getChildFile (argc > 2 ? argv[2] : "out/wavs"); dir.createDirectory();
                struct Got { tool::Sound s; double rate = 0; int bits = 0; juce::StringPairArray about; };
                auto load = [] (const juce::File& f) { Got g; juce::WavAudioFormat w; if (auto in = f.createInputStream()) if (std::unique_ptr<juce::AudioFormatReader> r (w.createReaderFor (in.release(), true)); r != nullptr) { juce::AudioBuffer<float> b (2, (int) r->lengthInSamples); r->read (&b, 0, b.getNumSamples(), 0, true, true); g.s.l.assign (b.getReadPointer (0), b.getReadPointer (0) + b.getNumSamples()); g.s.r.assign (b.getReadPointer (1), b.getReadPointer (1) + b.getNumSamples()); g.rate = r->sampleRate; g.bits = (int) r->bitsPerSample; g.about = r->metadataValues; } return g; };
                auto wait = [] (P& p) { const double t0 = tf::nowMs(); while (p.wavs.busy() && tf::nowMs() - t0 < 120000) pump (5); return (tf::nowMs() - t0) / 1000; };
                auto rms = [] (const std::vector<float>& v, size_t a, size_t b) { double e = 1e-20; b = std::min (b, v.size()); for (size_t i = a; i < b; ++i) e += v[i] * v[i]; return 10 * std::log10 (e / (double) std::max<size_t> (1, b - a)); };
                const int preset = argc > 3 ? atoi (argv[3]) : 0;
                for (double rate : { 48000.0, 44100.0 })
                {
                    // two takes with a silence between them: the second must come out, sample for sample
                    P p; p.wavs.elsewhere = dir; p.setCurrentProgram (preset); p.set ("ring", 1); p.set ("hall", 0); p.set ("valley", 0); p.set ("release", 0.1f); if (argc > 4) p.set (argv[4], 1); p.setPlayConfigDetails (0, 2, rate, 512); p.prepareToPlay (rate, 512);
                    juce::AudioBuffer<float> b (2, 512); std::vector<float> all; const int64_t strokes[2] { 700, (int64_t) (rate * 9) + 100 };
                    for (int64_t at = 0; at < (int64_t) (rate * 11); at += 512)
                    {
                        juce::MidiBuffer m; for (auto t : strokes) for (int off = 0; off < 2; ++off) if (const auto x = t + (off ? (int64_t) (rate * 0.7) : 0) - at; x >= 0 && x < 512) m.addEvent (off ? juce::MidiMessage::noteOff (1, 50) : juce::MidiMessage::noteOn (1, 50, 0.8f), (int) x);
                        p.processBlock (b, m); all.insert (all.end(), b.getReadPointer (0), b.getReadPointer (0) + 512);
                        if (at / 512 == 40) p.prepareToPlay (rate, 512);          // as a host does when somebody presses play
                    }
                    say (p.wavs.begin (E::Take, 0), "a take of " + juce::String (p.wavs.seconds (E::Take), 2) + " s, the whole minute " + juce::String (p.wavs.seconds (E::Minute), 2)); wait (p);
                    const auto g = load (p.wavs.latest()); auto from = (size_t) (strokes[1] + p.getLatencySamples()); if (const int before = p.pickup(); before > 0) { from -= (size_t) before; while (from < all.size() && std::abs (all[from]) <= 1e-4f && std::abs (all[from] - g.s.l[0]) > 1e-7f) ++from; } double off = 0, loud = 0; const size_t sure = g.s.size() > 3000 ? g.s.size() - 3000 : 0;
                    for (size_t i = 0; i < sure; ++i) { off = std::max (off, (double) std::abs (g.s.l[i] - all[from + i])); loud = std::max (loud, (double) std::abs (g.s.l[i])); }
                    say (sure > 0 && off < 2e-7 && loud > 0.02 && juce::exactlyEqual (g.rate, rate) && g.bits == 24, p.wavs.latest().getFileName() + ": off by " + juce::String (off, 9) + ", peak " + juce::String (loud, 2) + ", " + juce::String (g.bits) + " bits at " + juce::String (g.rate, 0));
                }
                {
                    P p; p.wavs.elsewhere = dir; p.setCurrentProgram (preset); if (argc > 4) p.set (argv[4], 1); p.setPlayConfigDetails (0, 2, 48000, 512); p.prepareToPlay (48000, 512); const int phrases = (int) p.player.phrases.size();
                    p.wavs.begin (E::Take, 0); wait (p); say (p.wavs.trouble().isNotEmpty() && p.wavs.latest() == juce::File(), "nothing played: " + p.wavs.trouble());
                    for (int which : { 0, phrases / 2 })
                    {
                        const auto& f = p.player.phrases[(size_t) which]; const double long1 = f.beats * 0.6;
                        p.wavs.begin (E::Once, which); double took = wait (p); auto g = load (p.wavs.latest()); const size_t n = g.s.size();
                        say (n > 48000 && rms (g.s.l, 0, n) > -45 && rms (g.s.l, n - 480, n) < -65, p.wavs.latest().getFileName() + ": " + juce::String ((double) n / 48000, 1) + " s, made in " + juce::String (took, 1) + ", " + juce::String (rms (g.s.l, 0, n), 1) + " dB, ends at " + juce::String (rms (g.s.l, n - 480, n), 0));
                        const auto once = p.wavs.latest(); p.wavs.begin (E::Loop, which); took = wait (p); g = load (p.wavs.latest()); const auto& v = g.s.l; const size_t m = v.size();
                        auto jump = [&] (size_t i) { return (double) std::abs (v[i % m] - 4 * v[(i + 1) % m] + 6 * v[(i + 2) % m] - 4 * v[(i + 3) % m] + v[(i + 4) % m]); };
                        double seam = 0, near1 = 0; if (m > 9000) { for (size_t i = m - 6; i < m + 2; ++i) seam = std::max (seam, jump (i)); for (size_t i = m - 2400; i < m - 8; ++i) near1 = std::max (near1, jump (i)); for (size_t i = 0; i < 2400; ++i) near1 = std::max (near1, jump (i)); }
                        say (m == (size_t) std::llround (long1 * 48000) && seam <= near1 * 1.5 + 1e-5 && p.wavs.latest() != once && g.about.getValue (juce::WavAudioFormat::acidTempo, "").getFloatValue() > 99, p.wavs.latest().getFileName() + ": " + juce::String ((double) m / 48000, 3) + " s for " + juce::String (long1, 3) + ", the seam " + juce::String (20 * std::log10 (seam + 1e-9), 0) + " dB, around it " + juce::String (20 * std::log10 (near1 + 1e-9), 0) + ", tempo " + g.about.getValue (juce::WavAudioFormat::acidTempo, "none") + ", beats " + g.about.getValue (juce::WavAudioFormat::acidBeats, "none"));
                    }
                    p.wavs.struck (0, 45, 0.9f); p.wavs.begin (E::Note, 0); const double took = wait (p); const auto g = load (p.wavs.latest()); size_t first = 0; while (first < g.s.size() && std::abs (g.s.l[first]) < 0.001f) ++first;
                    say (g.s.size() > 9600 && first < 4800 && rms (g.s.l, g.s.size() - 480, g.s.size()) < -65, p.wavs.latest().getFileName() + ": " + juce::String ((double) g.s.size() / 48000, 1) + " s, made in " + juce::String (took, 1) + ", sounds after " + juce::String ((double) first / 48, 1) + " ms");
                    const auto was = p.wavs.latest(); p.wavs.begin (E::Once, 1); pump (300); const bool on = p.wavs.busy(); const float far1 = p.wavs.progress(); p.wavs.cancel(); const double gone = wait (p); say (on && gone < 2 && p.wavs.latest() == was && p.wavs.trouble().isEmpty(), "stopped at " + juce::String (100 * far1, 0) + "%, in " + juce::String (gone, 2) + " s, no file");
                   #if JUCE_WINDOWS
                    p.wavs.elsewhere = juce::File ("Q:\\nowhere\\at all");
                   #else
                    p.wavs.elsewhere = juce::File ("/System/nowhere/at all");
                   #endif
                    p.wavs.begin (E::Note, 0); wait (p); say (p.wavs.trouble().isNotEmpty(), "a folder that isn't there: " + p.wavs.trouble());
                }
                if (P probe; probe.apvts.getParameter ("arp") != nullptr)
                {
                    // the arpeggio in a file keeps the song's time
                    struct Song : juce::AudioPlayHead { juce::Optional<PositionInfo> getPosition() const override { PositionInfo i; i.setBpm (140.0); i.setIsPlaying (false); return i; } } song;
                    P p; p.wavs.elsewhere = dir; p.set ("arp", 1); p.set ("arprate", 1); p.set ("attack", 0.002f); p.set ("release", 0.03f); p.set ("valley", 0); p.set ("hall", 0); p.set ("ring", 0.2f); p.set ("choke", 1); p.set ("mute", 1); p.set ("mallet", 3); p.set ("glide", 0); p.set ("words", 0); p.set ("people", 1); p.set ("spread", 0);
                    p.setPlayHead (&song); p.setPlayConfigDetails (0, 2, 48000, 512); p.prepareToPlay (48000, 512); juce::AudioBuffer<float> b (2, 512); juce::MidiBuffer none; p.processBlock (b, none);
                    p.wavs.begin (E::Loop, 0); wait (p); const auto g = load (p.wavs.latest()); std::vector<double> env; for (size_t i = 0; i + 48 <= g.s.size(); i += 48) { double e = 0; for (size_t k = 0; k < 48; ++k) e += g.s.l[i + k] * g.s.l[i + k]; env.push_back (std::sqrt (e)); }
                    double mean = 0; for (double e : env) mean += e / (double) env.size(); auto like = [&] (double ms) { double x = 0, y = 1e-20; const auto lag = (size_t) std::lround (ms); for (size_t i = 0; i + lag < env.size(); ++i) { x += (env[i] - mean) * (env[i + lag] - mean); y += (env[i] - mean) * (env[i] - mean); } return x / y; };
                    const int keys = 4; /* four keys, sung by voices that are not equally loud: it repeats after four steps */ const double right = like (keys * 30000.0 / 140), wrong = like (keys * 300); say (right > 0.15 && right > wrong + 0.15, p.wavs.latest().getFileName() + " with the arpeggio: beats together with 140 bpm " + juce::String (right, 2) + ", with 100 " + juce::String (wrong, 2)); p.setPlayHead (nullptr);
                }
                {
                    // a card that isn't there, and one that gives up on the way: no file, and the right reason
                    P p; p.wavs.elsewhere = dir; p.setCurrentProgram (preset); p.setPlayConfigDetails (0, 2, 48000, 512); p.prepareToPlay (48000, 512);
                    tf::Gpu::testRefuse() = 1; p.wavs.begin (E::Once, 0); wait (p); tf::Gpu::testRefuse() = 0; say (p.wavs.latest() == juce::File() && p.wavs.trouble().containsIgnoreCase ("card"), "no room on the card: " + p.wavs.trouble());
                    p.wavs.begin (E::Once, (int) p.player.phrases.size() / 2); pump (250); const bool on = p.wavs.busy(); tf::Stream::testLate() = 4; wait (p); tf::Stream::testLate() = 0; say (on && p.wavs.latest() == juce::File() && p.wavs.trouble().containsIgnoreCase ("card"), "the card gives up on the way: " + p.wavs.trouble());
                    p.wavs.begin (E::Note, 0); wait (p); say (p.wavs.latest() != juce::File() && p.wavs.trouble().isEmpty(), "and the next one is fine again: " + p.wavs.latest().getFileName());
                }
                {
                    // a take that begins while something from before still rings
                    P p; p.wavs.elsewhere = dir; p.set ("ring", 30); p.set ("dark", 0); p.set ("release", 10); p.set ("attack", 0.002f); p.set ("hall", 0); p.set ("valley", 0); p.set ("force", 1); p.set ("close", 1); p.set ("level", 6); p.setPlayConfigDetails (0, 2, 48000, 512); p.prepareToPlay (48000, 512);
                    juce::AudioBuffer<float> b (2, 512); std::vector<float> all; const int64_t second = 7 * 48000 + 100;
                    for (int64_t at = 0; at < 9 * 48000; at += 512) { juce::MidiBuffer m; if (at == 0) m.addEvent (juce::MidiMessage::noteOn (1, 45, 0.9f), 0); if (at == 512 * 20) m.addEvent (juce::MidiMessage::noteOff (1, 45), 0); if (second >= at && second < at + 512) m.addEvent (juce::MidiMessage::noteOn (1, 52, 0.8f), (int) (second - at)); p.processBlock (b, m); all.insert (all.end(), b.getReadPointer (0), b.getReadPointer (0) + 512); }
                    p.wavs.begin (E::Take, 0); wait (p); const auto g = load (p.wavs.latest()); const auto from = (size_t) (second + p.getLatencySamples()); double rings = 0, first = 0, best = 1e9; for (size_t i = from - 480; i < from; ++i) rings = std::max (rings, (double) std::abs (all[i])); for (size_t i = 0; i < std::min<size_t> (4, g.s.size()); ++i) first = std::max (first, (double) std::abs (g.s.l[i]));
                    if (g.s.size() > 20000) for (size_t lead = 0; lead < 1000; ++lead) { double o = 0; for (size_t i = 0; i < 5000; i += 7) o = std::max (o, (double) std::abs (g.s.l[lead + i] - all[from + i])); best = std::min (best, o); }
                    say ((rings > 0.002 ? first < rings * 0.06 : first < 2e-4) && best < 2e-7, "a take that begins in an older sound: that one is at " + juce::String (rings, 3) + ", the file begins at " + juce::String (first, 5) + ", and from the note on it is off by " + juce::String (best, 9));
                }
                for (int after : { 0, 60, 700 }) { P p; p.wavs.elsewhere = dir; p.setPlayConfigDetails (0, 2, 48000, 512); p.prepareToPlay (48000, 512); p.wavs.begin (E::Once, 0); pump (after); }
                say (true, "thrown away while it was at work, three times");
                {
                    // somebody plays while a file is made
                    P p; p.wavs.elsewhere = dir; p.setCurrentProgram (preset); p.setPlayConfigDetails (0, 2, 48000, 512); p.prepareToPlay (48000, 512); auto ed = std::make_unique<Ed> (p); Player play (static_cast<Proc&> (p), 512); play.startThread (juce::Thread::Priority::highest); pump (1500);
                    const int before = p.stats.late; p.wavs.begin (E::Once, (int) p.player.phrases.size() / 2); const double took = wait (p); const int meanwhile = p.stats.late - before; pump (500); play.stopThread (2000);
                    say (meanwhile == 0 && play.over == 0 && p.wavs.trouble().isEmpty(), "made in " + juce::String (took, 1) + " s while playing live: " + juce::String (meanwhile) + " chunks late, " + juce::String (play.over) + " blocks too slow"); png (*ed, dir.getChildFile (juce::String (PLUGIN_TITLE) + " window.png"));
                }
            }
        } (std::type_identity<Proc> {});
    }
    if (part == "state")
    {
        juce::MemoryBlock mb; { Proc a; a.setCurrentProgram (2); a.getStateInformation (mb); }
        Proc b; b.setStateInformation (mb.getData(), (int) mb.getSize());
        Proc c; c.setCurrentProgram (2); int same = 0, all = 0; for (int i = 0; i < b.getParameters().size(); ++i) { ++all; same += std::abs (b.getParameters()[i]->getValue() - c.getParameters()[i]->getValue()) < 1e-4f; }
        std::printf ("%s  %d of %d settings came back\n", same == all ? "ok  " : "FAIL", same, all);
        {
            // a song from an earlier version doesn't know all the knobs: those must not keep what they happened to be at
            auto old = juce::AudioProcessor::getXmlFromBinary (mb.getData(), (int) mb.getSize()); old->deleteAllChildElementsWithTagName ("PARAM"); juce::MemoryBlock before; juce::AudioProcessor::copyXmlToBinary (*old, before);
            Proc p; for (auto* x : p.getParameters()) x->setValueNotifyingHost (x->getDefaultValue() < 0.5f ? 1.f : 0.f); p.setStateInformation (before.getData(), (int) before.getSize()); juce::StringArray wrong;
            for (auto* x : p.getParameters()) if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (x)) if (std::abs (r->getValue() - (r->paramID == "valley" || r->paramID == "answer" ? 0.f : r->paramID == "twang" ? 1.f : r->getDefaultValue())) > 1e-4f) wrong.add (r->paramID);
            std::printf ("%s  a song from before some knobs existed%s\n", wrong.isEmpty() ? "ok  " : "FAIL", wrong.isEmpty() ? "" : (": wrong are " + wrong.joinIntoString (", ")).toRawUTF8());
        }
        // forty tones: a single one could sit on a standing wave of the room
        auto chord = [] (double t) { double v = 0; for (int k = 0; k < 40; ++k) v += std::sin (6.283185307 * 60 * std::exp2 (k * 0.15) * t + k * k); return (float) (0.045 * v); };
        for (double rate : { 44100.0, 48000.0, 96000.0 })
        {
            Proc p; p.setNonRealtime (true); p.setPlayConfigDetails (PLUGIN_SYNTH ? 0 : 2, 2, rate, 1024); p.prepareToPlay (rate, 1024);
            juce::Random rnd (3); double e = 0, pk = 0; bool ok = true; int done = 0;
            while (done < (int) rate * 2)
            {
                const int n = 1 + rnd.nextInt (1024); juce::AudioBuffer<float> x (2, n); juce::MidiBuffer m; if (done == 0) m.addEvent (juce::MidiMessage::noteOn (1, 57, 0.8f), 0);
                for (int i = 0; i < n; ++i) for (int ch = 0; ch < 2; ++ch) x.setSample (ch, i, PLUGIN_SYNTH ? 0.f : chord ((done + i) / rate));
                p.processBlock (x, m); done += n;
                for (int i = 0; i < n; ++i) { const float v = x.getSample (0, i); ok = ok && std::isfinite (v); e += v * v; pk = std::max (pk, (double) std::abs (v)); }
            }
            std::printf ("%s  %.0f Hz in blocks of all sizes: %.1f dB, peak %.2f, latency %d\n", ok && e > 0 && pk < 2 ? "ok  " : "FAIL", rate, 10 * std::log10 (e / done), pk, p.getLatencySamples());
        }
    }
    return 0;
}
