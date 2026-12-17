#include "PluginEditor.h"
#include "BandOps.h"

namespace
{
constexpr float kMinF = 20.0f, kMaxF = 20000.0f;
constexpr float kDbRange = 24.0f;   // visible EQ range: +/- 24 dB
constexpr float kGainLimit = 30.0f;
constexpr float kAnalyzerFloor = -90.0f;
} // namespace

using namespace anim;

//==============================================================================
// EQDisplay
//==============================================================================
EQDisplay::EQDisplay (ThreeQProcessor& p, const Look& l) : proc (p), look (l)
{
    ring.assign ((size_t) fftSize, 0.0f);
    fftData.assign ((size_t) fftSize * 2, 0.0f);
    spectrumDb.assign ((size_t) fftSize / 2, -120.0f);
    setOpaque (false);
}

float EQDisplay::freqToX (float f) const
{
    const auto p = plot();
    return p.getX() + p.getWidth() * std::log (f / kMinF) / std::log (kMaxF / kMinF);
}

float EQDisplay::xToFreq (float x) const
{
    const auto p = plot();
    return kMinF * std::pow (kMaxF / kMinF, (x - p.getX()) / p.getWidth());
}

float EQDisplay::gainToY (float g) const
{
    const auto p = plot();
    return p.getCentreY() - g / kDbRange * p.getHeight() * 0.5f;
}

float EQDisplay::yToGain (float y) const
{
    const auto p = plot();
    return (p.getCentreY() - y) / (p.getHeight() * 0.5f) * kDbRange;
}

float EQDisplay::getValue (int band, const char* name) const
{
    if (auto* v = proc.apvts.getRawParameterValue (ThreeQProcessor::paramID (band, name)))
        return v->load();
    return 0.0f;
}

void EQDisplay::setValue (int band, const char* name, float value)
{
    if (auto* prm = proc.apvts.getParameter (ThreeQProcessor::paramID (band, name)))
        prm->setValueNotifyingHost (prm->convertTo0to1 (value));
}

void EQDisplay::gesture (int band, const char* name, bool begin)
{
    if (auto* prm = proc.apvts.getParameter (ThreeQProcessor::paramID (band, name)))
    {
        if (begin) prm->beginChangeGesture();
        else       prm->endChangeGesture();
    }
}

double EQDisplay::sampleRate() const
{
    const double sr = proc.getSampleRate();
    return sr > 0 ? sr : 44100.0;
}

juce::Point<float> EQDisplay::nodePosition (int band) const
{
    const float x = freqToX (getValue (band, "freq"));
    const float g = eq::typeUsesGain (typeOf (band)) ? juce::jlimit (-kDbRange, kDbRange, getValue (band, "gain")) : 0.0f;
    return { x, gainToY (g) };
}

int EQDisplay::hitTestNode (juce::Point<float> pos) const
{
    if (selected >= 0 && isOn (selected) && nodePosition (selected).getDistanceFrom (pos) < 11.0f)
        return selected;

    for (int b = ThreeQProcessor::numBands - 1; b >= 0; --b)
        if (isOn (b) && nodePosition (b).getDistanceFrom (pos) < 11.0f)
            return b;
    return -1;
}

void EQDisplay::setSelectedBand (int band)
{
    if (band == selected)
        return;
    selected = band;
    if (onBandSelected)
        onBandSelected (band);
    repaint();
}

//==============================================================================
void EQDisplay::updateAnalyzer()
{
    float tmp[1024];
    bool fresh = false;
    int got;
    while ((got = proc.pullAnalyzerSamples (tmp, 1024)) > 0)
    {
        for (int i = 0; i < got; ++i)
        {
            ring[(size_t) ringPos] = tmp[i];
            ringPos = (ringPos + 1) & (fftSize - 1);
        }
        fresh = true;
    }

    const double sr = sampleRate();
    const int half = fftSize / 2;

    if (fresh)
    {
        for (int i = 0; i < fftSize; ++i)
            fftData[(size_t) i] = ring[(size_t) ((ringPos + i) & (fftSize - 1))];
        std::fill (fftData.begin() + fftSize, fftData.end(), 0.0f);

        window.multiplyWithWindowingTable (fftData.data(), (size_t) fftSize);
        fft.performFrequencyOnlyForwardTransform (fftData.data());

        for (int bin = 1; bin < half; ++bin)
        {
            const float f = (float) (bin * sr / fftSize);
            const float db = juce::Decibels::gainToDecibels (fftData[(size_t) bin] / (fftSize * 0.25f), -120.0f)
                           + 4.5f * std::log2 (juce::jmax (f, 20.0f) / 1000.0f);
            auto& s = spectrumDb[(size_t) bin];
            s = db > s ? db : juce::jmax (db, s - 1.2f);
        }
    }
    else
    {
        for (auto& s : spectrumDb)
            s = juce::jmax (-120.0f, s - 1.2f);
    }
}

//==============================================================================
void EQDisplay::paint (juce::Graphics& g)
{
    const auto p = plot();
    drawGlass (g, p, look.colours[Look::Background], look.glass, 12.0f);

    const float gridAlpha = easeOutCubic (phase (introTime, kUiStart + 0.05f, 0.55f));
    const float reveal = easeInOutCubic (phase (introTime, kUiStart + 0.2f, 0.8f));

    {
        juce::Graphics::ScopedSaveState save (g);
        juce::Path clip;
        clip.addRoundedRectangle (p, 12.0f);
        g.reduceClipRegion (clip);

        if (gridAlpha > 0.001f)
        {
            g.beginTransparencyLayer (gridAlpha);
            drawGrid (g);
            drawAnalyzer (g);
            g.endTransparencyLayer();
        }

        if (reveal > 0.001f)
        {
            juce::Graphics::ScopedSaveState curveClip (g);
            if (reveal < 1.0f)
                g.reduceClipRegion (juce::Rectangle<float> (p.getX(), p.getY(), p.getWidth() * reveal + 2.0f, p.getHeight()).toNearestInt());
            drawCurves (g);
        }

        // Glowing sweep line while the curve draws in
        if (reveal > 0.0f && reveal < 1.0f)
        {
            const float x = p.getX() + p.getWidth() * reveal;
            const auto accent = look.colours[Look::Accent];
            g.setGradientFill (juce::ColourGradient (accent.withAlpha (0.0f), x - 60.0f, 0.0f, accent.withAlpha (0.35f), x, 0.0f, false));
            g.fillRect (juce::Rectangle<float> (x - 60.0f, p.getY(), 60.0f, p.getHeight()));
            g.setColour (accent.brighter (0.4f));
            g.fillRect (juce::Rectangle<float> (x - 1.0f, p.getY(), 2.0f, p.getHeight()));
        }

        drawNodes (g);
    }

    bool anyOn = false;
    for (int b = 0; b < ThreeQProcessor::numBands; ++b)
        anyOn = anyOn || isOn (b);

    if (gridAlpha > 0.0f)
    {
        g.setColour (juce::Colours::white.withAlpha (0.7f * gridAlpha));
        g.setFont (ui::font (12.5f));
        g.drawText ("Double-click: add/remove   Drag: freq & gain   Wheel: Q   Right-click: type & cut slope",
                    p.reduced (14.0f, 8.0f).removeFromTop (16.0f), juce::Justification::centredLeft);
    }

    if (! anyOn && gridAlpha > 0.0f)
    {
        g.setColour (juce::Colours::white.withAlpha (0.5f * gridAlpha));
        g.setFont (ui::font (16.0f));
        g.drawText ("Double-click anywhere to add a band", p, juce::Justification::centred);
    }
}

