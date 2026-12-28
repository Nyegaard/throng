#pragma once
// The look the family shares: the picture fills the window, the controls sit on a dark sill under it, and a strip in the
// top corner shows what the card is doing. Each plugin brings its own three colours.
#include <juce_audio_processors/juce_audio_processors.h>
#include "FamBase.h"
#include "HostMenu.h"
#include "UserPresets.h"
#include "ScaledEditor.h"
#include "Painter.h"
#include "Stream.h"
#include "Export.h"

namespace tfui
{
struct Palette { juce::Colour ink, sill, line, text, muted, warm, cool; };

juce::Font font (float size, bool bold = false);
juce::Font title (float size);

class Look : public juce::LookAndFeel_V4
{
public:
    explicit Look (const Palette&);
    void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
    void drawComboBox (juce::Graphics&, int, int, bool, int, int, int, int, juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool, bool) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
    void drawTooltip (juce::Graphics&, const juce::String&, int, int) override;
    juce::Rectangle<int> getTooltipBounds (const juce::String&, juce::Point<int>, juce::Rectangle<int>) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override { return font (13.f); }
    juce::Font getPopupMenuFont() override { return font (14.f); }
    juce::Font getTextButtonFont (juce::TextButton&, int) override { return font (13.f); }
    juce::Font getLabelFont (juce::Label& l) override { return l.getFont().getTypefaceName() == "Bahnschrift" ? l.getFont() : font (12.f); }
    Palette pal;
};

class Knob : public juce::Component
{
public:
    Knob (fam::Base&, const char* id, const juce::String& label, const juce::String& tip);
    void resized() override;
private:
    fam::HostMenu<juce::Slider> slider; juce::Label label;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
};

class Choice : public juce::Component
{
public:
    Choice (fam::Base&, const char* id, const juce::String& label, const juce::String& tip);
    void resized() override;
private:
    fam::HostMenu<juce::ComboBox> box; juce::Label label;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> att;
};

class Toggle : public juce::Component
{
public:
    Toggle (fam::Base&, const char* id, const juce::String& word, const juce::String& tip);
    void resized() override { button.setBounds (getLocalBounds()); }
private:
    fam::HostMenu<juce::ToggleButton> button;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> att;
};

// What the card is doing, told by the last couple of hundred chunks of sound
class CardStrip : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    CardStrip (const Palette&, tf::Stats&, std::function<juce::String()> note);
    void paint (juce::Graphics&) override;
    void mouseUp (const juce::MouseEvent&) override { stats.late = 0; repaint(); }
    std::atomic<float>* pictureMs = nullptr;
private:
    void timerCallback() override { repaint(); }
    Palette pal; tf::Stats& stats; std::function<juce::String()> note;
};

// The WAV file made last: drag it into the song, or click to see it in its folder
class WavChip : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit WavChip (const Palette& p) : pal (p) { setMouseCursor (juce::MouseCursor::DraggingHandCursor); }
    void paint (juce::Graphics&) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void show (const juce::File& f, const juce::String& instead);       // instead: something to say when there is no file
private:
    Palette pal; juce::File file; juce::String words; bool dragging = false;
};

// Holds the picture
class Canvas : public juce::Component
{
public:
    void begin (std::shared_ptr<tf::Gpu> g, tf::Artist& a) { if (g != nullptr) { painter = std::make_unique<tf::Painter> (std::move (g), a); painter->onFrame = [this] { repaint(); }; fit(); } }
    void end() { if (painter != nullptr) painter->stop(); painter.reset(); }      // its thread may still ask `painter` for the size
    void resized() override { fit(); }
    void paint (juce::Graphics&) override;
    void fit();
    std::function<void (juce::Graphics&)> over;                        // drawn on top of the picture
    std::function<void (const juce::MouseEvent&)> down, drag, up, moved;
    std::function<void (float)> wheel;
    std::function<void()> twice;
    void mouseDown (const juce::MouseEvent& e) override { if (down) down (e); }
    void mouseDrag (const juce::MouseEvent& e) override { if (drag) drag (e); }
    void mouseUp (const juce::MouseEvent& e) override { if (up) up (e); }
    void mouseMove (const juce::MouseEvent& e) override { if (moved) moved (e); }
    void mouseDoubleClick (const juce::MouseEvent&) override { if (twice) twice(); }
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override { if (wheel) wheel (w.deltaY); }
    std::unique_ptr<tf::Painter> painter;
    juce::String missing;                                              // said instead of a picture when there is no card
    int covered = 0;                                                   // how much of the right side lies under something else
    juce::Colour ink { juce::Colours::black }, text { juce::Colours::white };
};

// The frame every editor in the family has: picture, sill, name, presets, card strip
class Frame : public juce::Component, private juce::Timer
{
public:
    static constexpr int kW = 1080, kH = 700, kSill = 176, kTop = 44;
    Frame (fam::Base&, const Palette&, const juce::String& name, const juce::String& ext, tf::Stats&, std::function<juce::String()> note);
    ~Frame() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    float pictureMs() const { return canvas.painter ? canvas.painter->frameMs.load() : 0.f; }

protected:
    template <class T, class... A> T* put (juce::Rectangle<int> where, A&&... a) { auto c = std::make_unique<T> (base, std::forward<A> (a)...); auto* p = c.get(); addAndMakeVisible (p); p->setBounds (where); p->sendLookAndFeelChange(); parts.push_back (std::move (c)); return p; }
    void heading (const juce::String& text, int x, int w) { heads.push_back ({ text, x, w }); }
    virtual void tick() {}
    fam::Base& base;
    Palette pal; Look look;
    Canvas canvas;
    CardStrip strip;

    // Play, and what: next to the presets
    void addPlay (std::atomic<bool>& on, std::atomic<int>& which, const juce::StringArray& what, const juce::String& tip);
    // WAV files: under the card strip
    void addWav (tf::Exporter&);

private:
    void watch();
    void timerCallback() override { watch(); presets->sync(); about.setText (base.userPresetName.isEmpty() ? base.presetAbout() : "", juce::dontSendNotification); tick(); }
    struct Head { juce::String text; int x, w; };
    juce::String name;
    std::vector<Head> heads;
    std::vector<std::unique_ptr<juce::Component>> parts;
    fam::PresetBox presetBox; std::unique_ptr<fam::PresetMenu> presets;
    juce::TextButton before { "<" }, after { ">" }, play { "Play" };
    juce::ComboBox phrase; std::atomic<bool>* playing = nullptr; std::atomic<int>* playWhat = nullptr;
    tf::Exporter* wavs = nullptr; juce::TextButton wav { "Save as WAV" }; WavChip chip; void wavMenu(); juce::String chipSays;
    tf::Stats& cardStats;
    juce::Label about, nameplate;
    juce::TooltipWindow tips;
};
} // namespace tfui
