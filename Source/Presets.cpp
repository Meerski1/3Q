#include "Presets.h"
#include "BandOps.h"

namespace presets
{
namespace
{
// Filter types
constexpr int Bell = 0, LowShelf = 1, HighShelf = 2, LowCut = 3, HighCut = 4, Notch = 5;
// Slopes
constexpr int s12 = 0, s24 = 1, s48 = 2;
} // namespace

const std::vector<Factory>& factory()
{
    static const std::vector<Factory> list = {
        // ---------------- Cuts & clean-up
        { "Cuts & Clean-up", "Sub Clean (cut below 30 Hz)",   { { LowCut, 30, 0, 0.71f, s24 } } },
        { "Cuts & Clean-up", "Rumble Remover (80 Hz)",        { { LowCut, 80, 0, 0.71f, s24 } } },
        { "Cuts & Clean-up", "Steep Low Cut (120 Hz)",        { { LowCut, 120, 0, 0.71f, s48 } } },
        { "Cuts & Clean-up", "Mud Cut (300 Hz)",              { { LowCut, 35, 0, 0.71f, s24 }, { Bell, 300, -4.0f, 1.2f } } },
        { "Cuts & Clean-up", "Boxiness Cut (500 Hz)",         { { Bell, 500, -4.0f, 1.8f } } },
        { "Cuts & Clean-up", "Harshness Cut (3.5 kHz)",       { { Bell, 3500, -3.5f, 2.5f } } },
        { "Cuts & Clean-up", "De-Ess (7 kHz)",                { { Bell, 7000, -5.0f, 4.0f } } },
        { "Cuts & Clean-up", "Hiss Cut (above 14 kHz)",       { { HighCut, 14000, 0, 0.71f, s24 } } },
        { "Cuts & Clean-up", "Hum Remover (60 Hz, US)",       { { Notch, 60, 0, 8.0f }, { Notch, 120, 0, 8.0f }, { Notch, 180, 0, 8.0f } } },
        { "Cuts & Clean-up", "Hum Remover (50 Hz, EU/UK)",    { { Notch, 50, 0, 8.0f }, { Notch, 100, 0, 8.0f }, { Notch, 150, 0, 8.0f } } },
        { "Cuts & Clean-up", "Band-Pass Focus (mids only)",   { { LowCut, 200, 0, 0.71f, s24 }, { HighCut, 6000, 0, 0.71f, s24 } } },

        // ---------------- High-end cuts
        { "High-End Cuts", "Soft High Cut (16 kHz)",        { { HighCut, 16000, 0, 0.71f, s12 } } },
        { "High-End Cuts", "High Cut (12 kHz)",             { { HighCut, 12000, 0, 0.71f, s24 } } },
        { "High-End Cuts", "Dark High Cut (8 kHz)",         { { HighCut, 8000, 0, 0.71f, s24 } } },
        { "High-End Cuts", "Very Dark (5 kHz, steep)",      { { HighCut, 5000, 0, 0.71f, s48 } } },
        { "High-End Cuts", "Tame Harsh Hi-Hats",            { { Bell, 6000, -3.5f, 2.0f }, { HighShelf, 12000, -2.5f, 0.71f } } },
        { "High-End Cuts", "Tame Cymbals",                  { { Bell, 4500, -2.5f, 1.5f }, { HighCut, 14000, 0, 0.71f, s12 } } },
        { "High-End Cuts", "Smooth Vocal Highs",            { { Bell, 5500, -2.5f, 3.0f }, { Bell, 8500, -2.0f, 3.0f }, { HighCut, 17000, 0, 0.71f, s12 } } },
        { "High-End Cuts", "Remove Fizz / Digital Hiss",    { { Bell, 9000, -2.0f, 2.0f }, { HighCut, 15000, 0, 0.71f, s48 } } },
        { "High-End Cuts", "Shine, then Cut 18 kHz",        { { HighShelf, 9000, 2.5f, 0.71f }, { HighCut, 18000, 0, 0.71f, s24 } } },

        // ---------------- 808s & sub
        { "808 & Sub", "808 Sub Only (cut above 150 Hz)",   { { LowCut, 25, 0, 0.71f, s24 }, { HighCut, 150, 0, 0.71f, s24 } } },
        { "808 & Sub", "808 Clean Sub (cut below 30 Hz)",   { { LowCut, 30, 0, 0.71f, s48 } } },
        { "808 & Sub", "808 Make Room for Kick",            { { LowCut, 28, 0, 0.71f, s24 }, { Bell, 60, -3.5f, 1.8f } } },
        { "808 & Sub", "808 Remove Mud",                    { { LowCut, 28, 0, 0.71f, s24 }, { Bell, 250, -4.0f, 1.2f }, { Bell, 450, -2.0f, 1.5f } } },
        { "808 & Sub", "808 Tame Distortion Fizz",          { { Bell, 1200, -2.0f, 1.0f }, { HighCut, 3000, 0, 0.71f, s24 } } },
        { "808 & Sub", "808 Punch & Knock",                 { { LowCut, 28, 0, 0.71f, s24 }, { Bell, 55, 2.5f, 1.2f }, { Bell, 300, -2.5f, 1.2f }, { Bell, 1000, 2.0f, 1.5f } } },
        { "808 & Sub", "808 Loud on Phone Speakers",        { { LowCut, 30, 0, 0.71f, s24 }, { Bell, 120, 3.0f, 1.0f }, { Bell, 800, 2.0f, 1.2f } } },
        { "808 & Sub", "Sub Bass Tight & Clean",            { { LowCut, 30, 0, 0.71f, s48 }, { LowShelf, 60, 2.0f, 0.71f }, { HighCut, 300, 0, 0.71f, s24 } } },
        { "808 & Sub", "Clear the Low End (non-bass tracks)", { { LowCut, 150, 0, 0.71f, s48 } } },

        // ---------------- Drums & bass
        { "Drums & Bass", "Kick Punch",       { { LowCut, 25, 0, 0.71f, s24 }, { Bell, 60, 3.0f, 1.2f }, { Bell, 350, -4.0f, 1.5f }, { Bell, 4000, 2.5f, 1.0f } } },
        { "Drums & Bass", "808 Tame & Tight", { { LowCut, 28, 0, 0.71f, s24 }, { Bell, 55, 2.0f, 1.0f }, { Bell, 200, -3.0f, 1.4f }, { HighCut, 8000, 0, 0.71f, s12 } } },
        { "Drums & Bass", "Snare Crack",      { { LowCut, 80, 0, 0.71f, s24 }, { Bell, 200, 2.0f, 1.2f }, { Bell, 800, -3.0f, 2.0f }, { Bell, 5000, 3.0f, 1.0f } } },
        { "Drums & Bass", "Hi-Hat Clean",     { { LowCut, 400, 0, 0.71f, s24 }, { Bell, 3000, -2.5f, 2.0f }, { HighShelf, 12000, 2.0f, 0.71f } } },
        { "Drums & Bass", "Bass Tighten",     { { LowCut, 35, 0, 0.71f, s24 }, { Bell, 250, -3.0f, 1.3f }, { HighCut, 5000, 0, 0.71f, s12 } } },

        // ---------------- Vocals & instruments
        { "Vocals & Instruments", "Vocal Clean-up",       { { LowCut, 90, 0, 0.71f, s24 }, { Bell, 250, -3.0f, 1.4f }, { Bell, 3000, 2.0f, 1.0f }, { Bell, 7000, -3.0f, 4.0f }, { HighShelf, 12000, 2.5f, 0.71f } } },
        { "Vocals & Instruments", "Rap Vocal Presence",   { { LowCut, 100, 0, 0.71f, s24 }, { Bell, 300, -3.0f, 1.2f }, { Bell, 2500, 3.0f, 1.0f }, { HighShelf, 10000, 3.0f, 0.71f } } },
        { "Vocals & Instruments", "Background Vocals",    { { LowCut, 200, 0, 0.71f, s24 }, { Bell, 2500, -2.0f, 1.0f }, { HighShelf, 9000, 2.0f, 0.71f } } },
        { "Vocals & Instruments", "Guitar / Keys Room",   { { LowCut, 120, 0, 0.71f, s24 }, { Bell, 400, -2.5f, 1.2f }, { HighCut, 15000, 0, 0.71f, s12 } } },
        { "Vocals & Instruments", "Pads Out of the Way",  { { LowCut, 200, 0, 0.71f, s24 }, { Bell, 1000, -2.0f, 0.8f }, { HighCut, 10000, 0, 0.71f, s12 } } },

        // ---------------- Effects
        { "Effects", "Telephone",           { { LowCut, 400, 0, 0.71f, s48 }, { HighCut, 3200, 0, 0.71f, s48 }, { Bell, 1500, 4.0f, 1.0f } } },
        { "Effects", "Old Radio",           { { LowCut, 250, 0, 0.71f, s24 }, { HighCut, 5000, 0, 0.71f, s24 }, { Bell, 1800, 3.0f, 1.5f } } },
        { "Effects", "Lo-Fi",               { { LowCut, 150, 0, 0.71f, s24 }, { HighCut, 4500, 0, 0.71f, s24 }, { Bell, 900, 2.0f, 0.8f } } },
        { "Effects", "Underwater",          { { HighCut, 600, 0, 0.71f, s48 }, { Bell, 250, 3.0f, 1.0f } } },
        { "Effects", "Next Room (muffled)", { { HighCut, 900, 0, 0.71f, s24 }, { LowShelf, 120, 3.0f, 0.71f } } },
        { "Effects", "Air Boost",           { { HighShelf, 10000, 4.0f, 0.71f } } },

        // ---------------- Mix & master
        { "Mix & Master", "Master Polish", { { LowCut, 25, 0, 0.71f, s24 }, { Bell, 250, -1.5f, 1.0f }, { HighShelf, 11000, 2.0f, 0.71f } } },
        { "Mix & Master", "Smile Curve",   { { LowShelf, 100, 3.0f, 0.71f }, { Bell, 1000, -2.0f, 0.7f }, { HighShelf, 8000, 3.0f, 0.71f } } },
        { "Mix & Master", "Flat (reset all bands)", {} },
    };
    return list;
}

void apply (ThreeQProcessor& p, const std::vector<Band>& bands)
{
    for (int b = 0; b < ThreeQProcessor::numBands; ++b)
    {
        if (b < (int) bands.size())
        {
            const auto& d = bands[(size_t) b];
            bandops::set (p, b, "type", (float) d.type);
            bandops::set (p, b, "freq", d.freq);
            bandops::set (p, b, "gain", d.gain);
            bandops::set (p, b, "q", d.q);
            bandops::set (p, b, "slope", (float) d.slope);
            bandops::set (p, b, "on", 1.0f);
        }
        else if (bandops::isOn (p, b))
        {
            bandops::set (p, b, "on", 0.0f);
        }
    }
}

juce::File userFolder()
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("3Q Presets");
}

