#include "Ui.h"

namespace tfui
{
#if JUCE_MAC
static const char* const kFace = "Avenir Next";          // the closest a Mac has
#else
static const char* const kFace = "Bahnschrift";
#endif
juce::Font font (float size, bool bold) { return juce::Font (juce::FontOptions (kFace, size, bold ? juce::Font::bold : juce::Font::plain)); }
juce::Font title (float size) { return juce::Font (juce::FontOptions (kFace, size, juce::Font::plain)).withExtraKerningFactor (0.22f); }

Look::Look (const Palette& p) : pal (p)
{
    setColour (juce::ResizableWindow::backgroundColourId, p.ink);
    setColour (juce::Slider::textBoxTextColourId, p.text);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxHighlightColourId, p.warm.withAlpha (0.4f));
    setColour (juce::Label::textColourId, p.muted);
    setColour (juce::ComboBox::textColourId, p.text);
    setColour (juce::ComboBox::backgroundColourId, p.sill);
    setColour (juce::ComboBox::outlineColourId, p.line);
    setColour (juce::ComboBox::arrowColourId, p.warm);
    setColour (juce::PopupMenu::backgroundColourId, p.sill.brighter (0.06f));
    setColour (juce::PopupMenu::textColourId, p.text);
    setColour (juce::PopupMenu::headerTextColourId, p.muted);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, p.warm.withAlpha (0.25f));
    setColour (juce::PopupMenu::highlightedTextColourId, p.text);
    setColour (juce::TextButton::textColourOffId, p.text);
    setColour (juce::TextEditor::backgroundColourId, p.ink);
    setColour (juce::TextEditor::textColourId, p.text);
}

