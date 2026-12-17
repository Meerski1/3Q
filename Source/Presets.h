#pragma once
// 3Q presets: built-in cut/clean-up/sound-design curves plus your own saved presets.

#include "PluginProcessor.h"

namespace presets
{
struct Band { int type; float freq, gain, q; int slope = 1; };

struct Factory
{
    const char* category;
    const char* name;
    std::vector<Band> bands;
};

const std::vector<Factory>& factory();

// Replaces all 8 bands (unused bands are switched off). Doesn't touch 3D Audio or output.
void apply (ThreeQProcessor&, const std::vector<Band>&);

juce::File userFolder();
juce::Array<juce::File> userPresets();
bool saveUser (ThreeQProcessor&, const juce::String& name, juce::String& error);
bool loadUser (ThreeQProcessor&, const juce::File&);
} // namespace presets