void EQDisplay::drawGrid (juce::Graphics& g)
{
    const auto p = plot();
    const float freqs[] = { 30, 40, 50, 60, 70, 80, 90, 100, 200, 300, 400, 500, 600, 700, 800, 900,
                            1000, 2000, 3000, 4000, 5000, 6000, 7000, 8000, 9000, 10000 };
    for (float f : freqs)
    {
        const bool major = (f == 100 || f == 1000 || f == 10000);
        g.setColour (juce::Colours::white.withAlpha (major ? 0.12f : 0.045f));
        g.drawVerticalLine (juce::roundToInt (freqToX (f)), p.getY(), p.getBottom());
    }

    g.setFont (ui::font (12.0f, true));
    const float labels[] = { 50, 100, 200, 500, 1000, 2000, 5000, 10000 };
    for (float f : labels)
    {
        const juce::String txt = f >= 1000 ? juce::String ((int) (f / 1000)) + "k" : juce::String ((int) f);
        g.setColour (juce::Colours::white.withAlpha (0.85f));
        g.drawText (txt, juce::Rectangle<float> (freqToX (f) - 20, p.getBottom() - 18, 40, 14), juce::Justification::centred);
    }

    for (int db = -18; db <= 18; db += 6)
    {
        const float y = gainToY ((float) db);
        g.setColour (juce::Colours::white.withAlpha (db == 0 ? 0.18f : 0.05f));
        g.drawHorizontalLine (juce::roundToInt (y), p.getX(), p.getRight());
        g.setColour (juce::Colours::white.withAlpha (0.8f));
        g.drawText ((db > 0 ? "+" : "") + juce::String (db), juce::Rectangle<float> (p.getRight() - 34, y - 7, 28, 14),
                    juce::Justification::centredRight);
    }
}

float EQDisplay::spectrumDbBetween (float f0, float f1) const
{
    const double sr = sampleRate();
    const int half = fftSize / 2;
    const double b0 = f0 * fftSize / sr;
    const double b1 = f1 * fftSize / sr;
    if (b1 - b0 < 1.0)
    {
        // Low frequencies: interpolate between bins for a smooth line
        const double b = juce::jlimit (1.0, (double) half - 2, b0);
        const int i = (int) b;
        const float t = (float) (b - i);
        return spectrumDb[(size_t) i] * (1.0f - t) + spectrumDb[(size_t) i + 1] * t;
    }
    float m = -120.0f;
    for (int i = juce::jlimit (1, half - 1, (int) b0); i <= juce::jlimit (1, half - 1, (int) b1); ++i)
        m = juce::jmax (m, spectrumDb[(size_t) i]);
    return m;
}

void EQDisplay::drawAnalyzer (juce::Graphics& g)
{
    const auto p = plot();

    auto dbAt = [this] (float x0, float x1) { return spectrumDbBetween (xToFreq (x0), xToFreq (x1)); };

    juce::Path path;
    path.startNewSubPath (p.getX(), p.getBottom());
    for (float x = p.getX(); x <= p.getRight(); x += 2.0f)
    {
        const float db = juce::jlimit (kAnalyzerFloor, 0.0f, dbAt (x, x + 2.0f));
        path.lineTo (x, juce::jmap (db, kAnalyzerFloor, 0.0f, p.getBottom(), p.getY()));
    }
    path.lineTo (p.getRight(), p.getBottom());
    path.closeSubPath();

    const auto c = look.colours[Look::Analyzer];
    g.setGradientFill (juce::ColourGradient (c.withMultipliedAlpha (0.3f), 0, p.getY(),
                                             c.withMultipliedAlpha (0.02f), 0, p.getBottom(), false));
    g.fillPath (path);
    g.setColour (c.withMultipliedAlpha (0.5f));
    g.strokePath (path, juce::PathStrokeType (1.0f));
}