void Look::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float start, float end, juce::Slider& s)
{
    const auto b = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (3.f);
    const float r = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f - 1.5f;
    const auto c = b.getCentre();
    const float ang = start + pos * (end - start);
    const bool both = s.getMinimum() < 0 && s.getMaximum() > 0;
    const float from = both ? start + (float) s.valueToProportionOfLength (0.0) * (end - start) : start;
    juce::Path track, value;
    track.addCentredArc (c.x, c.y, r, r, 0, start, end, true);
    value.addCentredArc (c.x, c.y, r, r, 0, from, ang, true);
    g.setColour (pal.line); g.strokePath (track, juce::PathStrokeType (2.f));
    g.setColour (pal.warm); g.strokePath (value, juce::PathStrokeType (3.f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    // the pointer is a single line, like a gauge's
    const float dx = std::sin (ang), dy = -std::cos (ang);
    g.setColour (s.isMouseOverOrDragging() ? pal.text : pal.text.withAlpha (0.85f));
    g.drawLine (c.x + dx * r * 0.25f, c.y + dy * r * 0.25f, c.x + dx * (r - 5.f), c.y + dy * (r - 5.f), 2.f);
}

void Look::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box)
{
    const auto b = juce::Rectangle<int> (w, h).toFloat().reduced (0.5f);
    g.setColour (pal.ink.withAlpha (0.75f)); g.fillRoundedRectangle (b, 3.f);
    g.setColour (box.isMouseOver (true) || box.hasKeyboardFocus (true) ? pal.warm.withAlpha (0.7f) : pal.line); g.drawRoundedRectangle (b, 3.f, 1.f);
    juce::Path a; const float ax = (float) w - 11.f, ay = (float) h * 0.5f;
    a.addTriangle (ax - 3.5f, ay - 2.f, ax + 3.5f, ay - 2.f, ax, ay + 2.5f);
    g.setColour (pal.warm); g.fillPath (a);
}

void Look::positionComboBoxText (juce::ComboBox& box, juce::Label& l)
{
    l.setBounds (6, 1, box.getWidth() - 24, box.getHeight() - 2);
    l.setFont (getComboBoxFont (box)); l.setMinimumHorizontalScale (0.75f); l.setJustificationType (juce::Justification::centredLeft);
}

void Look::drawToggleButton (juce::Graphics& g, juce::ToggleButton& t, bool over, bool)
{
    const auto b = t.getLocalBounds().toFloat().reduced (0.5f);
    const bool on = t.getToggleState();
    g.setColour (on ? pal.warm.withAlpha (0.22f) : pal.ink.withAlpha (0.6f)); g.fillRoundedRectangle (b, 3.f);
    g.setColour (on ? pal.warm : over ? pal.muted : pal.line); g.drawRoundedRectangle (b, 3.f, 1.f);
    g.setColour (on ? pal.text : pal.muted.brighter (0.2f)); g.setFont (font (13.f));
    g.drawFittedText (t.getButtonText(), t.getLocalBounds().reduced (4, 0), juce::Justification::centred, 1);
}

void Look::drawButtonBackground (juce::Graphics& g, juce::Button& t, const juce::Colour&, bool over, bool down)
{
    const auto b = t.getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (down || t.getToggleState() ? pal.warm.withAlpha (0.3f) : pal.ink.withAlpha (0.7f)); g.fillRoundedRectangle (b, 3.f);
    g.setColour (over ? pal.warm.withAlpha (0.8f) : pal.line); g.drawRoundedRectangle (b, 3.f, 1.f);
}

static juce::TextLayout tipLayout (const juce::String& text, juce::Colour c)
{
    juce::AttributedString s; s.setJustification (juce::Justification::centredLeft); s.append (text, font (13.5f), c);
    juce::TextLayout l; l.createLayout (s, 300.f); return l;
}
juce::Rectangle<int> Look::getTooltipBounds (const juce::String& text, juce::Point<int> p, juce::Rectangle<int> area)
{
    const auto l = tipLayout (text, pal.text); const int w = (int) l.getWidth() + 20, h = (int) l.getHeight() + 14;
    return juce::Rectangle<int> (p.x > area.getCentreX() ? p.x - w - 10 : p.x + 16, p.y > area.getCentreY() ? p.y - h - 8 : p.y + 10, w, h).constrainedWithin (area);
}
void Look::drawTooltip (juce::Graphics& g, const juce::String& text, int w, int h)
{
    g.setColour (pal.sill.brighter (0.05f)); g.fillRect (0, 0, w, h);
    g.setColour (pal.line.brighter (0.2f)); g.drawRect (0, 0, w, h);
    tipLayout (text, pal.text).draw (g, juce::Rectangle<int> (10, 7, w - 20, h - 14).toFloat());
}

//==============================================================================
static void name (juce::Label& l, const juce::String& t) { l.setText (t, juce::dontSendNotification); l.setJustificationType (juce::Justification::centred); l.setInterceptsMouseClicks (false, false); l.setMinimumHorizontalScale (0.8f); }

Knob::Knob (fam::Base& p, const char* id, const juce::String& text, const juce::String& tip)
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 17);
    slider.setTooltip (tip); name (label, text);
    addAndMakeVisible (slider); addAndMakeVisible (label);
    slider.hostParam = p.apvts.getParameter (id);
    att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (p.apvts, id, slider);
}
void Knob::resized() { label.setBounds (0, 0, getWidth(), 16); slider.setBounds (0, 17, getWidth(), getHeight() - 17); }

Choice::Choice (fam::Base& p, const char* id, const juce::String& text, const juce::String& tip)
{
    if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (p.apvts.getParameter (id))) box.addItemList (c->choices, 1);
    box.setTooltip (tip); name (label, text); label.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (box); addAndMakeVisible (label);
    box.hostParam = p.apvts.getParameter (id);
    att = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (p.apvts, id, box);
}
void Choice::resized() { label.setBounds (0, 0, getWidth(), 16); box.setBounds (0, juce::jmax (0, getHeight() - 28), getWidth(), 26); }

Toggle::Toggle (fam::Base& p, const char* id, const juce::String& word, const juce::String& tip)
{
    button.setButtonText (word); button.setTooltip (tip); addAndMakeVisible (button);
    button.hostParam = p.apvts.getParameter (id);
    att = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, id, button);
}

//==============================================================================
CardStrip::CardStrip (const Palette& p, tf::Stats& s, std::function<juce::String()> n) : pal (p), stats (s), note (std::move (n))
{
    setTooltip ("What the graphics card is doing. Bars: how much of the time it had for each chunk of sound it needed. "
                "The dot over a bar: how long until the answer was ready, waiting included. Late: chunks that missed their moment and were faded over. Click to count from zero again.");
    startTimerHz (12);
}

