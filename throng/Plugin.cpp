#include "Plugin.h"
#include "ThrongThroats.h"
#include "tg_look.h"
#include "tg_view.h"

namespace tg
{
static std::vector<fam::Def> table()
{
    using namespace fam;
    return {
        { "front", "Tongue: front to back", 0.f, 1.f, 0.55f, 0, Pct },
        { "open", "Mouth: closed to open", 0.f, 1.f, 1.f, 0, Pct },
        { "people", "Singers a note", 1.f, 11.f, 4.f, 0, Int },
        { "spread", "Unlike", 0.f, 1.f, 0.5f, 0, Pct },
        { "size", "Size", 0.75f, 4.f, 1.f, 1.6f, Pct },
        { "effort", "Effort", 0.f, 1.f, 0.5f, 0, Pct },
        { "breath", "Breath", 0.f, 1.f, 0.f, 0, Pct },
        { "vibrato", "Vibrato", 0.f, 1.f, 0.4f, 0, Pct },
        { "rate", "Vibrato speed", 2.f, 12.f, 5.3f, 5.5f, Int },
        { "glide", "Glide", 0.f, 1.5f, 0.11f, 0.25f, Sec },
        { "attack", "Attack", 0.01f, 4.f, 0.06f, 0.35f, Sec },
        { "release", "Release", 0.02f, 6.f, 0.12f, 0.5f, Sec },
        { "wander", "Wander", 0.f, 1.f, 0.2f, 0, Pct },
        { "width", "Width", 0.f, 1.f, 0.75f, 0, Pct },
        { "hall", "Hall", 0.f, 1.f, 0.4f, 0, Pct },
        { "level", "Level", -30.f, 6.f, -6.f, 0, Db },
        { "body", "Who", 0, 0, 0, 0, Choice, { "Whoever suits the note", "Him", "Her" } },
        { "words", "Words", 0, 0, 0, 0, Choice, { "The vowel on the chart", "Ah, oh, oo, eh", "Alleluia", "Kyrie eleison", "Round the chart, two bars", "Round the chart, one beat", "Sanctus", "Miserere nobis", "Dona nobis pacem" } },
        { "arp", "Order", 0, 0, 0, 0, Choice, tf::Arp::ways() },
        { "arprate", "Arpeggio step", 0, 0, 3, 0, Choice, tf::Arp::rates() },
        { "twang", "Twang", 0.f, 1.f, 0.f, 0, Pct, {}, 1.f },          // songs from before this knob had the pinched folds
        { "pockets", "Pockets", 0.f, 1.f, 0.f, 0, Pct },
        { "consonants", "Consonants", 0, 0, 0, 0, Choice, { "Vowels only", "The words' own", "L", "M", "N", "H", "F", "S", "Sh", "T", "K", "P", "R" } },
        { "roll", "Roll of the r", 1.f, 5.f, 1.f, 0, Int },
        { "latin", "The c in pacem", 0, 0, 0, 0, Choice, { "Pasem", "Patsem", "Pachem" } },
        { "ahead", "Sing ahead", 0.f, 1.f, 0.f, 0, Bool, {}, {}, true },
    };
}

// what Play plays. Beats, length in beats, key, how hard
static const std::vector<tf::Phrase>& phrases()
{
    static const std::vector<tf::Phrase> all = []
    {
        std::vector<tf::Phrase> p; const auto chords = [] (const char* name, double each, double len, std::initializer_list<std::initializer_list<int>> c) { tf::Phrase f { name, each * (double) c.size(), {} }; double at = 0; for (auto& x : c) { for (int k : x) f.notes.push_back ({ at, len, k, .7f }); at += each; } return f; };
        p.push_back (chords ("Five chords", 4, 3.9, { { 41, 53, 60, 69 }, { 38, 53, 62, 65 }, { 46, 50, 62, 67 }, { 43, 55, 58, 65 }, { 41, 57, 60, 65 }, { 41, 57, 60, 65 } }));
        { tf::Phrase f { "One line", 16, {} }; for (auto [at, len, k] : { std::tuple (0., 1.5, 57), { 1.5, .5, 60 }, { 2., 1., 62 }, { 3., 1., 64 }, { 4., 2.5, 65 }, { 6.5, .5, 64 }, { 7., 1., 62 }, { 8., 1.5, 64 }, { 9.5, .5, 60 }, { 10., 1., 57 }, { 11., 1., 59 }, { 12., 3., 57 } }) f.notes.push_back ({ at, len * .985, k, at == 4 ? .85f : .7f }); p.push_back (f); }
        { tf::Phrase f { "Under a drone", 16, { { 0, 15.9, 38, .7f }, { 0, 15.9, 45, .6f } } }; for (auto [at, len, k] : { std::tuple (1., 2., 62), { 3., 1., 65 }, { 4., .5, 64 }, { 4.5, .5, 62 }, { 5., 2., 60 }, { 7., 1., 57 }, { 8., 1.5, 62 }, { 9.5, .5, 64 }, { 10., 1., 65 }, { 11., 1., 69 }, { 12., 3., 62 } }) f.notes.push_back ({ at, len * .98, k, .75f }); p.push_back (f); }
        { tf::Phrase f { "Canon", 16, {} }; const int line[8] = { 60, 62, 63, 67, 65, 63, 62, 55 }; for (int v = 0; v < 3; ++v) for (int s = 0; s < 8; ++s) f.notes.push_back ({ std::fmod (s * 2. + v * 4., 16.), 1.95, line[s] - 12 * (v == 1) + 0 * v, .7f }); p.push_back (f); }
        p.push_back (chords ("Stacked fifths", 8, 7.8, { { 36, 43, 50, 57, 64, 71 }, { 34, 41, 48, 55, 62, 69 } }));
        { tf::Phrase f { "Stabs", 8, {} }; for (auto [at, a, b, c] : { std::tuple (0., 50, 57, 65), { .75, 50, 57, 65 }, { 1.5, 50, 57, 65 }, { 3., 48, 55, 64 }, { 4., 46, 53, 62 }, { 4.75, 46, 53, 62 }, { 5.5, 46, 53, 62 }, { 7., 45, 52, 61 } }) for (int k : { a, b, c }) f.notes.push_back ({ at, .4, k, .9f }); p.push_back (f); }
        { tf::Phrase f { "Down to the cellar", 16, {} }; int n = 0; for (int k : { 57, 50, 45, 38, 33, 26, 33, 38 }) f.notes.push_back ({ 2. * n++, 1.98, k, .75f }); p.push_back (f); }
        return p;
    }();
    return all;
}

static const std::vector<fam::Preset>& presets()
{
    static const std::vector<fam::Preset> p {
        { "The choir", "Four singers for every key, each with a head of their own. A new vowel for every chord", { { "words", 1 }, { "level", -5.2 } } },
        { "One man", "Him alone in a small room. Drag the dot on the chart and hear his tongue move", { { "people", 1 }, { "spread", 0 }, { "body", 1 }, { "hall", .15 }, { "vibrato", .5 }, { "level", -3.8 } } },
        { "One woman", "Her alone. Overlap two notes and she slides from one to the other", { { "people", 1 }, { "spread", 0 }, { "body", 2 }, { "hall", .25 }, { "vibrato", .55 }, { "front", .55 }, { "open", .85 }, { "level", -1.2 } } },
        { "Forty-four", "Eleven for every key: hold four keys and everybody sings", { { "people", 11 }, { "spread", .75 }, { "hall", .55 }, { "words", 1 }, { "width", 1 }, { "level", -6.1 } } },
        { "Alleluia", "Ah, eh, oo, ee, ah: one syllable for every chord", { { "words", 2 }, { "people", 5 }, { "hall", .6 }, { "effort", .6 }, { "level", -6.2 } } },
        { "Monks", "Men only, low and unhurried, in a stone church", { { "body", 1 }, { "words", 3 }, { "people", 4 }, { "vibrato", .08 }, { "effort", .4 }, { "glide", .16 }, { "hall", .7 }, { "spread", .4 }, { "level", -0.8 } } },
        { "Giants", "Heads two and a half times as wide. Nobody has ever heard this, but this is how it would sound", { { "size", 2.5 }, { "people", 3 }, { "body", 1 }, { "effort", .8 }, { "vibrato", .25 }, { "rate", 3 }, { "glide", .3 }, { "attack", .15 }, { "hall", .6 }, { "level", -8.4 } } },
        { "Small heads", "Three quarters of the size, all of them hers", { { "size", .77 }, { "body", 2 }, { "people", 5 }, { "vibrato", .15 }, { "effort", .45 }, { "words", 1 }, { "hall", .5 }, { "level", -1.5 } } },
        { "Between two whispers", "The folds hardly meet, and most of it is air", { { "breath", .85 }, { "effort", .2 }, { "people", 5 }, { "attack", .3 }, { "release", .5 }, { "vibrato", .1 }, { "hall", .5 }, { "front", .7 }, { "open", .6 }, { "level", -1.8 } } },
        { "Fog", "They come in one by one and never quite stop", { { "attack", 2.2 }, { "release", 3.5 }, { "people", 6 }, { "spread", .8 }, { "wander", 1 }, { "front", .8 }, { "open", .4 }, { "effort", .35 }, { "hall", .75 }, { "width", 1 }, { "level", -5.8 } } },
        { "Overtones", "One low note, and a tongue that goes round and picks out its harmonics one after another", { { "people", 1 }, { "spread", 0 }, { "body", 1 }, { "vibrato", 0 }, { "effort", .9 }, { "words", 4 }, { "wander", 0 }, { "twang", 1 }, { "hall", .35 }, { "level", -6.9 } } },
        { "Yeah yeah", "Every mouth goes round once a beat", { { "words", 5 }, { "people", 3 }, { "effort", .85 }, { "vibrato", .1 }, { "hall", .15 }, { "attack", .02 }, { "level", -8.8 } } },
        { "Top of the lungs", "As hard as they can, mouths wide open", { { "effort", 1 }, { "people", 5 }, { "spread", .7 }, { "vibrato", .6 }, { "hall", .35 }, { "level", -9.1 } } },
        { "Quick tongues", "Hold a chord: a syllable for every step", { { "arp", 3 }, { "arprate", 3 }, { "words", 1 }, { "people", 3 }, { "attack", .012 }, { "release", .06 }, { "glide", 0 }, { "vibrato", 0 }, { "hall", .25 }, { "level", 1.9 } } },
        { "Velvet", "The choir with deep pockets: the men carry the shine, the women sit softly on top", { { "words", 1 }, { "pockets", 1 }, { "level", -5 } } },
        { "Sanctus", "The choir with lips and tongues. A new syllable for every chord, sung a moment after the key", { { "words", 6 }, { "consonants", 1 }, { "people", 4 }, { "hall", .55 }, { "effort", .6 }, { "vibrato", .35 }, { "level", -6 } } },
        { "Miserere", "Two for every key, and they roll their r. Turn Roll r down to 1 for a single tap", { { "words", 7 }, { "consonants", 1 }, { "roll", 3 }, { "people", 2 }, { "hall", .65 }, { "effort", .45 }, { "vibrato", .3 }, { "level", -5 } } },
    };
    return p;
}

// syllables: spots on the vowel chart
struct Spot { float x, y; };
static const std::vector<Spot>& words (int which)
{
    static const Spot a { .55f, 1 }, o { 1, .5f }, u { 1, 0 }, e { .13f, .5f }, i { .14f, .27f }, y { .5f, 0 }, E { .06f, .8f };         // e and i less far out than the scans: nearer to how people sing them, and picked by ear
    static const std::vector<Spot> none, some { a, o, u, e }, alleluia { a, e, u, i, a }, kyrie { y, i, e, e, e, i, o }, sanctus { a, u }, miserere { i, E, E, E, o, i }, dona { o, a, o, i, a, E };
    return which == 1 ? some : which == 2 ? alleluia : which == 3 ? kyrie : which == 6 ? sanctus : which == 7 ? miserere : which == 8 ? dona : none;
}

// what comes before the vowel, and after it when nothing follows. How: 0 nothing, 1 as the words have it, 2 and up the same letter for every chord. roll: how often the tongue strikes in an r. latin: pacem with an s, a ts or a ch
static Syllable syllable (int how, int which, int count, int roll, int latin)
{
    static const std::vector<std::array<const char*, 2>> none { { "", "" } }, some { { "l", "" } }, alleluia { { "", "" }, { "l", "" }, { "l", "" }, { "", "" }, { "", "" } }, kyrie { { "k", "" }, { "r", "" }, { "", "" }, { "", "" }, { "l", "" }, { "", "" }, { "s", "n" } }, sanctus { { "s", "nk" }, { "t", "s" } }, miserere { { "m", "" }, { "s", "" }, { "r", "" }, { "r", "" }, { "n", "" }, { "b", "s" } }, dona { { "d", "" }, { "n", "" }, { "n", "" }, { "b", "s" }, { "p", "" }, { "c", "m" } };
    Syllable s; const auto& spots = words (which); const int n = std::max (0, count); if (! spots.empty()) { const auto& v = spots[(size_t) n % spots.size()]; s.x = v.x; s.y = v.y; }
    const auto r = [&] { if (s.on[0] == 'r' && roll > 1) { s.on[0] = 'R'; s.roll = (float) roll; } return s; }; if (how >= 2) { s.on[0] = "lmnhfsStkpr"[std::min (how - 2, 10)]; return r(); }
    const auto& w = which == 1 ? some : which == 2 ? alleluia : which == 3 ? kyrie : which == 6 ? sanctus : which == 7 ? miserere : which == 8 ? dona : none; const auto& c = w[(size_t) n % w.size()]; const char* on = c[0][0] != 'c' ? c[0] : latin == 1 ? "ts" : latin == 2 ? "tS" : "s"; std::copy_n (on, std::strlen (on), s.on); std::copy_n (c[1], std::strlen (c[1]), s.off); return r();
}

Processor::Processor() : fam::Base (BusesProperties().withOutput ("Out", juce::AudioChannelSet::stereo(), true), "Throng", table(), presets()), engine (stats, throats::throats_bin, (size_t) throats::throats_binSize), player (phrases()), wavs (*this, player.phrases, 6.0, [] { return std::make_unique<Processor>(); }) { apvts.addParameterListener ("ahead", this); }
Processor::~Processor() { apvts.removeParameterListener ("ahead", this); cancelPendingUpdate(); }

Controls Processor::controls() const
{
    Controls c;
    c.across = mouthX; c.open = mouthY; c.people = juce::roundToInt (value (pPeople)); c.spread = value (pSpread); c.size = value (pSize); c.effort = juce::jmin (1.f, value (pEffort) + 0.45f * wheel); c.breath = value (pBreath); c.twang = value (pTwang); c.pockets = value (pPockets); c.vibrato = value (pVibrato); c.rate = value (pRate);
    c.glide = value (pGlide); c.attack = value (pAttack); c.release = value (pRelease); c.wander = value (pWander); c.width = value (pWidth); c.body = (int) value (pBody);
    c.hall = value (pHall); c.loud = juce::Decibels::decibelsToGain (value (pLevel)) * 0.8f;
    return c;
}

void Processor::prepareToPlay (double rate, int block)
{
    const bool ok = engine.prepare (rate, block);
    if (ok) { engine.gpu->kernel (g_tg_look, sizeof (g_tg_look)); engine.gpu->kernel (g_tg_view, sizeof (g_tg_view)); }
    trouble = ok ? juce::String() : "Throng lives on the graphics card, and could not get one: " + juce::String (tf::Gpu::lastError()) + ".";
    wavs.prepare (rate, isNonRealtime()); hall.prepare (rate); arp.reset();
    ready = ok; stats.late = 0; gain = -1; pedal = false; kept.fill (false); syllable = -1; quiet = 1; turn = 0;
    basic = engine.latency(); early = engine.early(); setLatencySamples (basic + pickup());
}

void Processor::processBlock (juce::AudioBuffer<float>& b, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = b.getNumSamples(); const double rate = getSampleRate(); if (bare (n, midi)) return;
    player.run (midi, n, rate, getPlayHead(), isNonRealtime());
    keys.processNextMidiBuffer (midi, 0, n, true);
    wavs.notes (midi, getPlayHead(), isNonRealtime());
    arp.run (midi, n, rate, getPlayHead(), (int) value (pArp), (int) value (pArpRate));
    b.clear();
    if (! ready) return;
    const bool ahead = value (pAhead) > 0.5f; engine.ahead (ahead);
    const int says = prompted ? 0 : (int) value (pWords), how = (int) value (pConsonants); const auto& word = words (says); int last = 0; size_t next = 0;
    const auto hear = [&] (int at) { while (prompted && next < told.size() && told[next].at <= at) prompt = told[next++].word; };
    for (const auto m : midi)
    {
        const auto e = m.getMessage();
        const int key = juce::jlimit (0, 127, e.getNoteNumber());
        if (e.isNoteOn())
        {
            // keys that go down together are one syllable
            quiet += (m.samplePosition - last) / rate; last = m.samplePosition; if (quiet > 0.07) ++syllable; quiet = 0;
            hear (m.samplePosition); kept[(size_t) key] = false; if (prompted) engine.say (m.samplePosition, key, e.getFloatVelocity(), prompt); else if (how > 0) engine.say (m.samplePosition, key, e.getFloatVelocity(), tg::syllable (how, says, syllable, juce::roundToInt (value (pRoll)), (int) value (pLatin))); else engine.note (m.samplePosition, key, e.getFloatVelocity());
        }
        else if (e.isNoteOff()) { if (pedal) kept[(size_t) key] = true; else engine.note (m.samplePosition, key, 0.f); }
        else if (e.isSustainPedalOn()) pedal = true;
        else if (e.isSustainPedalOff()) { pedal = false; for (int k = 0; k < 128; ++k) if (std::exchange (kept[(size_t) k], false)) engine.note (m.samplePosition, k, 0.f); }
        else if (e.isControllerOfType (1)) wheel = (float) e.getControllerValue() / 127.f;
        else if (e.isPitchWheel()) engine.bend ((float) (e.getPitchWheelValue() - 8192) / 8192.f * 2.f);
        else if (e.isAllSoundOff()) { engine.silence(); kept.fill (false); pedal = false; }
        else if (e.isAllNotesOff()) { kept.fill (false); pedal = false; for (int k = 0; k < 128; ++k) engine.note (m.samplePosition, k, 0.f); }          // in its turn: what was struck before it in this block still sounds
    }
    quiet += (n - last) / rate; if (quiet > 4 && engine.sounding == 0) syllable = -1;            // after a rest the word begins again
    if (says == 4 || says == 5)
    {
        const auto at = tf::beatOf (getPlayHead(), rate); const double each = says == 4 ? 8 : 1; if (at.rolling) turn = std::fmod (at.at / each, 1.0); else turn = std::fmod (turn + n * at.perSample / each, 1.0);
        const float a = (float) (turn + 0.25) * juce::MathConstants<float>::twoPi; mouthX = 0.5f + 0.5f * std::cos (a); mouthY = 0.5f + 0.5f * std::sin (a);
    }
    else if (! word.empty()) { const auto s = word[(size_t) (juce::jmax (0, syllable) % (int) word.size())]; mouthX = s.x; mouthY = s.y; }
    else if (hear (n); prompted && prompt.x >= 0) { mouthX = prompt.x; mouthY = prompt.y; }
    else { mouthX = value (pFront); mouthY = value (pOpen); }
    engine.process (b.getArrayOfWritePointers(), n, isNonRealtime(), controls());
    const auto c = ahead ? engine.sung() : controls(); shownX = c.across; shownY = c.open;          // sung ahead, the hall and the level wait as long as the notes do
    const float h = c.hall; hall.run (b.getWritePointer (0), b.getWritePointer (1), n, h * 0.9f, 1.2f + 3.6f * h, 0.42f);
    const float to = c.loud; if (gain < 0) gain = to;
    for (int i = 0; i < n; ++i)
    {
        gain += (to - gain) * 0.002f;
        for (int ch = 0; ch < 2; ++ch)
        {
            // straight up to about -4 dB, then a soft ceiling
            float& x = b.getWritePointer (ch)[i]; const float v = x * gain, a = std::abs (v);
            x = a < 0.6f ? v : std::copysign (0.6f + 0.38f * std::tanh ((a - 0.6f) / 0.38f), v);
        }
    }
    wavs.keep (b, isNonRealtime()); back (b);
}

//==============================================================================
static const tfui::Palette kPalette { juce::Colour (0xff0c090d), juce::Colour (0xff141015), juce::Colour (0xff3a303a), juce::Colour (0xfff3eae6), juce::Colour (0xffa2949c), juce::Colour (0xfff07a58), juce::Colour (0xff6fb4d8) };

struct alignas (256) ViewSettings
{
    float eye[4], ahead[4], right[4], up[4]; float lens, time, frame; uint32_t count; float quick, close, fade, pad;
    struct { float place[4], light[4], folds[4], lips[4]; uint32_t slot, map, nodes, cells, node; float wx, wy, pockets; } shown[kMost + 1];
};

Pad::Pad (Processor& p, const tfui::Palette& c) : proc (p), pal (c) { startTimerHz (30); setMouseCursor (juce::MouseCursor::CrosshairCursor); }
void Pad::mouseDown (const juce::MouseEvent& e)
{
    holding = true; for (auto* id : { "front", "open" }) proc.apvts.getParameter (id)->beginChangeGesture();
    if (proc.value (pWords) > 0) proc.set ("words", 0);        // take hold of the tongue, and it stops saying anything else
    mouseDrag (e);
}
void Pad::mouseDrag (const juce::MouseEvent& e) { const auto f = field(); proc.set ("front", juce::jlimit (0.f, 1.f, (e.position.x - f.getX()) / f.getWidth())); proc.set ("open", juce::jlimit (0.f, 1.f, (e.position.y - f.getY()) / f.getHeight())); repaint(); }
void Pad::mouseUp (const juce::MouseEvent&) { if (std::exchange (holding, false)) for (auto* id : { "front", "open" }) proc.apvts.getParameter (id)->endChangeGesture(); }
void Pad::paint (juce::Graphics& g)
{
    const auto all = getLocalBounds().toFloat().withTrimmedBottom (18), f = field(); g.setColour (pal.sill.withAlpha (0.72f)); g.fillRoundedRectangle (all, 8); g.setColour (pal.line); g.drawRoundedRectangle (all.reduced (0.5f), 8, 1);
    g.setColour (pal.line.withAlpha (0.6f)); for (int k = 0; k < 3; ++k) { const float t = (float) k * 0.5f; g.drawLine (f.getX() + t * f.getWidth(), f.getY(), f.getX() + t * f.getWidth(), f.getBottom(), 1); g.drawLine (f.getX(), f.getY() + t * f.getHeight(), f.getRight(), f.getY() + t * f.getHeight(), 1); }
    static const char* const said[9] { "ee", "\xc3\xbc", "oo", "eh", "\xc3\xb6", "oh", "ae", "ah", "aw" }; g.setFont (tfui::font (15.f, true));
    for (int k = 0; k < 9; ++k) { const juce::Point<float> at { f.getX() + (float) (k % 3) * 0.5f * f.getWidth(), f.getY() + (float) (k / 3) * 0.5f * f.getHeight() }; auto box = juce::Rectangle<float> (34, 20).withCentre (at); g.setColour (pal.sill); g.fillEllipse (box.reduced (4, 0)); g.setColour (pal.text.withAlpha (0.8f)); g.drawText (juce::CharPointer_UTF8 (said[k]), box, juce::Justification::centred); }
    for (const auto& s : proc.engine.seen) if (s.on) { const float r = 2.f + 2.5f * s.loud; g.setColour ((s.body == 1 ? pal.cool : pal.warm).withAlpha (0.35f + 0.5f * s.loud)); g.fillEllipse (juce::Rectangle<float> (2 * r, 2 * r).withCentre ({ f.getX() + s.across * f.getWidth(), f.getY() + s.open * f.getHeight() })); }
    const juce::Point<float> at { f.getX() + proc.shownX * f.getWidth(), f.getY() + proc.shownY * f.getHeight() }; g.setColour (pal.text.withAlpha (holding ? 1.f : 0.85f)); g.drawEllipse (juce::Rectangle<float> (19, 19).withCentre (at), 2);
    g.setFont (tfui::font (12.f)); g.setColour (pal.text.withAlpha (0.5f)); g.drawText ("Tongue in front", getLocalBounds().removeFromBottom (16).withTrimmedLeft (4), juce::Justification::centredLeft); g.drawText ("far back", getLocalBounds().removeFromBottom (16).withTrimmedRight (4), juce::Justification::centredRight);
}

Editor::Editor (Processor& p)
    : tfui::Frame (p, kPalette, "THRONG", ".throng", p.stats, [&p] { return "Up to 44 throats, 144,000 steps a second, " + juce::String (p.getLatencySamples() * 1000.0 / juce::jmax (1.0, p.getSampleRate()), 1) + " ms behind the keys"; }),
      proc (p), pad (p, kPalette), board (p.keys, juce::MidiKeyboardComponent::horizontalKeyboard)
{
    const int y = kH - kSill + 26; int x = 6; const int w = 48;
    auto knob = [&] (const char* id, const char* word, const char* tip) { put<tfui::Knob> ({ x, y, w, 100 }, id, word, tip); x += w; };
    heading ("Who", 14, 200);
    knob ("people", "Singers", "How many sing each note. There are 44 of them: with 11, four keys take everybody");
    knob ("spread", "Unlike", "How different they are: the size of the head, the tuning, the timing, the way they say the vowel");
    knob ("size", "Size", "Of the whole head. 100% is as they were scanned");
    knob ("pockets", "Pockets", "Two small hollows beside the larynx. Turned up they reach 7 mm further down and swallow some of the shine: softer and darker. At 0 the voice is at its clearest");
    knob ("width", "Width", "How far apart they stand");
    heading ("Folds", x + 8, 200);
    knob ("effort", "Effort", "How hard they push and how firmly the vocal folds close. Velocity adds to it, and so does the modulation wheel");
    knob ("breath", "Breath", "How much air slips through between the folds and hisses");
    knob ("vibrato", "Vibrato", "How far the note swings. It comes in after a moment, and nobody swings quite alike");
    knob ("rate", "Speed", "How many times a second it swings");
    knob ("twang", "Twang", "At 0 the folds close along their length one bit after the other and open slowly, as real ones do. Turned up they snap shut all at once: pinched, bright and a little nasal");
    heading ("Moves", x + 8, 200);
    knob ("attack", "Attack", "How long the lungs take to get going");
    knob ("release", "Release", "How long the last breath takes");
    knob ("glide", "Glide", "How long a singer takes from one note to the next, when the next one comes right after");
    knob ("wander", "Wander", "How much the mouths move about by themselves");
    knob ("roll", "Roll r", "How often the tongue strikes in an r. 1 is a single tap, 3 rolls, 5 shows off. You hear it when Consonants is on");
    heading ("Room", x + 8, 200);
    knob ("hall", "Hall", "The church they stand in");
    knob ("level", "Level", "Loudness");
    const int cx = x + 8, cw = kW - cx - 10;
    put<tfui::Choice> ({ cx, y - 2, cw, 28 }, "body", "", "Two people were scanned while they held their vowels, a man and a woman. Left to themselves, he takes the notes below B3 and she the ones above");
    put<tfui::Choice> ({ cx, y + 24, cw, 28 }, "words", "", "Stay on the vowel you point at, or say something: one syllable for every new chord, or round and round in time with the song");
    put<tfui::Choice> ({ cx, y + 50, cw - 92, 28 }, "consonants", "", "New, and not finished: lips that close, tongues that touch, a nose. The letter begins when you press the key and the vowel follows a sixth of a second later, as with real singers, so play a little early");
    put<tfui::Choice> ({ cx + cw - 92, y + 50, 92, 28 }, "latin", "", "How they say the c in pacem: with an s, with a ts as in Vienna, or with a ch as in Rome. It needs the words Dona nobis pacem, and Consonants on");
    put<tfui::Choice> ({ cx, y + 76, cw / 2 + 24, 28 }, "arp", "", "Plays the keys you hold one after another, in time with the song");
    put<tfui::Choice> ({ cx + cw / 2 + 24, y + 76, cw - cw / 2 - 24, 28 }, "arprate", "", "How long each step is");
    addPlay (p.player.on, p.player.which, [&p] { juce::StringArray a; for (auto& f : p.player.phrases) a.add (f.name); return a; }(), "Plays something by itself, so you have both hands free. It follows the tempo of your song, and never ends up in an export");
    addWav (p.wavs);
    put<tfui::Toggle> ({ 580, 11, 86, 24 }, "ahead", "Sing ahead", "For a song that is written down: they know what comes, so the consonants begin before the beat and every vowel lands on it, as in a real choir. It costs 0.32 s of delay, which your program makes up for. Switch it off to play by hand. A preset leaves it as it is");
    pad.setTooltip ("Where the tongue is and how open the mouth. Left is the tongue in front, right is far back; up is nearly closed, down is wide open. Every dot is somebody singing");
    addAndMakeVisible (pad); pad.setBounds (kW - 232, 200, 216, 250);

    board.setAvailableRange (24, 84); board.setKeyWidth ((float) (kW - 32) / 36.f); board.setScrollButtonsVisible (false); board.setMidiChannel (1); board.setVelocity (0.7f, true);
    board.setColour (juce::MidiKeyboardComponent::whiteNoteColourId, juce::Colour (0xffd9d4d2)); board.setColour (juce::MidiKeyboardComponent::blackNoteColourId, juce::Colour (0xff1f1a20));
    board.setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId, pal.warm.withAlpha (0.75f)); board.setColour (juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, pal.warm.withAlpha (0.25f));
    board.setColour (juce::MidiKeyboardComponent::keySeparatorLineColourId, juce::Colour (0xff6a6068)); board.setColour (juce::MidiKeyboardComponent::shadowColourId, juce::Colours::transparentBlack); board.setColour (juce::MidiKeyboardComponent::textLabelColourId, juce::Colour (0xff6a6068));
    board.setWantsKeyboardFocus (false);
    addAndMakeVisible (board); board.setBounds (16, kH - 46, kW - 32, 38);