void EQDisplay::drawCurves (juce::Graphics& g)
{
    const auto p = plot();
    const double sr = sampleRate();
    constexpr int N = ThreeQProcessor::numBands;

    std::array<std::array<eq::Coeffs, eq::kMaxStages>, N> coeffs;
    std::array<int, N> stages {};
    for (int b = 0; b < N; ++b)
        if (isOn (b))
            stages[(size_t) b] = eq::computeBandCoeffs (typeOf (b), getValue (b, "freq"), getValue (b, "gain"),
                                                        getValue (b, "q"), (int) getValue (b, "slope"), sr,
                                                        coeffs[(size_t) b].data());

    const float zeroY = gainToY (0.0f);
    const float clampDb = kDbRange + 8.0f;
    juce::Path total, sel;
    const bool hasSel = selected >= 0 && isOn (selected);

    for (float x = p.getX(); x <= p.getRight() + 1.0f; x += 1.0f)
    {
        const double f = xToFreq (x);
        double mag = 1.0, selMag = 1.0;
        for (int b = 0; b < N; ++b)
            for (int s = 0; s < stages[(size_t) b]; ++s)
            {
                const double m = coeffs[(size_t) b][(size_t) s].magnitudeAt (f, sr);
                mag *= m;
                if (b == selected) selMag *= m;
            }

        const float y = gainToY (juce::jlimit (-clampDb, clampDb, juce::Decibels::gainToDecibels ((float) mag, -100.0f)));
        if (x == p.getX()) total.startNewSubPath (x, y); else total.lineTo (x, y);

        if (hasSel)
        {
            const float ys = gainToY (juce::jlimit (-clampDb, clampDb, juce::Decibels::gainToDecibels ((float) selMag, -100.0f)));
            if (x == p.getX()) { sel.startNewSubPath (x, zeroY); sel.lineTo (x, ys); }
            else sel.lineTo (x, ys);
        }
    }

    if (hasSel)
    {
        sel.lineTo (p.getRight() + 1.0f, zeroY);
        sel.closeSubPath();
        g.setColour (look.band (selected).withMultipliedAlpha (0.25f));
        g.fillPath (sel);
    }

    const auto curve = look.colours[Look::Curve];
    g.setColour (curve.withMultipliedAlpha (0.16f));
    g.strokePath (total, juce::PathStrokeType (7.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (curve);
    g.strokePath (total, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

void EQDisplay::drawNodes (juce::Graphics& g)
{
    int order = 0;
    for (int b = 0; b < ThreeQProcessor::numBands; ++b)
    {
        if (! isOn (b))
            continue;

        // Nodes pop in one after another during the intro
        const float pop = easeOutBack (phase (introTime, kUiStart + 0.6f + 0.07f * (float) order++, 0.4f));
        if (pop <= 0.001f)
            continue;

        const auto pos = nodePosition (b);
        const bool isSel = (b == selected), isHot = (b == hovered || b == dragging);
        const float r = (isSel || isHot ? 9.0f : 7.5f) * pop;
        const auto c = look.band (b);

        g.setColour (c.withAlpha (isSel || isHot ? 0.3f : 0.15f));
        g.fillEllipse (pos.x - r - 6, pos.y - r - 6, (r + 6) * 2, (r + 6) * 2);
        g.setColour (c);
        g.fillEllipse (pos.x - r, pos.y - r, r * 2, r * 2);
        g.setColour (isSel ? juce::Colours::white : juce::Colours::black.withAlpha (0.5f));
        g.drawEllipse (pos.x - r, pos.y - r, r * 2, r * 2, isSel ? 2.0f : 1.0f);

        g.setColour (juce::Colours::black.withAlpha (0.8f));
        g.setFont (ui::font (11.0f * juce::jmin (1.0f, pop), true));
        g.drawText (juce::String (b + 1), juce::Rectangle<float> (pos.x - r, pos.y - r, r * 2, r * 2), juce::Justification::centred);
    }

    const int info = dragging >= 0 ? dragging : hovered; // only while pointing at a dot
    if (info >= 0 && isOn (info) && introTime > kIntroLength)
    {
        const auto pos = nodePosition (info);
        juce::String txt = ThreeQProcessor::formatFreq (getValue (info, "freq"));
        if (eq::typeUsesGain (typeOf (info)))
        {
            const float gain = getValue (info, "gain");
            txt << "   " << (gain > 0 ? "+" : "") << juce::String (gain, 1) << " dB";
        }
        txt << "   Q " << juce::String (getValue (info, "q"), 2);

        const auto p = plot();
        auto box = juce::Rectangle<float> (0, 0, 190, 22).withCentre ({ pos.x, pos.y - 26 });
        box = box.constrainedWithin (p.reduced (4));
        if (box.contains (pos)) box.setY (pos.y + 16);

        drawGlass (g, box, look.colours[Look::Background], 0.85f, 6.0f);
        g.setColour (look.band (info));
        g.drawRoundedRectangle (box, 6.0f, 1.0f);
        g.setColour (juce::Colours::white);
        g.setFont (ui::font (12.0f));
        g.drawText (txt, box, juce::Justification::centred);
    }
}

//==============================================================================
void EQDisplay::mouseMove (const juce::MouseEvent& e)
{
    const int h = hitTestNode (e.position);
    if (h != hovered)
    {
        hovered = h;
        setMouseCursor (h >= 0 ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::CrosshairCursor);
        repaint();
    }
}

void EQDisplay::mouseExit (const juce::MouseEvent&)
{
    hovered = -1;
    repaint();
}

void EQDisplay::mouseDown (const juce::MouseEvent& e)
{
    const int hit = hitTestNode (e.position);

    if (e.mods.isPopupMenu())
    {
        if (hit >= 0)
        {
            setSelectedBand (hit);
            showBandMenu (hit);
        }
        return;
    }

    if (hit >= 0)
    {
        setSelectedBand (hit);
        dragging = hit;
        gesture (hit, "freq", true);
        gesture (hit, "gain", true);
    }
    else
    {
        dragging = -1;
    }
}

void EQDisplay::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging < 0)
        return;

    const auto p = plot();
    const float x = juce::jlimit (p.getX(), p.getRight(), e.position.x);
    const float y = juce::jlimit (p.getY(), p.getBottom(), e.position.y);

    // Hold Alt to lock frequency, Ctrl/Cmd to lock gain
    if (! e.mods.isAltDown())
        setValue (dragging, "freq", juce::jlimit (kMinF, kMaxF, xToFreq (x)));

    if (eq::typeUsesGain (typeOf (dragging)) && ! e.mods.isCommandDown())
        setValue (dragging, "gain", juce::jlimit (-kGainLimit, kGainLimit, yToGain (y)));
}

void EQDisplay::mouseUp (const juce::MouseEvent&)
{
    if (dragging >= 0)
    {
        gesture (dragging, "freq", false);
        gesture (dragging, "gain", false);
    }
    dragging = -1;
}

void EQDisplay::mouseDoubleClick (const juce::MouseEvent& e)
{
    const int hit = hitTestNode (e.position);
    if (hit >= 0)
    {
        gesture (hit, "on", true);
        setValue (hit, "on", 0.0f);
        gesture (hit, "on", false);
        if (selected == hit)
            setSelectedBand (-1);
        return;
    }

    for (int b = 0; b < ThreeQProcessor::numBands; ++b)
    {
        if (isOn (b))
            continue;

        const float f = juce::jlimit (kMinF, kMaxF, xToFreq (e.position.x));
        const float gain = juce::jlimit (-kGainLimit, kGainLimit, yToGain (e.position.y));

        int type = (int) eq::FilterType::Bell;
        if (f < 35.0f) type = (int) eq::FilterType::LowCut;
        else if (f > 17000.0f) type = (int) eq::FilterType::HighCut;

        for (auto* n : { "type", "freq", "gain", "q", "on" }) gesture (b, n, true);
        setValue (b, "type", (float) type);
        setValue (b, "freq", f);
        setValue (b, "gain", eq::typeUsesGain ((eq::FilterType) type) ? gain : 0.0f);
        setValue (b, "q", type == (int) eq::FilterType::Bell ? 1.0f : 0.71f);
        setValue (b, "on", 1.0f);
        for (auto* n : { "type", "freq", "gain", "q", "on" }) gesture (b, n, false);

        setSelectedBand (b);
        return;
    }
}

void EQDisplay::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    int target = hitTestNode (e.position);
    if (target < 0) target = selected;
    if (target < 0 || ! isOn (target))
        return;

    const float delta = w.deltaY != 0.0f ? w.deltaY : w.deltaX;
    const float q = juce::jlimit (0.1f, 18.0f, getValue (target, "q") * std::exp (delta * 1.5f));
    gesture (target, "q", true);
    setValue (target, "q", q);
    gesture (target, "q", false);
}

void EQDisplay::showBandMenu (int band)
{
    juce::PopupMenu menu;
    const int curType = (int) getValue (band, "type");
    const auto& names = ThreeQProcessor::typeNames();
    for (int i = 0; i < names.size(); ++i)
        menu.addItem (i + 1, names[i], true, i == curType);

    juce::PopupMenu slopeMenu;
    const int curSlope = (int) getValue (band, "slope");
    const auto& slopes = ThreeQProcessor::slopeNames();
    for (int i = 0; i < slopes.size(); ++i)
        slopeMenu.addItem (50 + i, slopes[i], true, i == curSlope);

    menu.addSeparator();
    menu.addSubMenu ("Cut slope", slopeMenu);
    menu.addSeparator();
    menu.addItem (100, "Remove band");

    menu.showMenuAsync (juce::PopupMenu::Options().withMousePosition(),
        [safe = juce::Component::SafePointer<EQDisplay> (this), band] (int result)
        {
            if (safe == nullptr || result == 0)
                return;

            const char* name = nullptr;
            float value = 0.0f;
            if (result >= 1 && result <= 7)       { name = "type";  value = (float) (result - 1); }
            else if (result >= 50 && result < 53) { name = "slope"; value = (float) (result - 50); }
            else if (result == 100)               { name = "on";    value = 0.0f; }

            if (name != nullptr)
            {
                safe->gesture (band, name, true);
                safe->setValue (band, name, value);
                safe->gesture (band, name, false);
            }
            if (result == 100 && safe->selected == band)
                safe->setSelectedBand (-1);
        });
}

//==============================================================================
// BandPanel
//==============================================================================
BandPanel::BandPanel (const Look& l) : look (l)
{
    bandLabel.setFont (ui::font (21.0f, true));
    bandLabel.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (bandLabel);
    addAndMakeVisible (onButton);

    typeBox.addItemList (ThreeQProcessor::typeNames(), 1);
    slopeBox.addItemList (ThreeQProcessor::slopeNames(), 1);
    addAndMakeVisible (typeBox);
    addAndMakeVisible (slopeBox);

    setupKnob (freqKnob, freqLabel, "FREQ");
    setupKnob (gainKnob, gainLabel, "GAIN");
    setupKnob (qKnob, qLabel, "Q");
    setupKnob (outKnob, outLabel, "OUTPUT");
}

void BandPanel::setupKnob (juce::Slider& s, juce::Label& l, const juce::String& text)
{
    s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 84, 18);
    addAndMakeVisible (s);

    l.setText (text, juce::dontSendNotification);
    l.setJustificationType (juce::Justification::centred);
    l.setFont (ui::font (12.5f, true));
    l.setColour (juce::Label::textColourId, juce::Colours::white);
    addAndMakeVisible (l);
}

void BandPanel::paint (juce::Graphics& g)
{
    drawGlass (g, getLocalBounds().toFloat().reduced (1.0f), look.colours[Look::Background], look.glass, 12.0f);
}

