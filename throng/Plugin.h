#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "../shared/Ui.h"
#include "../shared/Player.h"
#include "../shared/Verb.h"
#include "../shared/Export.h"
#include "Engine.h"

namespace tg
{
enum Index { pFront, pOpen, pPeople, pSpread, pSize, pEffort, pBreath, pVibrato, pRate, pGlide, pAttack, pRelease, pWander, pWidth, pHall, pLevel, pBody, pWords, pArp, pArpRate, pTwang, pPockets, pConsonants, pRoll, pLatin, pAhead };

class Processor : public fam::Base, private juce::AudioProcessorValueTreeState::Listener, private juce::AsyncUpdater
{
public:
    Processor();
    ~Processor() override;
    void prepareToPlay (double, int) override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    bool isBusesLayoutSupported (const BusesLayout& l) const override { return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo(); }
    bool acceptsMidi() const override { return true; }
    double getTailLengthSeconds() const override { return 8.0; }
    juce::AudioProcessorEditor* createEditor() override;
    Controls controls() const;
    juce::String ailing() const override { return ! ready ? "No room on the graphics card" : stats.late > 0 ? "The graphics card gave up" : juce::String(); }

    tf::Stats stats;
    Engine engine;
    tf::Player player;                        // plays something by itself. Never saved, never in an export
    juce::MidiKeyboardState keys;             // the window's own keyboard plays through this
    tf::Exporter wavs;                        // what was just played, and WAV files
    std::atomic<float> mouthX { 0.5f }, mouthY { 1.f };      // where the mouths are headed: the spot on the pad, or a syllable
    std::atomic<float> shownX { 0.5f }, shownY { 1.f };      // the same as it is heard, which is later if they sing ahead
    std::atomic<bool> ready { false };
    juce::String trouble;
    int pickup() const override { return value (pAhead) > 0.5f ? early.load() : 0; }


    // For a plugin that is built around this one and reads the words itself (Antiphon): which syllable falls where in the block that comes next, in order.
    // The last one stays until there is another. While prompted is on, Words, Consonants and Roll r have no say
    struct Told { int at = 0; Syllable word; }; std::vector<Told> told; bool prompted = false;

private:
    Syllable prompt;
    void parameterChanged (const juce::String&, float) override { triggerAsyncUpdate(); }
    void handleAsyncUpdate() override { const int late = basic + pickup(); if (late != getLatencySamples()) setLatencySamples (late); }
    std::atomic<int> basic { 0 }, early { 0 };               // samples: how late the card's answers are, and what singing ahead adds to that
    float gain = -1, wheel = 0;          // below 0: not known yet, so the first sound has its full level at once
    tf::Arp arp; tf::Verb hall;
    int syllable = -1; double quiet = 1, turn = 0;            // which one; seconds since the last key went down; where the mouth is on its way round
    bool pedal = false; std::array<bool, 128> kept {};      // keys let go while the sustain pedal is down
};

// The vowel chart: front to back, closed to open. Every singer is a dot on it
class Pad : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    Pad (Processor&, const tfui::Palette&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
private:
    void timerCallback() override { repaint(); }
    juce::Rectangle<float> field() const { return getLocalBounds().toFloat().withTrimmedBottom (18).reduced (20, 16); }
    Processor& proc; tfui::Palette pal; bool holding = false;
};

class Editor : public tfui::Frame, private tf::Artist
{
public:
    explicit Editor (Processor&);
    ~Editor() override;

private:
    int jobs() const override { return 1; }
    uint64_t settingsBytes() const override;
    bool begin (void*, int, int, double) override;
    bool changed() override;
    bool calm() const override { return still; }
    void job (tf::Recorder&, int, tf::Line&, int) override;
    void band (tf::Recorder&, const tf::Buffer&, uint32_t, uint32_t, uint32_t) override;
    void tick() override;
    void forget() override { seen = {}; field = {}; most = {}; kLook = {}; kView = {}; }

    Processor& proc; Pad pad;
    Engine::Picture seen; tf::Buffer field, most;
    tf::Kernel kLook, kView;
    std::atomic<float> yaw { 0.28f }, tilt { 0.1f }, back { 1.f }; float yaw0 = 0, tilt0 = 0;
    struct Home { float x, y, z; }; std::array<Home, kMost> homes {}; std::array<float, kMost> here {}, bright {};
    float wide = 0, high = 0; double clock = 0; int frames = 0; bool still = false; std::array<float, 5> drawn {};
    juce::MidiKeyboardComponent board;
};
} // namespace tg