void CardStrip::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds();
    g.setColour (pal.ink.withAlpha (0.72f)); g.fillRoundedRectangle (b.toFloat(), 4.f);
    auto graph = b.reduced (8, 6).removeFromRight (132);
    const float budget = stats.budget.load(); const int at = stats.at.load();
    float sum = 0, worst = 0; int n = 0;
    for (int i = 0; i < 66; ++i)
    {
        // the newest on the right; each bar is the worst of a few chunks
        float run = 0, round = 0;
        for (int k = 0; k < 3; ++k) { const auto j = (size_t) ((at - 1 - (65 - i) * 3 - k + 4 * tf::Stats::kHistory) % tf::Stats::kHistory); run = std::max (run, stats.run[j].load()); round = std::max (round, stats.round[j].load()); }
        if (run > 0) { sum += run; ++n; worst = std::max (worst, round); }
        const float hgt = (float) graph.getHeight(), x = (float) graph.getX() + (float) i * 2.f;
        const float a = juce::jlimit (0.f, 1.f, run / budget), c = juce::jlimit (0.f, 1.f, round / budget);
        g.setColour (a > 0.8f ? pal.warm.withRotatedHue (-0.08f) : pal.cool.withAlpha (0.85f)); g.fillRect (x, (float) graph.getBottom() - a * hgt, 1.5f, juce::jmax (0.5f, a * hgt));
        if (round > 0) { g.setColour (c >= 1.f ? pal.warm : pal.text.withAlpha (0.55f)); g.fillRect (x, (float) graph.getBottom() - c * hgt, 1.5f, 1.2f); }
    }
    g.setColour (pal.line); g.drawHorizontalLine (graph.getY(), (float) graph.getX(), (float) graph.getRight());
    const auto words = b.reduced (10, 4).withTrimmedRight (140);
    const float mean = n ? sum / (float) n : 0;
    g.setFont (font (12.5f)); g.setColour (pal.text);
    const int late = stats.late.load();
    g.drawText (n ? "Card " + (mean / budget < 0.095f ? juce::String (100.f * mean / budget, 1) : juce::String (juce::roundToInt (100.f * mean / budget))) + "%   " + juce::String (mean, 2) + " of " + juce::String (budget, 1) + " ms" + (late ? "   " + juce::String (late) + " late" : juce::String ("   none late")) : juce::String ("Card resting"),
                words.withHeight (words.getHeight() / 2), juce::Justification::centredLeft);
    g.setColour (pal.muted); g.setFont (font (11.5f));
    g.drawFittedText (note ? note() : juce::String(), words.withTrimmedTop (words.getHeight() / 2), juce::Justification::centredLeft, 1);
}

//==============================================================================
void WavChip::show (const juce::File& f, const juce::String& instead)
{
    file = f; words = f != juce::File() ? f.getFileNameWithoutExtension() : instead; setVisible (words.isNotEmpty()); setTooltip (f != juce::File() ? "Drag it straight into your song. A click shows it in its folder" : ""); repaint();
}
void WavChip::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (0.5f); const bool there = file != juce::File(), hot = there && isMouseOverOrDragging();
    g.setColour (pal.sill.withAlpha (hot ? 0.95f : 0.8f)); g.fillRoundedRectangle (r, 4.f); g.setColour (hot ? pal.warm : pal.line); g.drawRoundedRectangle (r, 4.f, 1.f);
    if (there) { g.setColour (pal.warm.withAlpha (hot ? 1.f : 0.75f)); for (int c = 0; c < 2; ++c) for (int d = 0; d < 3; ++d) g.fillEllipse (8.f + (float) c * 5.f, r.getCentreY() - 6.f + (float) d * 5.f, 2.6f, 2.6f); }
    g.setColour (pal.text.withAlpha (there ? 0.95f : 0.7f)); g.setFont (font (12.f)); g.drawFittedText (words, getLocalBounds().withTrimmedLeft (there ? 22 : 8).withTrimmedRight (5), juce::Justification::centredLeft, 1, 0.75f);
}
void WavChip::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging || e.getDistanceFromDragStart() < 4 || ! file.existsAsFile()) return;
    dragging = true; juce::DragAndDropContainer::performExternalDragDropOfFiles ({ file.getFullPathName() }, false, this, [safe = juce::Component::SafePointer<WavChip> (this)] { if (safe != nullptr) { safe->dragging = false; safe->repaint(); } });
}
void WavChip::mouseUp (const juce::MouseEvent& e) { if (! dragging && e.mouseWasClicked() && file.existsAsFile()) file.revealToUser(); }