void BandPanel::resized()
{
    auto bottom = getLocalBounds().reduced (14, 8);

    auto out = bottom.removeFromRight (96);
    outLabel.setBounds (out.removeFromTop (16));
    outKnob.setBounds (out);

    bandLabel.setBounds (bottom.removeFromLeft (96).withHeight (30));

    auto col = bottom.removeFromLeft (150);
    onButton.setBounds (col.removeFromTop (26));
    col.removeFromTop (6);
    typeBox.setBounds (col.removeFromTop (26));
    col.removeFromTop (6);
    slopeBox.setBounds (col.removeFromTop (26));

    bottom.removeFromLeft (16);
    for (auto pair : { std::make_pair (&freqLabel, &freqKnob), std::make_pair (&gainLabel, &gainKnob),
                       std::make_pair (&qLabel, &qKnob) })
    {
        auto k = bottom.removeFromLeft (100);
        pair.first->setBounds (k.removeFromTop (16));
        pair.second->setBounds (k);
    }
}

//==============================================================================
// SettingsPanel
//==============================================================================
SettingsPanel::SettingsPanel()
{
    title.setText ("Customize 3Q", juce::dontSendNotification);
    title.setFont (ui::font (22.0f, true));
    addAndMakeVisible (title);

    addAndMakeVisible (closeButton);
    closeButton.onClick = [this] { if (onClose) onClose(); };

    for (auto* t : { &coloursTab, &mediaTab })
    {
        t->setClickingTogglesState (true);
        t->setRadioGroupId (4242);
        addAndMakeVisible (t);
    }
    coloursTab.onClick = [this] { showTab (0); };
    mediaTab.onClick   = [this] { showTab (1); };
    coloursTab.setToggleState (true, juce::dontSendNotification);

    // ---- Colours
    themeLabel.setText ("Theme", juce::dontSendNotification);
    slotLabel.setText ("Or recolour one part", juce::dontSendNotification);
    for (auto* l : { &themeLabel, &slotLabel })
    {
        l->setFont (ui::font (14.0f, true));
        addChildComponent (l);
    }
    for (int i = 0; i < (int) Look::themes().size(); ++i)
        themeBox.addItem (Look::themes()[(size_t) i].name, i + 1);
    themeBox.setTextWhenNothingSelected ("Pick a colour theme");
    themeBox.onChange = [this]
    {
        if (themeBox.getSelectedId() <= 0)
            return;
        look.applyTheme (themeBox.getSelectedId() - 1);
        selector.setCurrentColour (look.colours[(size_t) (slotBox.getSelectedId() - 1)], juce::dontSendNotification);
        push();
    };
    addChildComponent (themeBox);

    for (int i = 0; i < Look::numSlots; ++i)
        slotBox.addItem (Look::slotName (i), i + 1);
    slotBox.setSelectedId (1, juce::dontSendNotification);
    slotBox.onChange = [this]
    {
        selector.setCurrentColour (look.colours[(size_t) (slotBox.getSelectedId() - 1)], juce::dontSendNotification);
    };
    addChildComponent (slotBox);

    selector.addChangeListener (this);
    addChildComponent (selector);

    resetColours.onClick = [this]
    {
        look.colours = Look::defaults().colours;
        themeBox.setSelectedId (1, juce::dontSendNotification);
        selector.setCurrentColour (look.colours[(size_t) (slotBox.getSelectedId() - 1)], juce::dontSendNotification);
        push();
    };
    addChildComponent (resetColours);

    // ---- Background
    mediaInfo.setJustificationType (juce::Justification::centredLeft);
    mediaInfo.setColour (juce::Label::textColourId, juce::Colours::white.withAlpha (0.85f));
    mediaInfo.setText ("No background yet", juce::dontSendNotification);
    addChildComponent (mediaInfo);

    loadMedia.onClick = [this] { if (onLoadMedia) onLoadMedia(); };
    removeMedia.onClick = [this] { look.mediaPath = {}; push(); };
    addChildComponent (loadMedia);
    addChildComponent (removeMedia);

    fitLabel.setText ("Fit", juce::dontSendNotification);
    fitBox.addItemList ({ "Fill (crop)", "Fit inside", "Stretch" }, 1);
    fitBox.onChange = [this] { look.fitMode = fitBox.getSelectedId() - 1; push(); };
    addChildComponent (fitLabel);
    addChildComponent (fitBox);

    auto setupSlider = [this] (juce::Slider& s, juce::Label& l, const juce::String& text)
    {
        l.setText (text, juce::dontSendNotification);
        s.setSliderStyle (juce::Slider::LinearHorizontal);
        s.setTextBoxStyle (juce::Slider::TextBoxRight, false, 52, 20);
        s.setRange (0.0, 100.0, 1.0);
        s.setTextValueSuffix (" %");
        addChildComponent (l);
        addChildComponent (s);
    };
    setupSlider (mediaOpacity, mediaOpLabel, "Background visibility");
    setupSlider (glassSlider, glassLabel, "Glass (lower = more see-through)");
    mediaOpacity.onValueChange = [this] { look.mediaOpacity = (float) mediaOpacity.getValue() / 100.0f; push(); };
    glassSlider.onValueChange  = [this] { look.glass = (float) glassSlider.getValue() / 100.0f; push(); };

    introToggle.onClick = [this] { look.introOnOpen = introToggle.getToggleState(); push(); };
    ambientToggle.onClick = [this] { look.ambientGlow = ambientToggle.getToggleState(); push(); };
    addChildComponent (ambientToggle);
    replayIntro.onClick = [this] { if (onReplayIntro) onReplayIntro(); };
    addChildComponent (introToggle);
    addChildComponent (replayIntro);

    // ---- Shared
    saveDefault.onClick = [this]
    {
        const bool ok = Look::saveUserDefault (look);
        saveDefault.setButtonText (ok ? "Saved! New 3Q windows will use this look" : "Couldn't save settings");
        juce::Timer::callAfterDelay (2200, [safe = juce::Component::SafePointer<SettingsPanel> (this)]
        {
            if (safe != nullptr)
                safe->saveDefault.setButtonText ("Save as my default look");
        });
    };
    addAndMakeVisible (saveDefault);

    showTab (0);
}

SettingsPanel::~SettingsPanel()
{
    selector.removeChangeListener (this);
}

void SettingsPanel::setLook (const Look& l)
{
    look = l;
    selector.setCurrentColour (look.colours[(size_t) (slotBox.getSelectedId() - 1)], juce::dontSendNotification);
    fitBox.setSelectedId (look.fitMode + 1, juce::dontSendNotification);
    mediaOpacity.setValue (look.mediaOpacity * 100.0f, juce::dontSendNotification);
    glassSlider.setValue (look.glass * 100.0f, juce::dontSendNotification);
    introToggle.setToggleState (look.introOnOpen, juce::dontSendNotification);
    ambientToggle.setToggleState (look.ambientGlow, juce::dontSendNotification);
    repaint();
}

void SettingsPanel::setMediaDescription (const juce::String& text)
{
    mediaInfo.setText (text, juce::dontSendNotification);
}

void SettingsPanel::changeListenerCallback (juce::ChangeBroadcaster*)
{
    const auto slot = (size_t) (slotBox.getSelectedId() - 1);
    const auto c = selector.getCurrentColour();
    if (c != look.colours[slot])
    {
        look.colours[slot] = c;
        push();
    }
}

void SettingsPanel::push()
{
    if (onLookChanged)
        onLookChanged (look);
}

void SettingsPanel::showTab (int t)
{
    tab = t;
    for (juce::Component* c : { (juce::Component*) &themeLabel, (juce::Component*) &themeBox, (juce::Component*) &slotLabel,
                                (juce::Component*) &slotBox, (juce::Component*) &selector, (juce::Component*) &resetColours })
        c->setVisible (tab == 0);

    for (juce::Component* c : { (juce::Component*) &mediaInfo, (juce::Component*) &loadMedia, (juce::Component*) &removeMedia,
                                (juce::Component*) &fitLabel, (juce::Component*) &fitBox, (juce::Component*) &mediaOpLabel,
                                (juce::Component*) &mediaOpacity, (juce::Component*) &glassLabel, (juce::Component*) &glassSlider,
                                (juce::Component*) &introToggle, (juce::Component*) &replayIntro, (juce::Component*) &ambientToggle })
        c->setVisible (tab == 1);
}