    // where everybody stands: the first ones in the middle, the rest around and behind them, each row a step up
    { struct At { float cost; Home h; }; std::vector<At> all; for (int r = 0; r < 5; ++r) for (int c = -6; c <= 6; ++c) { const float hx = ((float) c + (r & 1 ? 0.5f : 0.f)) * 27.f; all.push_back ({ std::abs (hx) * 0.9f + (float) r * 34.f + (hx < 0 ? 0.5f : 0.f), { hx, (float) r * 24.f, (float) r * 8.f } }); } std::sort (all.begin(), all.end(), [] (const At& a, const At& b) { return a.cost < b.cost; }); for (size_t k = 0; k < homes.size(); ++k) homes[k] = all[k].h; }
    here[0] = 1;
    canvas.down = [this] (const juce::MouseEvent&) { yaw0 = yaw; tilt0 = tilt; };
    canvas.drag = [this] (const juce::MouseEvent& e) { yaw = yaw0 + (float) e.getDistanceFromDragStartX() * 0.006f; tilt = juce::jlimit (-0.25f, 1.2f, tilt0 + (float) e.getDistanceFromDragStartY() * 0.004f); };
    canvas.twice = [this] { yaw = 0.28f; tilt = 0.1f; back = 1; };
    canvas.wheel = [this] (float d) { back = juce::jlimit (0.4f, 1.6f, back * std::exp (-d * 0.4f)); };
    canvas.over = [this] (juce::Graphics& g)
    {
        g.setFont (tfui::font (12.f)); g.setColour (pal.text.withAlpha (0.5f));
        g.drawText ("Real throats, scanned while they held a vowel: windpipe below, lips to the right. Embers are the low part of the sound, blue the high. Drag to walk around, scroll to come closer", 16, canvas.getHeight() - 26, 900, 18, juce::Justification::centredLeft);
    };
    canvas.missing = proc.trouble; canvas.covered = 232;
    if (auto g = tf::Gpu::get()) canvas.begin (g, *this);
}
Editor::~Editor() { canvas.end(); }
void Editor::tick() { canvas.missing = proc.trouble; }

