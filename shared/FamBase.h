#pragma once
// The parts every plugin in the family repeats: a parameter table, factory presets, and saving state.
// A plugin lists its parameters once (fam::Def); the order of that list is the index used to read them on the
// audio thread (value (index)), so nothing is looked up by name while audio runs.
// The knobs, the presets and what a song remembers.
#include <juce_audio_processors/juce_audio_processors.h>
#include "FamPreset.h"
#include <optional>

namespace fam
{
enum Kind { Pct, Bip, Hz, Sec, Ms, Db, Cents, Int, Choice, Bool, Metres, Ratio, FineMs, Powers, Between, HowMany, Rain, Far };       // HowMany: as Powers, and all of them at the top. Between: a row of names, and the blends from one to the next

struct Def
{
    const char* id; const char* name;
    float lo, hi, def;
    float centre = 0.f;            // for a skewed range: the value at the middle of the knob (0 = straight)
    int kind = Pct;
    juce::StringArray choices {};
    std::optional<float> before {};    // what a song saved before this knob existed gets, if that isn't the default
    bool song = false;                 // belongs to the song and not to the sound: a preset leaves it alone
};

// the steps from ms to s and so on lie where the rounding does, or a value a hair under 1 s would read 1000 ms
inline juce::String show (int kind, float v)
{
    switch (kind)
    {
        case Bip:   return (v > 0.005f ? "+" : "") + juce::String (juce::roundToInt (v * 100)) + "%";
        case Hz:    return v >= 19500.f ? juce::String ("Open") : v >= 999.5f ? juce::String (v / 1000.f, 1) + " kHz" : juce::String (juce::roundToInt (v)) + " Hz";
        case Sec:   return v < 0.9995f ? juce::String (juce::roundToInt (v * 1000.f)) + " ms" : juce::String (v, 1) + " s";
        case Ms:    return juce::String (juce::roundToInt (v)) + " ms";
        case Db:    return (v > 0.05f ? "+" : "") + juce::String (v, 1) + " dB";
        case Cents: return juce::String (juce::roundToInt (v)) + " ct";
        case Metres: return v < 0.995f ? juce::String (juce::roundToInt (v * 100)) + " cm" : juce::String (v, 1) + " m";
        case Ratio: return v > 60.f ? juce::String ("Wall") : juce::String (v, v < 9.95f ? 1 : 0) + " : 1";
        case FineMs: return v < 0.995f ? juce::String (v, 2) + " ms" : v < 9.95f ? juce::String (v, 1) + " ms" : v < 999.5f ? juce::String (juce::roundToInt (v)) + " ms" : juce::String (v / 1000.f, 1) + " s";
        case Rain:  return (v < 9.95f ? juce::String (v, 1) : juce::String (juce::roundToInt (v))) + " mm/h";
        case Far:   return v < 995 ? juce::String (juce::roundToInt (v / 10) * 10) + " m" : juce::String (v / 1000, 1) + " km";
        case HowMany: if (v > 18.9f) return "All"; return show (Powers, v);
        case Powers: { const auto n = (juce::int64) std::llround (std::exp2 ((double) v)); auto s = juce::String (n); for (int i = s.length() - 3; i > 0; i -= 3) s = s.substring (0, i) + "," + s.substring (i); return s; }
        default:    return juce::String (juce::roundToInt (v * 100)) + "%";
    }
}

// the way back: what somebody types over a value. Whatever show writes is understood, and a bare number is taken in the unit that is shown
inline float read (int kind, const juce::String& typed, float lo, float hi, float otherwise)
{
    const bool counts = kind == Powers || kind == HowMany; auto s = typed.trim().toLowerCase().replaceCharacter (juce::juce_wchar (0x2212), '-');
    if ((kind == Hz && s.startsWith ("open")) || (kind == Ratio && s.startsWith ("wall")) || (kind == HowMany && s.startsWith ("all"))) return hi;
    s = counts ? s.removeCharacters (", ") : s.replaceCharacter (',', '.');          // 65,536 is one number, and 0,5 is a half
    const auto unit = s.trimCharactersAtStart ("+-.0123456789 "); if (! s.containsAnyOf ("0123456789")) return otherwise;
    float v = s.trimCharactersAtStart ("+ ").getFloatValue(); const bool bare = unit.isEmpty(), k = unit.startsWithChar ('k');
    switch (kind)
    {
        case Hz: case Far: if (k) v *= 1000; break;
        case Sec: if (unit.startsWith ("ms") || (bare && v > hi)) v /= 1000; break;          // short ones are shown in ms, so a bare 250 means that
        case Ms: case FineMs: if (unit.startsWithChar ('s')) v *= 1000; break;
        case Metres: if (unit.startsWith ("cm") || (bare && v > hi)) v /= 100; break;
        case Powers: case HowMany: v = v * (k ? 1000.f : 1.f) >= 1.f ? std::log2 (v * (k ? 1000.f : 1.f)) : lo; break;
        case Db: case Cents: case Ratio: case Rain: break;
        default: v /= 100;
    }
    return juce::jlimit (lo, hi, v);
}

// a row of names and the blends between them: "Bronze +30" is a bit past Bronze
inline juce::String showBetween (const juce::StringArray& names, float v)
{
    const int i = juce::jlimit (0, names.size() - 1, juce::roundToInt (v)); const float off = v - (float) i;
    return names[i] + (std::abs (off) < 0.06f ? "" : off > 0 ? " +" + juce::String (juce::roundToInt (off * 100)) : " " + juce::String (juce::roundToInt (off * 100)));
}
inline float readBetween (const juce::StringArray& names, const juce::String& typed, float lo, float hi, float otherwise)
{
    int best = -1; const auto s = typed.trim();
    for (int i = 0; i < names.size(); ++i) if (s.startsWithIgnoreCase (names[i]) && (best < 0 || names[i].length() > names[best].length())) best = i;
    return best < 0 ? otherwise : juce::jlimit (lo, hi, (float) best + s.substring (names[best].length()).removeCharacters ("+ %").getFloatValue() / 100);
}

class Base : public juce::AudioProcessor
{
public:
    Base (const BusesProperties& buses, juce::String pluginName, std::vector<Def> d, const std::vector<Preset>& p)
        : AudioProcessor (buses), apvts (*this, nullptr, "PARAMS", layout (d)), name (std::move (pluginName)), defs (std::move (d)), presetList (p)
    {
        for (const auto& def : defs) raws.push_back (apvts.getRawParameterValue (def.id));
    }