void SettingsPanel::paint (juce::Graphics& g)
{
    drawGlass (g, getLocalBounds().toFloat().reduced (1.0f), look.colours[Look::Background],
               juce::jlimit (0.55f, 0.9f, look.glass + 0.45f), 18.0f);
}

void SettingsPanel::resized()
{
    auto r = getLocalBounds().reduced (14, 12);

    auto top = r.removeFromTop (28);
    closeButton.setBounds (top.removeFromRight (64));
    title.setBounds (top);
    r.removeFromTop (8);

    auto tabs = r.removeFromTop (28);
    coloursTab.setBounds (tabs.removeFromLeft (tabs.getWidth() / 2).reduced (2, 0));
    mediaTab.setBounds (tabs.reduced (2, 0));
    r.removeFromTop (10);

    saveDefault.setBounds (r.removeFromBottom (30));
    r.removeFromBottom (10);

    // Colours tab
    {
        auto c = r;
        auto themeRow = c.removeFromTop (28);
        themeLabel.setBounds (themeRow.removeFromLeft (60));
        themeBox.setBounds (themeRow);
        c.removeFromTop (8);
        slotLabel.setBounds (c.removeFromTop (20));
        slotBox.setBounds (c.removeFromTop (26));
        c.removeFromTop (6);
        resetColours.setBounds (c.removeFromBottom (26));
        c.removeFromBottom (6);
        selector.setBounds (c);
    }

    // Background tab
    {
        auto m = r;
        mediaInfo.setBounds (m.removeFromTop (22));
        m.removeFromTop (4);
        loadMedia.setBounds (m.removeFromTop (30));
        m.removeFromTop (6);
        removeMedia.setBounds (m.removeFromTop (26));
        m.removeFromTop (8);

        auto fitRow = m.removeFromTop (26);
        fitLabel.setBounds (fitRow.removeFromLeft (40));
        fitBox.setBounds (fitRow);
        m.removeFromTop (10);

        mediaOpLabel.setBounds (m.removeFromTop (18));
        mediaOpacity.setBounds (m.removeFromTop (24));
        m.removeFromTop (8);
        glassLabel.setBounds (m.removeFromTop (18));
        glassSlider.setBounds (m.removeFromTop (24));
        m.removeFromTop (12);

        auto introRow = m.removeFromTop (26);
        replayIntro.setBounds (introRow.removeFromRight (110));
        introToggle.setBounds (introRow);
        m.removeFromTop (8);
        ambientToggle.setBounds (m.removeFromTop (26));
    }
}

//==============================================================================
// SpacePanel
//==============================================================================
SpacePanel::SpacePanel (const Look& l) : look (l)
{
    title.setText ("3D Audio", juce::dontSendNotification);
    title.setFont (ui::font (21.0f, true));
    addAndMakeVisible (title);

    hint.setText ("Best on headphones", juce::dontSendNotification);
    hint.setFont (ui::font (12.5f));
    hint.setColour (juce::Label::textColourId, juce::Colours::white.withAlpha (0.75f));
    addAndMakeVisible (hint);

    addAndMakeVisible (onButton);
    eightD.setClickingTogglesState (false);
    addAndMakeVisible (eightD);

    setupKnob (around, aroundL, "AROUND");
    setupKnob (height, heightL, "HEIGHT");
    setupKnob (distance, distanceL, "DISTANCE");
    setupKnob (width, widthL, "WIDTH");
    setupKnob (orbit, orbitL, "ORBIT SPEED");
    setupKnob (mix, mixL, "MIX");
}

void SpacePanel::setupKnob (juce::Slider& s, juce::Label& l, const juce::String& text)
{
    s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 84, 18);
    addAndMakeVisible (s);
    l.setText (text, juce::dontSendNotification);
    l.setJustificationType (juce::Justification::centred);
    l.setFont (ui::font (12.5f, true));
    l.setColour (juce::Label::textColourId, juce::Colours::white);
    addAndMakeVisible (l);
}

void SpacePanel::paint (juce::Graphics& g)
{
    drawGlass (g, getLocalBounds().toFloat().reduced (1.0f), look.colours[Look::Background], look.glass, 12.0f);
}

void SpacePanel::resized()
{
    auto r = getLocalBounds().reduced (14, 8);
    auto col = r.removeFromLeft (150);
    title.setBounds (col.removeFromTop (24));
    hint.setBounds (col.removeFromTop (16));
    col.removeFromTop (6);
    onButton.setBounds (col.removeFromTop (26));
    col.removeFromTop (6);
    eightD.setBounds (col.removeFromTop (26).withWidth (120));

    r.removeFromLeft (10);
    const int w = juce::jmin (110, r.getWidth() / 6);
    for (auto pair : { std::make_pair (&aroundL, &around), std::make_pair (&heightL, &height), std::make_pair (&distanceL, &distance),
                       std::make_pair (&widthL, &width), std::make_pair (&orbitL, &orbit), std::make_pair (&mixL, &mix) })
    {
        auto k = r.removeFromLeft (w);
        pair.first->setBounds (k.removeFromTop (16));
        pair.second->setBounds (k);
    }
}

//==============================================================================
// Editor
//==============================================================================
ThreeQEditor::ThreeQEditor (ThreeQProcessor& p)
    : AudioProcessorEditor (&p), proc (p), look (p.getLook()), display (p, look),
      view3d (p, look, display), spaceView (p, look), bandPanel (look), spacePanel (look)
{
    setLookAndFeel (&lnf);
    seenLookVersion = proc.lookVersion.load();

    addAndMakeVisible (display);
    addChildComponent (view3d);
    addChildComponent (spaceView);
    addAndMakeVisible (bandPanel);
    addChildComponent (spacePanel);

    int tabIndex = 0;
    for (auto* t : { &eqTab, &tab3d, &spaceTab })
    {
        t->setClickingTogglesState (true);
        t->setRadioGroupId (777);
        const int v = tabIndex++;
        t->onClick = [this, v] { setView (v); };
        addAndMakeVisible (t);
    }
    addAndMakeVisible (presetsButton);
    addAndMakeVisible (customizeButton);
    addChildComponent (settings); // on top of everything

    display.onBandSelected = [this] (int b) { bindBand (b); };

    outAtt = std::make_unique<SliderAtt> (proc.apvts, "output", bandPanel.outKnob);

    auto& sp = spacePanel;
    spOnAtt     = std::make_unique<ButtonAtt> (proc.apvts, "sp_on", sp.onButton);
    spAroundAtt = std::make_unique<SliderAtt> (proc.apvts, "sp_az", sp.around);
    spHeightAtt = std::make_unique<SliderAtt> (proc.apvts, "sp_el", sp.height);
    spDistAtt   = std::make_unique<SliderAtt> (proc.apvts, "sp_dist", sp.distance);
    spWidthAtt  = std::make_unique<SliderAtt> (proc.apvts, "sp_width", sp.width);
    spOrbitAtt  = std::make_unique<SliderAtt> (proc.apvts, "sp_orbit", sp.orbit);
    spMixAtt    = std::make_unique<SliderAtt> (proc.apvts, "sp_mix", sp.mix);
    sp.eightD.onClick = [this]
    {
        const bool orbiting = bandops::get (proc, "sp_orbit") > 0.0005f;
        bandops::set (proc, "sp_orbit", orbiting ? 0.0f : 0.12f);
        if (! orbiting)
        {
            bandops::set (proc, "sp_on", 1.0f);
            if (bandops::get (proc, "sp_dist") < 15.0f)
                bandops::set (proc, "sp_dist", 35.0f);
        }
    };

    presetsButton.onClick = [this] { showPresetsMenu(); };
    customizeButton.onClick = [this] { settingsOpen = ! settingsOpen; startTimerHz (60); };
    settings.onClose = [this] { settingsOpen = false; startTimerHz (60); };
    settings.onLoadMedia = [this] { chooseMedia(); };
    settings.onReplayIntro = [this] { settingsOpen = false; startIntro(); };
    settings.onLookChanged = [this] (const Look& l)
    {
        const int keepView = look.viewMode;
        look = l;
        look.viewMode = keepView;
        proc.setLook (look);
        applyLook (false);
    };

    int first = -1;
    for (int b = 0; b < ThreeQProcessor::numBands && first < 0; ++b)
        if (bandops::isOn (proc, b))
            first = b;
    bindBand (-1);
    display.setSelectedBand (first);

    applyLook (true);
    setView (look.viewMode);
    viewFade = 1.0f;

    if (look.introOnOpen)
        startIntro();

    setResizable (true, true);
    setResizeLimits (860, 540, 2000, 1250);
    setSize (1040, 640);
    startTimerHz (60);
}