uint64_t Editor::settingsBytes() const { return sizeof (ViewSettings); }

bool Editor::changed()
{
    auto now = proc.engine.forPicture();
    if (now.state.res == seen.state.res && now.maps.res == seen.maps.res && now.nodes.res == seen.nodes.res) return false;
    seen = now; field = {}; most = {};
    if (seen.gpu && seen.state && seen.maps && seen.nodes) { field = seen.gpu->onCard ((uint64_t) kMost * 32768 * 8); most = seen.gpu->onCard ((uint64_t) kMost * 16); }
    return true;
}

void Editor::job (tf::Recorder& r, int, tf::Line&, int)
{
    if (! field || ! most) return;
    if (! kLook) { kLook = seen.gpu->kernel (g_tg_look, sizeof (g_tg_look)); kView = seen.gpu->kernel (g_tg_view, sizeof (g_tg_view)); }
    if (! kLook || ! kView) return;
    r.use (kLook); r.read (0, seen.state); r.read (1, seen.nodes); r.read (2, seen.maps); r.write (0, field); r.write (1, most); r.run ((uint32_t) kMost); r.wait();
}

void Editor::band (tf::Recorder& r, const tf::Buffer& to, uint32_t w, uint32_t y, uint32_t rows)
{
    if (! field || ! most || ! kView) return;
    r.use (kView); r.write (0, to); r.read (0, field); r.read (1, most); r.number (0, y); r.number (1, rows); r.number (2, w); r.number (3, (uint32_t) canvas.painter->size().y);
    r.run ((w + 7) / 8, (rows + 7) / 8);
}

