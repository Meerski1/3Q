#pragma once
// Shared helpers for reading/changing EQ bands from any view (2D, 3D) and presets.

#include "PluginProcessor.h"

namespace bandops
{
inline float get (ThreeQProcessor& p, const juce::String& id)
{
    if (auto* v = p.apvts.getRawParameterValue (id))
        return v->load();
    return 0.0f;
}

inline float get (ThreeQProcessor& p, int band, const char* name) { return get (p, ThreeQProcessor::paramID (band, name)); }

// Sets a parameter as one undoable/automatable host gesture
inline void set (ThreeQProcessor& p, const juce::String& id, float value, bool asGesture = true)
{
    if (auto* prm = p.apvts.getParameter (id))
    {
        if (asGesture) prm->beginChangeGesture();
        prm->setValueNotifyingHost (prm->convertTo0to1 (value));
        if (asGesture) prm->endChangeGesture();
    }
}

inline void set (ThreeQProcessor& p, int band, const char* name, float value, bool asGesture = true)
{
    set (p, ThreeQProcessor::paramID (band, name), value, asGesture);
}

inline void gesture (ThreeQProcessor& p, const juce::String& id, bool begin)
{
    if (auto* prm = p.apvts.getParameter (id))
    {
        if (begin) prm->beginChangeGesture();
        else       prm->endChangeGesture();
    }
}

inline bool isOn (ThreeQProcessor& p, int band) { return get (p, band, "on") > 0.5f; }
inline eq::FilterType typeOf (ThreeQProcessor& p, int band) { return (eq::FilterType) (int) get (p, band, "type"); }

// Adds a band at a frequency/gain; returns its index or -1 if all 8 are in use
inline int addBand (ThreeQProcessor& p, float freq, float gain)
{
    for (int b = 0; b < ThreeQProcessor::numBands; ++b)
    {
        if (isOn (p, b))
            continue;

        int type = (int) eq::FilterType::Bell;
        if (freq < 35.0f) type = (int) eq::FilterType::LowCut;
        else if (freq > 17000.0f) type = (int) eq::FilterType::HighCut;

        set (p, b, "type", (float) type);
        set (p, b, "freq", freq);
        set (p, b, "gain", eq::typeUsesGain ((eq::FilterType) type) ? gain : 0.0f);
        set (p, b, "q", type == (int) eq::FilterType::Bell ? 1.0f : 0.71f);
        set (p, b, "on", 1.0f);
        return b;
    }
    return -1;
}

// Builds every active band's filter stages once, then answers magnitude queries quickly
struct Response
{
    std::array<std::array<eq::Coeffs, eq::kMaxStages>, ThreeQProcessor::numBands> coeffs;
    std::array<int, ThreeQProcessor::numBands> stages {};
    double sr = 44100.0;

    explicit Response (ThreeQProcessor& p)
    {
        sr = p.getSampleRate() > 0 ? p.getSampleRate() : 44100.0;
        for (int b = 0; b < ThreeQProcessor::numBands; ++b)
            if (isOn (p, b))
                stages[(size_t) b] = eq::computeBandCoeffs (typeOf (p, b), get (p, b, "freq"), get (p, b, "gain"),
                                                            get (p, b, "q"), (int) get (p, b, "slope"), sr,
                                                            coeffs[(size_t) b].data());
    }

    // band = -1 for the total curve
    float db (double freq, int band = -1) const
    {
        double mag = 1.0;
        for (int b = 0; b < ThreeQProcessor::numBands; ++b)
            if (band < 0 || band == b)
                for (int s = 0; s < stages[(size_t) b]; ++s)
                    mag *= coeffs[(size_t) b][(size_t) s].magnitudeAt (freq, sr);
        return juce::Decibels::gainToDecibels ((float) mag, -100.0f);
    }
};

inline void showBandMenu (ThreeQProcessor& p, int band, std::function<void()> onRemoved)
{
    juce::PopupMenu menu;
    const int curType = (int) get (p, band, "type");
    const auto& names = ThreeQProcessor::typeNames();
    for (int i = 0; i < names.size(); ++i)
        menu.addItem (i + 1, names[i], true, i == curType);

    juce::PopupMenu slopeMenu;
    const int curSlope = (int) get (p, band, "slope");
    const auto& slopes = ThreeQProcessor::slopeNames();
    for (int i = 0; i < slopes.size(); ++i)
        slopeMenu.addItem (50 + i, slopes[i], true, i == curSlope);

    menu.addSeparator();
    menu.addSubMenu ("Cut slope", slopeMenu);
    menu.addSeparator();
    menu.addItem (100, "Remove band");

    menu.showMenuAsync (juce::PopupMenu::Options().withMousePosition(), [&p, band, onRemoved] (int r)
    {
        if (r >= 1 && r <= 7)       set (p, band, "type", (float) (r - 1));
        else if (r >= 50 && r < 53) set (p, band, "slope", (float) (r - 50));
        else if (r == 100)          { set (p, band, "on", 0.0f); if (onRemoved) onRemoved(); }
    });
}
} // namespace bandops