ThreeQEditor::~ThreeQEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void ThreeQEditor::setView (int v)
{
    v = juce::jlimit (0, 2, v);
    if (v != view)
        viewFade = 0.0f; // cross-fade into the new view
    view = v;

    display.setVisible (view == 0);
    view3d.setVisible (view == 1);
    spaceView.setVisible (view == 2);
    bandPanel.setVisible (view != 2);
    spacePanel.setVisible (view == 2);

    eqTab.setToggleState (view == 0, juce::dontSendNotification);
    tab3d.setToggleState (view == 1, juce::dontSendNotification);
    spaceTab.setToggleState (view == 2, juce::dontSendNotification);

    if (look.viewMode != view)
    {
        look.viewMode = view;
        proc.setLook (look);
    }
    startTimerHz (60);
}

void ThreeQEditor::startIntro()
{
    introStartMs = juce::Time::getMillisecondCounterHiRes();
    introPlaying = true;
    introTime = 0.0f;
    setInputEnabled (false);
    startTimerHz (60);
}

void ThreeQEditor::setInputEnabled (bool enabled)
{
    if (enabled == inputEnabled)
        return;
    inputEnabled = enabled;
    for (juce::Component* c : { (juce::Component*) &display, (juce::Component*) &view3d, (juce::Component*) &spaceView,
                                (juce::Component*) &bandPanel, (juce::Component*) &spacePanel, (juce::Component*) &settings,
                                (juce::Component*) &customizeButton, (juce::Component*) &presetsButton,
                                (juce::Component*) &eqTab, (juce::Component*) &tab3d, (juce::Component*) &spaceTab })
        c->setInterceptsMouseClicks (enabled, enabled);
}

void ThreeQEditor::showToast (const juce::String& text)
{
    toastText = text;
    toastStartMs = juce::Time::getMillisecondCounterHiRes();
}

void ThreeQEditor::applyLook (bool updateSettingsPanel)
{
    if (look.colours[Look::Accent] != appliedAccent)
    {
        appliedAccent = look.colours[Look::Accent];
        lnf.setAccent (appliedAccent);
        sendLookAndFeelChange();
    }

    bandPanel.outKnob.setColour (juce::Slider::rotarySliderFillColourId, look.colours[Look::Accent]);
    bindBand (display.getSelectedBand());

    if (updateSettingsPanel)
        settings.setLook (look);

    if (look.mediaPath != mediaPathLoaded)
        loadMediaAsync (look.mediaPath);

    repaint();
}

void ThreeQEditor::bindBand (int band)
{
    auto& bp = bandPanel;
    freqAtt.reset(); gainAtt.reset(); qAtt.reset();
    onAtt.reset(); typeAtt.reset(); slopeAtt.reset();

    const bool valid = band >= 0;
    for (juce::Component* c : { (juce::Component*) &bp.onButton, (juce::Component*) &bp.typeBox, (juce::Component*) &bp.slopeBox,
                                (juce::Component*) &bp.freqKnob, (juce::Component*) &bp.gainKnob, (juce::Component*) &bp.qKnob })
    {
        c->setEnabled (valid);
        c->setAlpha (valid ? 1.0f : 0.35f);
    }

    if (! valid)
    {
        bp.bandLabel.setText ("No band", juce::dontSendNotification);
        bp.bandLabel.setColour (juce::Label::textColourId, juce::Colours::white.withAlpha (0.45f));
        return;
    }

    auto id = [band] (const char* n) { return ThreeQProcessor::paramID (band, n); };
    auto& s = proc.apvts;
    onAtt    = std::make_unique<ButtonAtt> (s, id ("on"), bp.onButton);
    typeAtt  = std::make_unique<ComboAtt> (s, id ("type"), bp.typeBox);
    slopeAtt = std::make_unique<ComboAtt> (s, id ("slope"), bp.slopeBox);
    freqAtt  = std::make_unique<SliderAtt> (s, id ("freq"), bp.freqKnob);
    gainAtt  = std::make_unique<SliderAtt> (s, id ("gain"), bp.gainKnob);
    qAtt     = std::make_unique<SliderAtt> (s, id ("q"), bp.qKnob);

    const auto c = look.band (band);
    for (auto* k : { &bp.freqKnob, &bp.gainKnob, &bp.qKnob })
        k->setColour (juce::Slider::rotarySliderFillColourId, c);

    bp.bandLabel.setText ("Band " + juce::String (band + 1), juce::dontSendNotification);
    bp.bandLabel.setColour (juce::Label::textColourId, c);
}

//==============================================================================
void ThreeQEditor::showPresetsMenu()
{
    juce::PopupMenu menu;
    const auto& list = presets::factory();

    juce::StringArray categories;
    for (auto& f : list)
        categories.addIfNotAlreadyThere (f.category);

    for (auto& cat : categories)
    {
        juce::PopupMenu sub;
        for (int i = 0; i < (int) list.size(); ++i)
            if (cat == list[(size_t) i].category)
                sub.addItem (1 + i, list[(size_t) i].name);
        menu.addSubMenu (cat, sub);
    }

    const auto userFiles = presets::userPresets();
    juce::PopupMenu userMenu;
    for (int i = 0; i < userFiles.size(); ++i)
        userMenu.addItem (1000 + i, userFiles[i].getFileNameWithoutExtension());
    if (userFiles.isEmpty())
        userMenu.addItem (999, "(none saved yet)", false);

    menu.addSeparator();
    menu.addSubMenu ("My presets", userMenu);
    menu.addItem (900, "Save current EQ as preset...");
    menu.addItem (901, "Open my presets folder");

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&presetsButton),
        [safe = juce::Component::SafePointer<ThreeQEditor> (this), userFiles] (int r)
        {
            if (safe == nullptr || r == 0)
                return;
            auto& self = *safe;
            const auto& factoryList = presets::factory();

            if (r >= 1 && r <= (int) factoryList.size())
            {
                const auto& pr = factoryList[(size_t) (r - 1)];
                presets::apply (self.proc, pr.bands);
                self.display.setSelectedBand (pr.bands.empty() ? -1 : 0);
                self.showToast (juce::String ("Preset: ") + pr.name);
            }
            else if (r >= 1000 && r - 1000 < userFiles.size())
            {
                const auto file = userFiles[r - 1000];
                if (presets::loadUser (self.proc, file))
                    self.showToast ("Preset: " + file.getFileNameWithoutExtension());
                else
                    self.showToast ("Couldn't open that preset");
            }
            else if (r == 900)
            {
                self.askToSavePreset();
            }
            else if (r == 901)
            {
                presets::userFolder().createDirectory();
                presets::userFolder().startAsProcess();
            }
        });
}