    float value (int index) const { return raws[(size_t) index]->load (std::memory_order_relaxed); }
    void set (const char* id, float v) { if (auto* prm = apvts.getParameter (id)) prm->setValueNotifyingHost (prm->convertTo0to1 (v)); }
    const char* presetAbout() const { return presetList.empty() ? "" : presetList[(size_t) juce::jlimit (0, (int) presetList.size() - 1, program)].about; }

    bool ofTheSong (const juce::String& id) const { for (const auto& d : defs) if (d.song && id == d.id) return true; return false; }
    virtual std::function<void()> keepSong() { std::vector<std::pair<const char*, float>> had; for (size_t k = 0; k < defs.size(); ++k) if (defs[k].song) had.push_back ({ defs[k].id, value ((int) k) }); return [this, had] { for (const auto& [id, v] : had) set (id, v); }; }
    virtual int pickup() const { return 0; }                 // samples: how long before its note a sound can begin
    virtual juce::String ailing() const { return {}; }       // what kept it from playing everything since it was prepared, if anything did

    const juce::String getName() const override { return name; }
    bool hasEditor() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    void releaseResources() override {}

    // A block without sound can still bring notes, and a key let go in one must not hang: they wait for the next block that has some. True: nothing more to do now
    bool bare (int n, juce::MidiBuffer& midi)
    {
        if (n == 0) { for (const auto m : midi) waiting.addEvent (m.data, m.numBytes, 0); return true; }
        if (! waiting.isEmpty()) { waiting.addEvents (midi, 0, n, 0); midi.swapWith (waiting); waiting.clear(); }
        return false;
    }
    // Switched off by the host, an instrument plays on where nobody hears it. Otherwise a key let go in the meantime would hang, and a piece of the old sound would come out when it is switched on again
    void processBlockBypassed (juce::AudioBuffer<float>& b, juce::MidiBuffer& m) override
    {
        if (! acceptsMidi()) { AudioProcessor::processBlockBypassed (b, m); return; }
        off = true; processBlock (b, m); off = false; fade (b, 1);
    }
    void back (juce::AudioBuffer<float>& b) { if (! off && shut > 0) fade (b, -1); }          // the last line of every instrument's processBlock
    int getNumPrograms() override { return juce::jmax (1, (int) presetList.size()); }
    int getCurrentProgram() override { return program; }
    const juce::String getProgramName (int i) override { return juce::isPositiveAndBelow (i, (int) presetList.size()) ? juce::String (presetList[(size_t) i].name) : juce::String(); }
    void changeProgramName (int, const juce::String&) override {}

