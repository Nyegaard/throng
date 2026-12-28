#pragma once
// A factory preset: a name, a line about it, and the knob values that differ from the defaults.
// On its own (no JUCE) so the offline engine tests can read the presets too.
#include <utility>
#include <vector>

namespace fam
{
struct Preset
{
    const char* name; const char* about;
    std::vector<std::pair<const char*, double>> values;
};
} // namespace fam