void ThreeQEditor::askToSavePreset()
{
    auto* w = new juce::AlertWindow ("Save preset", "Give your EQ preset a name:", juce::MessageBoxIconType::NoIcon, this);
    w->addTextEditor ("name", "My preset");
    w->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));

    w->enterModalState (true, juce::ModalCallbackFunction::create (
        [safe = juce::Component::SafePointer<ThreeQEditor> (this), w] (int result)
        {
            if (safe == nullptr || result != 1)
                return;
            juce::String error;
            const auto name = w->getTextEditorContents ("name");
            if (presets::saveUser (safe->proc, name, error))
                safe->showToast ("Saved preset: " + name);
            else
                safe->showToast (error);
        }), true);
}

//==============================================================================
void ThreeQEditor::chooseMedia()
{
    chooser = std::make_unique<juce::FileChooser> ("Choose a picture, GIF or video for 3Q",
                                                   juce::File::getSpecialLocation (juce::File::userPicturesDirectory),
                                                   MediaSource::fileWildcard());

    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [safe = juce::Component::SafePointer<ThreeQEditor> (this)] (const juce::FileChooser& fc)
        {
            if (safe == nullptr)
                return;
            const auto file = fc.getResult();
            if (file == juce::File())
                return;

            safe->look.mediaPath = file.getFullPathName();
            safe->proc.setLook (safe->look);
            safe->applyLook (true);
        });
}

void ThreeQEditor::loadMediaAsync (const juce::String& path)
{
    const int request = ++mediaRequest;
    mediaPathLoaded = path;

    if (path.isEmpty())
    {
        media.reset();
        settings.setMediaDescription ("No background yet");
        return;
    }

    settings.setMediaDescription ("Loading " + juce::File (path).getFileName() + "...");

    juce::Thread::launch ([safe = juce::Component::SafePointer<ThreeQEditor> (this), path, request]
    {
        juce::String error;
        std::shared_ptr<MediaSource> loaded (MediaSource::load (juce::File (path), error).release());

        juce::MessageManager::callAsync ([safe, loaded, error, path, request]
        {
            if (safe == nullptr || safe->mediaRequest != request)
                return;

            if (loaded == nullptr)
            {
                safe->media.reset();
                safe->settings.setMediaDescription ("Couldn't load " + juce::File (path).getFileName());
                safe->showToast (error);
                return;
            }

            loaded->prepareOnMessageThread();
            safe->media = loaded;
            safe->settings.setMediaDescription (loaded->describe() + ": " + juce::File (path).getFileName());
        });
    });
}

//==============================================================================
void ThreeQEditor::timerCallback()
{
    const double now = juce::Time::getMillisecondCounterHiRes();

    // Intro clock
    if (introPlaying)
    {
        introTime = (float) ((now - introStartMs) / 1000.0);
        if (introTime > kIntroLength)
        {
            introPlaying = false;
            introTime = 100.0f;
        }
    }
    display.setIntroTime (introTime);
    setInputEnabled (introTime >= kUsableAt);

    // Fade things in after "Meer!" has shrunk away, and cross-fade between views
    viewFade = juce::jmin (1.0f, viewFade + 0.09f);
    const float panelIn = easeOutCubic (phase (introTime, kUiStart + 0.3f, 0.65f));
    const float headerIn = easeOutCubic (phase (introTime, kUiStart + 0.1f, 0.6f));
    const float viewIn = easeOutCubic (phase (introTime, kUiStart - 0.15f, 0.6f)) * easeOutCubic (viewFade);

    for (auto* panel : { (juce::Component*) &bandPanel, (juce::Component*) &spacePanel })
    {
        panel->setAlpha (panelIn);
        panel->setTransform (juce::AffineTransform::translation (0.0f, (1.0f - panelIn) * 26.0f));
    }
    for (auto* b : { &customizeButton, &presetsButton, &eqTab, &tab3d, &spaceTab })
        b->setAlpha (headerIn);
    display.setAlpha (viewIn);
    view3d.setAlpha (viewIn);
    spaceView.setAlpha (viewIn);

    // Settings panel slide + fade
    const float target = settingsOpen ? 1.0f : 0.0f;
    settingsAmount += (target - settingsAmount) * 0.2f;
    if (std::abs (target - settingsAmount) < 0.002f)
        settingsAmount = target;
    const float sa = easeOutCubic (settingsAmount);
    settings.setVisible (settingsAmount > 0.002f);
    settings.setAlpha (sa);
    settings.setTransform (juce::AffineTransform::translation ((1.0f - sa) * 50.0f, 0.0f));
    customizeButton.setToggleState (settingsOpen, juce::dontSendNotification);
    spacePanel.eightD.setToggleState (bandops::get (proc, "sp_orbit") > 0.0005f, juce::dontSendNotification);

    // Project loaded with a different look?
    if (proc.lookVersion.load() != seenLookVersion)
    {
        seenLookVersion = proc.lookVersion.load();
        look = proc.getLook();
        applyLook (true);
        setView (look.viewMode);
    }

    if (media != nullptr && media->hasFailed())
    {
        media.reset();
        settings.setMediaDescription ("Couldn't play that video");
        showToast ("That video couldn't be played. Try an MP4 (H.264) file.");
    }

    display.updateAnalyzer();
    if (view == 1) view3d.tick (now);
    if (view == 2) spaceView.tick (now);
    repaint();

    const bool animating = introPlaying || settingsAmount != target || viewFade < 1.0f || view != 0
                           || (media != nullptr && media->isAnimated())
                           || (toastText.isNotEmpty() && now - toastStartMs < 4000.0);
    const int wantedMs = animating ? 16 : 33;
    if (getTimerInterval() != wantedMs)
        startTimer (wantedMs);
}

//==============================================================================
void ThreeQEditor::drawText3D (juce::Graphics& g, const juce::String& text, juce::Point<float> centre, float height,
                               float alpha, float rotation, bool glow)
{
    if (alpha <= 0.001f || height < 1.0f)
        return;

    juce::GlyphArrangement ga;
    ga.addLineOfText (juce::Font (ui::font (height, true)), text, 0.0f, 0.0f);
    juce::Path path;
    ga.createPath (path);
    const auto b = path.getBounds();
    path.applyTransform (juce::AffineTransform::translation (-b.getCentreX(), -b.getCentreY())
                             .rotated (rotation)
                             .translated (centre.x, centre.y));

    const auto accent = look.colours[Look::Accent];
    if (glow)
        juce::DropShadow (accent.withAlpha (0.85f * alpha), juce::jmax (1, juce::roundToInt (height * 0.25f)), {}).drawForPath (g, path);

    // Extruded "3D" layers for depth
    for (int i = 6; i >= 1; --i)
    {
        g.setColour (accent.darker (0.6f + 0.1f * (float) i).withAlpha (alpha));
        g.fillPath (path, juce::AffineTransform::translation (0.0f, height * 0.012f * (float) i));
    }

    const auto pb = path.getBounds();
    g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (alpha), pb.getX(), pb.getY(),
                                             accent.brighter (0.2f).withAlpha (alpha), pb.getRight(), pb.getBottom(), false));
    g.fillPath (path);
}

void ThreeQEditor::drawLogo (juce::Graphics& g, juce::Point<float> centre, float height, float alpha, bool glow)
{
    if (alpha <= 0.001f)
        return;

    juce::GlyphArrangement ga;
    ga.addLineOfText (juce::Font (ui::font (height, true)), "3Q", 0.0f, 0.0f);
    juce::Path path;
    ga.createPath (path);
    const auto b = path.getBounds();
    path.applyTransform (juce::AffineTransform::translation (centre.x - b.getCentreX(), centre.y - b.getCentreY()));

    const auto accent = look.colours[Look::Accent];
    if (glow)
        juce::DropShadow (accent.withAlpha (0.85f * alpha), juce::roundToInt (height * 0.25f), {}).drawForPath (g, path);

    const auto pb = path.getBounds();
    g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (alpha), pb.getX(), pb.getY(),
                                             accent.brighter (0.2f).withAlpha (alpha), pb.getRight(), pb.getBottom(), false));
    g.fillPath (path);
}