//==============================================================================
void Canvas::fit()
{
    if (painter == nullptr || getWidth() <= 0) return;
    const float s = juce::jlimit (0.5f, 2.f, juce::Component::getApproximateScaleFactorForComponent (this) * (float) (getPeer() != nullptr ? getPeer()->getPlatformScaleFactor() : 1.0));
    painter->setSize (juce::roundToInt ((float) getWidth() * s), juce::roundToInt ((float) getHeight() * s));
}

void Canvas::paint (juce::Graphics& g)
{
    fit();
    g.fillAll (ink);
    if (painter != nullptr) if (auto img = painter->latest(); img.isValid()) g.drawImage (img, getLocalBounds().toFloat());
    if (missing.isNotEmpty()) { g.setColour (text); g.setFont (font (17.f)); g.drawFittedText (missing, getLocalBounds().withTrimmedRight (covered).reduced (60), juce::Justification::centred, 4); }
    if (over) over (g);
}

//==============================================================================
Frame::Frame (fam::Base& p, const Palette& c, const juce::String& n, const juce::String& ext, tf::Stats& stats, std::function<juce::String()> note)
    : base (p), pal (c), look (c), strip (c, stats, std::move (note)), name (n), chip (c), cardStats (stats), tips (this, 500)
{
    setLookAndFeel (&look); setSize (kW, kH);
    canvas.ink = c.ink; canvas.text = c.text;
    addAndMakeVisible (canvas); addAndMakeVisible (strip); addAndMakeVisible (presetBox); addAndMakeVisible (before); addAndMakeVisible (after); addAndMakeVisible (about); addAndMakeVisible (nameplate);
    nameplate.setText (n, juce::dontSendNotification); nameplate.setInterceptsMouseClicks (false, false); nameplate.setColour (juce::Label::textColourId, c.text);
    presets = std::make_unique<fam::PresetMenu> (p, presetBox, *this, n, ext, p.userPresetName, fam::PresetMenu::Look { c.ink, c.sill, c.text, c.muted, c.warm });
    presets->keepSong = [&p] { return p.keepSong(); };
    presetBox.setTooltip ("Presets. Your own can be saved here too");
    before.onClick = [this] { presets->step (-1); }; after.onClick = [this] { presets->step (1); };
    before.setTooltip ("The preset before this one"); after.setTooltip ("The next preset");
    about.setInterceptsMouseClicks (false, false); about.setFont (font (13.f)); about.setMinimumHorizontalScale (0.8f);
    about.setColour (juce::Label::textColourId, c.text.withAlpha (0.72f));
    startTimerHz (15);
}
void Frame::addPlay (std::atomic<bool>& on, std::atomic<int>& which, const juce::StringArray& what, const juce::String& tip)
{
    playing = &on; playWhat = &which;
    addAndMakeVisible (play); addAndMakeVisible (phrase);
    play.setTooltip (tip); play.onClick = [this] { *playing = ! playing->load(); watch(); };
    phrase.addItemList (what, 1); phrase.setTooltip ("What Play plays"); phrase.setSelectedId (which + 1, juce::dontSendNotification);
    phrase.onChange = [this] { *playWhat = phrase.getSelectedId() - 1; };
    resized(); watch();
}
void Frame::addWav (tf::Exporter& e)
{
    wavs = &e; addAndMakeVisible (wav); addChildComponent (chip);
    wav.setTooltip ("Makes a WAV file of what you just played, of the phrase next to Play, or of one note. You can go on playing meanwhile"); wav.onClick = [this] { if (wavs->busy()) wavs->cancel(); else wavMenu(); };
    resized(); watch();
}
void Frame::wavMenu()
{
    using E = tf::Exporter; const double take = wavs->seconds (E::Take), all = wavs->seconds (E::Minute); const int which = playWhat != nullptr ? playWhat->load() : 0; const juce::String tune = phrase.getItemText (which);
    const auto secs = [] (double s) { return juce::String (s, s < 9.95 ? 1 : 0) + " s"; }; const auto speed = juce::String (wavs->tempo(), 1).trimCharactersAtEnd ("0").trimCharactersAtEnd (".") + " bpm";
    juce::PopupMenu m; m.setLookAndFeel (&look);
    m.addItem (E::Take, take > 0.05 ? "What you just played  (" + secs (take) + ")" : juce::String ("What you just played  (nothing yet)"), take > 0.05);
    if (all > take + 1) m.addItem (E::Minute, "Everything from the last minute  (" + secs (all) + ")");
    m.addSeparator();
    m.addItem (E::Once, tune + ", once, until it has rung out"); m.addItem (E::Loop, tune + " as a loop at " + speed); m.addItem (E::Note, "One note, " + E::keyName (wavs->lastKey()) + ", until it has rung out");
    m.addSeparator(); m.addItem (100, "Show the folder");
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (wav), [safe = juce::Component::SafePointer<Frame> (this), which] (int id)
    {
        if (safe == nullptr || id == 0) return;
        if (id == 100) { const auto f = safe->wavs->folder(); f.createDirectory(); f.revealToUser(); return; }
        safe->wavs->begin (id, which); safe->watch();
    });
}
void Frame::watch()
{
    if (wavs != nullptr)
    {
        const bool busy = wavs->busy(); wav.setButtonText (busy ? "Stop  " + juce::String (juce::roundToInt (100 * wavs->progress())) + "%" : juce::String ("Save as WAV"));
        if (const auto now = wavs->latest().getFullPathName() + "|" + wavs->trouble(); now != chipSays) { chipSays = now; chip.show (wavs->trouble().isEmpty() ? wavs->latest() : juce::File(), wavs->trouble()); }
    }
    if (canvas.painter != nullptr)
    {
        // a window that isn't on any screen at all is having its picture taken
        canvas.painter->watched = canvas.isShowing() || getPeer() == nullptr;
        float sum = 0; for (auto& r : cardStats.run) sum += r.load();
        canvas.painter->soundLoad = sum / (float) tf::Stats::kHistory / juce::jmax (0.01f, cardStats.budget.load());
    }
    if (playWhat != nullptr && phrase.getSelectedId() != *playWhat + 1) phrase.setSelectedId (*playWhat + 1, juce::dontSendNotification);
    if (playing != nullptr) { const bool on = playing->load(); play.setButtonText (on ? "Stop" : "Play"); play.setToggleState (on, juce::dontSendNotification); }
}
Frame::~Frame() { canvas.end(); setLookAndFeel (nullptr); }