bool Editor::begin (void* to, int, int, double dt)
{
    if (! field || ! most) return false;
    clock = std::fmod (clock + dt, 4000.0); frames = (frames + 1) % 4096;
    auto& e = proc.engine; auto& s = *static_cast<ViewSettings*> (to); std::memset (&s, 0, sizeof (s)); const float soon = 1 - std::exp (-(float) dt * 7.f), slowly = 1 - std::exp (-(float) dt * 2.5f);
    // who is there
    bool nobody = true; for (auto& v : e.seen) nobody = nobody && ! v.on; float wide1 = 0, high1 = 0; bool moving = false; std::array<int, kMost> order; int n = 0;
    for (int k = 0; k < kMost; ++k)
    {
        const auto i = (size_t) k; const auto& v = e.seen[i]; const bool on = v.on || (nobody && k == 0); const float was = here[i]; here[i] += ((on ? 1.f : 0.f) - here[i]) * soon; bright[i] += ((v.on ? v.loud.load() : 0.f) - bright[i]) * juce::jmin (1.f, soon * 2.5f);
        moving |= std::abs (here[i] - was) > 0.001f || bright[i] > 0.004f; if (on) { wide1 = juce::jmax (wide1, std::abs (homes[i].x)); high1 = juce::jmax (high1, homes[i].z); } if (here[i] > 0.01f) order[(size_t) n++] = k;
    }
    moving |= std::abs (wide1 - wide) + std::abs (high1 - high) > 0.05f; wide += (wide1 - wide) * slowly; high += (high1 - high) * slowly;
    // where one looks from: far enough away to have them all in the picture, a little to the left because of the chart
    const float a = yaw, t = tilt, dir[3] { std::sin (a) * std::cos (t), std::cos (a) * std::cos (t), -std::sin (t) }; s.lens = 2.3f; const float far1 = s.lens * juce::jmax ((wide + 15.f) / 0.80f, (30.f + high * 1.4f) * 0.5f / 0.39f) * back + high, aim[3] { 0.f, 0.3f * high, 14.f + 0.55f * high };
    s.right[0] = std::cos (a); s.right[1] = -std::sin (a); s.up[0] = s.right[1] * dir[2]; s.up[1] = -s.right[0] * dir[2]; s.up[2] = s.right[0] * dir[1] - s.right[1] * dir[0];
    for (int k = 0; k < 3; ++k) { s.ahead[k] = dir[k]; s.eye[k] = aim[k] - dir[k] * far1 + s.right[k] * 0.15f * far1 / s.lens + s.up[k] * 0.05f * far1 / s.lens; }
    std::sort (order.begin(), order.begin() + n, [&] (int p, int q) { const auto &h = homes[(size_t) p], &j = homes[(size_t) q]; return h.x * dir[0] + h.y * dir[1] + h.z * dir[2] < j.x * dir[0] + j.y * dir[1] + j.z * dir[2]; });
    for (int j = 0; j < n; ++j)
    {
        const auto i = (size_t) order[(size_t) j]; const auto& v = e.seen[i]; auto& q = s.shown[j]; const bool on = v.on; const int body = juce::jlimit (0, (int) e.people.size() - 1, on ? v.body.load() : (int) proc.value (pBody) == 2 ? 1 : 0); const auto& p = e.people[(size_t) body];
        const float size = std::pow (on ? v.size.load() : proc.value (pSize), 0.45f), gx = juce::jlimit (0.f, 1.f, on ? v.across.load() : proc.mouthX.load()) * (kAcross - 1), gy = juce::jlimit (0.f, 1.f, on ? v.open.load() : proc.mouthY.load()) * (kDown - 1); const int ix = juce::jmin ((int) gx, kAcross - 2), iy = juce::jmin ((int) gy, kDown - 2), node = iy * kAcross + ix; const float fx = gx - (float) ix, fy = gy - (float) iy;
        q.place[0] = homes[i].x; q.place[1] = homes[i].y; q.place[2] = homes[i].z; q.place[3] = size; q.light[0] = 0.75f + 0.25f * bright[i]; q.light[1] = bright[i]; q.light[2] = (float) i * 1.7f; q.light[3] = here[i];
        q.slot = (uint32_t) i; q.map = (uint32_t) body * 65536; q.nodes = e.nodesAt[(size_t) body]; q.cells = (uint32_t) p.cells; q.node = (uint32_t) node; q.wx = fx; q.wy = fy; q.pockets = on ? v.pockets.load() : proc.value (pPockets);
        for (int k = 0; k < 3; ++k) { const auto mix = [&] (const std::vector<float>& f) { const auto o = [&] (int m) { return f[(size_t) (m * 3 + k)]; }; return 0.5f + (1 - fy) * ((1 - fx) * o (node) + fx * o (node + 1)) + fy * ((1 - fx) * o (node + kAcross) + fx * o (node + kAcross + 1)); }; q.folds[k] = mix (p.folds); q.lips[k] = mix (p.lips); }
    }
    s.count = (uint32_t) n; s.time = (float) clock; s.frame = (float) frames; s.quick = soon * 0.8f; s.close = n <= 4 ? 1.f : 0.f;
    const std::array<float, 5> looks { yaw, tilt, back, proc.mouthX + 2 * proc.mouthY, proc.value (pSize) + 5 * proc.value (pBody) + 100 * proc.value (pPockets) }; moving |= looks != drawn; drawn = looks; still = nobody && ! moving;
    return true;
}

juce::AudioProcessorEditor* Processor::createEditor() { return new fam::ScaledEditor<Editor> (*this, "Throng"); }
} // namespace tg

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new tg::Processor(); }