juce::Array<juce::File> userPresets()
{
    auto files = userFolder().findChildFiles (juce::File::findFiles, false, "*.3qpreset");
    files.sort();
    return files;
}

bool saveUser (ThreeQProcessor& p, const juce::String& rawName, juce::String& error)
{
    const auto name = juce::File::createLegalFileName (rawName.trim());
    if (name.isEmpty())
    {
        error = "Please type a name for the preset";
        return false;
    }

    auto folder = userFolder();
    if (! folder.createDirectory())
    {
        error = "Couldn't create " + folder.getFullPathName();
        return false;
    }

    juce::XmlElement xml ("THREEQ_PRESET");
    xml.setAttribute ("name", rawName.trim());
    for (auto* prm : p.getParameters())
        if (auto* withId = dynamic_cast<juce::AudioProcessorParameterWithID*> (prm))
            if (withId->paramID.startsWith ("b"))
            {
                auto* e = xml.createNewChildElement ("PARAM");
                e->setAttribute ("id", withId->paramID);
                e->setAttribute ("value", (double) bandops::get (p, withId->paramID));
            }

    if (! xml.writeTo (folder.getChildFile (name + ".3qpreset")))
    {
        error = "Couldn't write the preset file";
        return false;
    }
    return true;
}

bool loadUser (ThreeQProcessor& p, const juce::File& file)
{
    auto xml = juce::XmlDocument::parse (file);
    if (xml == nullptr || ! xml->hasTagName ("THREEQ_PRESET"))
        return false;

    for (auto* e : xml->getChildWithTagNameIterator ("PARAM"))
        bandops::set (p, e->getStringAttribute ("id"), (float) e->getDoubleAttribute ("value"));
    return true;
}
} // namespace presets