void Frame::resized()
{
    canvas.setBounds (0, 0, kW, kH - kSill);
    nameplate.setFont (title (21.f)); nameplate.setBounds (12, 9, 300, 28);
    const int x = 40 + (int) std::ceil (juce::GlyphArrangement::getStringWidth (title (21.f), name));
    before.setBounds (x, 11, 22, 25); presetBox.setBounds (x + 25, 11, 200, 25); after.setBounds (x + 228, 11, 22, 25);
    play.setBounds (x + 262, 11, 50, 25); phrase.setBounds (x + 315, 11, juce::jmin (112, kW - 420 - x - 315), 25);
    about.setBounds (12, 39, 640, 20);
    strip.setBounds (kW - 412, 9, 402, 42); wav.setBounds (kW - 412, 57, 88, 24); chip.setBounds (kW - 319, 57, 172, 24);
}

void Frame::paint (juce::Graphics& g)
{
    g.fillAll (pal.sill);
    g.setColour (pal.line); g.drawHorizontalLine (kH - kSill, 0.f, (float) kW);
    g.setFont (font (12.f, true));
    for (auto& h : heads) { g.setColour (pal.warm); g.drawText (h.text, h.x, kH - kSill + 9, h.w, 16, juce::Justification::centredLeft); if (h.x > 30) { g.setColour (pal.line); g.drawVerticalLine (h.x - 13, (float) (kH - kSill + 12), (float) (kH - 12)); } }
}
} // namespace tfui