    void setCurrentProgram (int i) override
    {
        if (! juce::isPositiveAndBelow (i, (int) presetList.size())) return;
        program = i;
        // every knob back to its default first, so a preset sounds the same whatever was loaded before it
        for (auto* prm : getParameters())
            if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (prm); rp != nullptr)
            {
                float to = ofTheSong (rp->paramID) ? rp->getValue() : rp->getDefaultValue(); for (const auto& [id, v] : presetList[(size_t) i].values) if (rp->paramID == id) to = rp->convertTo0to1 ((float) v);
                if (! juce::exactlyEqual (to, rp->getValue()) || ! ofTheSong (rp->paramID)) rp->setValueNotifyingHost (to);           // once, or a block played meanwhile would hear the default
            }
    }

    void getStateInformation (juce::MemoryBlock& dest) override
    {
        auto state = apvts.copyState();
        state.setProperty ("program", program, nullptr);
        state.setProperty ("userPreset", userPresetName, nullptr);
        if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
    }

    void setStateInformation (const void* data, int size) override
    {
        auto xml = getXmlFromBinary (data, size);
        if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return;
        auto tree = juce::ValueTree::fromXml (*xml);
        program = tree.getProperty ("program", 0);
        userPresetName = tree.getProperty ("userPreset").toString();
        // JUCE leaves a knob that the song doesn't know as it is. It has to become what makes the song sound as it did
        for (const auto& d : defs)
            if (! tree.getChildWithProperty ("id", juce::String (d.id)).isValid())
                tree.appendChild (juce::ValueTree ("PARAM", { { "id", juce::String (d.id) }, { "value", d.before.value_or (d.def) } }), nullptr);
        apvts.replaceState (tree);
    }

    juce::AudioProcessorValueTreeState apvts;
    juce::String userPresetName;   // the user preset last loaded or saved (empty: a factory one)

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout layout (const std::vector<Def>& defs)
    {
        juce::AudioProcessorValueTreeState::ParameterLayout l;
        for (const auto& d : defs)
        {
            const juce::ParameterID pid { d.id, 1 };
            if (d.kind == Choice) l.add (std::make_unique<juce::AudioParameterChoice> (pid, d.name, d.choices, (int) d.def));
            else if (d.kind == Bool) l.add (std::make_unique<juce::AudioParameterBool> (pid, d.name, d.def > 0.5f));
            else if (d.kind == Int) l.add (std::make_unique<juce::AudioParameterInt> (pid, d.name, (int) d.lo, (int) d.hi, (int) d.def));
            else
            {
                juce::NormalisableRange<float> r (d.lo, d.hi);
                if (d.centre > 0.f) r.setSkewForCentre (d.centre);
                const int kind = d.kind; const auto names = d.choices; const float lo = d.lo, hi = d.hi, def = d.def;
                l.add (std::make_unique<juce::AudioParameterFloat> (pid, d.name, r, d.def, juce::AudioParameterFloatAttributes()
                    .withStringFromValueFunction ([kind, names] (float v, int) { return kind == Between ? showBetween (names, v) : show (kind, v); })
                    .withValueFromStringFunction ([kind, names, lo, hi, def] (const juce::String& t) { return kind == Between ? readBetween (names, t, lo, hi, def) : read (kind, t, lo, hi, def); })));
            }
        }
        return l;
    }

    void fade (juce::AudioBuffer<float>& b, int way)
    {
        const float step = (float) way / (float) (0.01 * juce::jmax (8000.0, getSampleRate()));
        for (int i = 0; i < b.getNumSamples(); ++i) { shut = juce::jlimit (0.f, 1.f, shut + step); for (int ch = 0; ch < b.getNumChannels(); ++ch) b.getWritePointer (ch)[i] *= 1 - shut; }
    }
    juce::MidiBuffer waiting; bool off = false; float shut = 0;

    juce::String name;
    std::vector<Def> defs;
    const std::vector<Preset>& presetList;
    std::vector<std::atomic<float>*> raws;
    int program = 0;
};
} // namespace fam