// Opening animation: "Meer!" pops up with a bounce, shrinks to a point,
// a shockwave ring fires, and the EQ fades in. Controls unlock at kUsableAt.
void ThreeQEditor::drawIntro (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    const float t = introTime;
    const auto accent = look.colours[Look::Accent];
    const auto centre = bounds.getCentre();
    const float baseH = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.3f;

    const float black = 1.0f - easeInOutCubic (phase (t, 1.1f, 0.6f));
    if (black > 0.001f)
        g.fillAll (juce::Colours::black.withAlpha (black));

    const float pop = phase (t, 0.12f, 0.55f);
    const float shrink = phase (t, 0.92f, 0.36f);
    const float scale = easeOutBack (pop) * (1.0f - easeInBack (shrink));
    const float alpha = juce::jmin (1.0f, pop * 3.0f) * (1.0f - phase (t, 1.2f, 0.08f));
    const float wobble = 0.06f * std::sin (pop * 9.0f) * (1.0f - pop);

    // Confetti burst as it pops
    const float burst = phase (t, 0.18f, 0.8f);
    if (burst > 0.0f && burst < 1.0f)
    {
        const float rad = easeOutCubic (burst) * baseH * 1.5f;
        for (int i = 0; i < 18; ++i)
        {
            const float a = juce::MathConstants<float>::twoPi * (float) i / 18.0f + 0.3f;
            const float rr = rad * (0.75f + 0.25f * std::sin ((float) i * 2.3f));
            const auto p = centre + juce::Point<float> (std::cos (a) * rr, std::sin (a) * rr * 0.75f);
            const float dot = 5.0f * (1.0f - burst) + 1.0f;
            g.setColour (look.band (i % 8).withAlpha (1.0f - burst));
            g.fillEllipse (p.x - dot, p.y - dot, dot * 2.0f, dot * 2.0f);
        }
    }

    if (scale > 0.001f && alpha > 0.001f)
    {
        drawText3D (g, "Meer!", centre, baseH * scale, alpha, wobble, true);

        const float sub = alpha * (1.0f - easeInCubic (shrink));
        g.setColour (juce::Colours::white.withAlpha (0.75f * sub));
        g.setFont (ui::font (juce::jmax (11.0f, baseH * 0.1f)));
        g.drawText (juce::String::fromUTF8 ("3 Q   \xc2\xb7   P A R A M E T R I C   E Q"),
                    juce::Rectangle<float> (0.0f, centre.y + baseH * 0.55f * juce::jmax (0.3f, scale), bounds.getWidth(), baseH * 0.2f),
                    juce::Justification::centredTop);
    }

    // Shockwave ring when it vanishes
    const float ring = phase (t, 1.2f, 0.55f);
    if (ring > 0.0f && ring < 1.0f)
    {
        const float rr = easeOutCubic (ring) * juce::jmax (bounds.getWidth(), bounds.getHeight()) * 0.6f;
        g.setColour (accent.withAlpha ((1.0f - ring) * 0.8f));
        g.drawEllipse (centre.x - rr, centre.y - rr, rr * 2.0f, rr * 2.0f, 3.0f * (1.0f - ring) + 0.5f);
    }
}

void ThreeQEditor::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    const auto bg = look.colours[Look::Background];
    g.fillAll (bg.withAlpha (1.0f));

    // Background picture / GIF / video
    if (media != nullptr)
    {
        const auto img = media->getFrame();
        if (img.isValid())
        {
            const juce::RectanglePlacement placement = look.fitMode == 0 ? juce::RectanglePlacement (juce::RectanglePlacement::fillDestination | juce::RectanglePlacement::centred)
                                                     : look.fitMode == 1 ? juce::RectanglePlacement (juce::RectanglePlacement::centred)
                                                                         : juce::RectanglePlacement (juce::RectanglePlacement::stretchToFit);
            g.setImageResamplingQuality (juce::Graphics::mediumResamplingQuality);
            g.setOpacity (look.mediaOpacity);
            g.drawImage (img, bounds, placement);
            g.setOpacity (1.0f);
        }
    }

    else if (look.ambientGlow)
    {
        // Drifting purple glow so the see-through glass has something to show
        const float t = (float) (juce::Time::getMillisecondCounterHiRes() / 1000.0);
        const juce::Colour glows[] = { look.colours[Look::Accent], look.band (3), look.band (6) };
        const float speeds[] = { 0.11f, 0.08f, 0.13f };
        for (int i = 0; i < 3; ++i)
        {
            const float px = bounds.getWidth() * (0.5f + 0.38f * std::sin (t * speeds[i] + (float) i * 2.1f));
            const float py = bounds.getHeight() * (0.5f + 0.34f * std::cos (t * speeds[i] * 1.3f + (float) i * 1.7f));
            const float rad = juce::jmax (bounds.getWidth(), bounds.getHeight()) * (0.42f + 0.06f * (float) i);
            g.setGradientFill (juce::ColourGradient (glows[i].withAlpha (0.42f), px, py, glows[i].withAlpha (0.0f), px + rad, py, true));
            g.fillAll();
        }
    }

    // Soft vignette keeps text readable over busy backgrounds
    g.setGradientFill (juce::ColourGradient (bg.withAlpha (0.0f), bounds.getCentreX(), bounds.getCentreY(),
                                             bg.withAlpha (0.45f), 0.0f, 0.0f, true));
    g.fillAll();

    const float headerIn = easeOutCubic (phase (introTime, kUiStart + 0.1f, 0.6f));
    if (headerIn > 0.0f)
        drawLogo (g, { 36.0f, 22.0f }, 30.0f, headerIn, false);
}

void ThreeQEditor::paintOverChildren (juce::Graphics& g)
{
    if (introTime < kIntroLength)
        drawIntro (g);

    if (toastText.isNotEmpty())
    {
        const float age = (float) ((juce::Time::getMillisecondCounterHiRes() - toastStartMs) / 1000.0);
        const float a = easeOutCubic (phase (age, 0.0f, 0.25f)) * (1.0f - easeInCubic (phase (age, 3.2f, 0.6f)));
        if (a > 0.0f)
        {
            const auto box = juce::Rectangle<float> (0, 0, juce::jmin (520.0f, (float) getWidth() - 40.0f), 36.0f)
                                 .withCentre ({ getWidth() * 0.5f, (float) getHeight() - 166.0f });
            g.beginTransparencyLayer (a);
            drawGlass (g, box, look.colours[Look::Background], 0.92f, 10.0f);
            g.setColour (juce::Colours::white);
            g.setFont (ui::font (13.0f));
            g.drawText (toastText, box.reduced (10, 0), juce::Justification::centred);
            g.endTransparencyLayer();
        }
        else if (age > 4.0f)
        {
            toastText.clear();
        }
    }
}

void ThreeQEditor::resized()
{
    auto r = getLocalBounds();
    auto header = r.removeFromTop (44).reduced (0, 9);
    header.removeFromLeft (70);
    eqTab.setBounds (header.removeFromLeft (58));
    header.removeFromLeft (4);
    tab3d.setBounds (header.removeFromLeft (70));
    header.removeFromLeft (4);
    spaceTab.setBounds (header.removeFromLeft (84));
    header.removeFromRight (12);
    customizeButton.setBounds (header.removeFromRight (104));
    header.removeFromRight (8);
    presetsButton.setBounds (header.removeFromRight (90));

    auto bottom = r.removeFromBottom (132).reduced (10, 0).withTrimmedBottom (10);
    bandPanel.setBounds (bottom);
    spacePanel.setBounds (bottom);
    r.removeFromBottom (10);
    const auto viewArea = r.reduced (10, 0);
    display.setBounds (viewArea);
    view3d.setBounds (viewArea);
    spaceView.setBounds (viewArea);

    settings.setBounds (getLocalBounds().withTrimmedTop (44).reduced (10, 0).withTrimmedBottom (10)
                            .removeFromRight (360));
}
