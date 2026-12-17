#pragma once

#include "PluginProcessor.h"
#include "Look.h"
#include "Media.h"
#include "GlassLookAndFeel.h"
#include "UiFonts.h"
#include "Views3D.h"
#include "Presets.h"

//==============================================================================
// The big interactive graph: analyzer, EQ curve and draggable band nodes
class EQDisplay : public juce::Component
{
public:
    EQDisplay (ThreeQProcessor&, const Look&);

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

    void updateAnalyzer();
    float spectrumDbBetween (float f0, float f1) const;
    void setIntroTime (float seconds) { introTime = seconds; }

    void setSelectedBand (int band);
    int getSelectedBand() const { return selected; }
    std::function<void (int)> onBandSelected;

private:
    juce::Rectangle<float> plot() const { return getLocalBounds().toFloat().reduced (1.0f); }
    float freqToX (float f) const;
    float xToFreq (float x) const;
    float gainToY (float g) const;
    float yToGain (float y) const;

    float getValue (int band, const char* name) const;
    void setValue (int band, const char* name, float value);
    void gesture (int band, const char* name, bool begin);
    bool isOn (int band) const { return getValue (band, "on") > 0.5f; }
    eq::FilterType typeOf (int band) const { return (eq::FilterType) (int) getValue (band, "type"); }
    double sampleRate() const;

    juce::Point<float> nodePosition (int band) const;
    int hitTestNode (juce::Point<float>) const;
    void showBandMenu (int band);

    void drawGrid (juce::Graphics&);
    void drawAnalyzer (juce::Graphics&);
    void drawCurves (juce::Graphics&);
    void drawNodes (juce::Graphics&);

    ThreeQProcessor& proc;
    const Look& look;
    int selected = -1, dragging = -1, hovered = -1;
    float introTime = 100.0f;

    static constexpr int fftOrder = 12;
    static constexpr int fftSize = 1 << fftOrder;
    juce::dsp::FFT fft { fftOrder };
    juce::dsp::WindowingFunction<float> window { (size_t) fftSize, juce::dsp::WindowingFunction<float>::hann };
    std::vector<float> ring, fftData, spectrumDb;
    int ringPos = 0;
};

//==============================================================================
// Bottom glass strip with the selected band's controls and output gain
class BandPanel : public juce::Component
{
public:
    explicit BandPanel (const Look&);
    void paint (juce::Graphics&) override;
    void resized() override;

    juce::Label bandLabel, freqLabel, gainLabel, qLabel, outLabel;
    juce::ToggleButton onButton { "Enabled" };
    juce::ComboBox typeBox, slopeBox;
    juce::Slider freqKnob, gainKnob, qKnob, outKnob;

private:
    void setupKnob (juce::Slider&, juce::Label&, const juce::String&);
    const Look& look;
};

//==============================================================================
// Slide-in "Customize" panel: RGB colours, background media, glass, intro
class SettingsPanel : public juce::Component, private juce::ChangeListener
{
public:
    SettingsPanel();
    ~SettingsPanel() override;

    void setLook (const Look&);
    void setMediaDescription (const juce::String&);

    std::function<void (const Look&)> onLookChanged;
    std::function<void()> onLoadMedia, onReplayIntro, onClose;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void showTab (int);
    void push();

    Look look;
    int tab = 0;

    juce::Label title;
    juce::TextButton closeButton { "Close" };
    juce::TextButton coloursTab { "Colours" }, mediaTab { "Background" };

    // Colours tab
    juce::Label themeLabel, slotLabel;
    juce::ComboBox themeBox, slotBox;
    juce::ColourSelector selector { juce::ColourSelector::showColourAtTop | juce::ColourSelector::editableColour
                                    | juce::ColourSelector::showSliders | juce::ColourSelector::showColourspace
                                    | juce::ColourSelector::showAlphaChannel };
    juce::TextButton resetColours { "Reset colours" };

    // Background tab
    juce::Label mediaInfo;
    juce::TextButton loadMedia { "Add picture / GIF / video..." }, removeMedia { "Remove background" };
    juce::Label fitLabel, mediaOpLabel, glassLabel;
    juce::ComboBox fitBox;
    juce::Slider mediaOpacity, glassSlider;
    juce::ToggleButton introToggle { "Play intro when opened" };
    juce::ToggleButton ambientToggle { "Animated purple glow (when no picture)" };
    juce::TextButton replayIntro { "Replay intro" };

    juce::TextButton saveDefault { "Save as my default look" };
};

//==============================================================================
// Bottom strip for 3D Audio: where the sound is and how it moves
class SpacePanel : public juce::Component
{
public:
    explicit SpacePanel (const Look&);
    void paint (juce::Graphics&) override;
    void resized() override;

    juce::Label title, hint;
    juce::ToggleButton onButton { "Enable" };
    juce::TextButton eightD { "8D orbit" };
    juce::Slider around, height, distance, width, orbit, mix;
    juce::Label aroundL, heightL, distanceL, widthL, orbitL, mixL;

private:
    void setupKnob (juce::Slider&, juce::Label&, const juce::String&);
    const Look& look;
};

//==============================================================================
class ThreeQEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit ThreeQEditor (ThreeQProcessor&);
    ~ThreeQEditor() override;

    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;

    // Used by the presets menu and tests
    void setView (int view);
    void showToast (const juce::String&);

private:
    void timerCallback() override;
    void applyLook (bool updateSettingsPanel);
    void bindBand (int band);
    void loadMediaAsync (const juce::String& path);
    void chooseMedia();
    void startIntro();
    void showPresetsMenu();
    void askToSavePreset();
    void setInputEnabled (bool);
    void drawLogo (juce::Graphics&, juce::Point<float> centre, float height, float alpha, bool glow);
    void drawText3D (juce::Graphics&, const juce::String& text, juce::Point<float> centre, float height,
                     float alpha, float rotation, bool glow);
    void drawIntro (juce::Graphics&);

    ThreeQProcessor& proc;
    juce::SharedResourcePointer<ui::DefaultFont> defaultFont; // bubbly font everywhere
    GlassLookAndFeel lnf;   // declared before all components so it outlives them
    Look look;

    EQDisplay display;
    EQ3DView view3d;
    SpaceView spaceView;
    BandPanel bandPanel;
    SpacePanel spacePanel;
    SettingsPanel settings;
    juce::TextButton customizeButton { "Customize" }, presetsButton { "Presets" };
    juce::TextButton eqTab { "EQ" }, tab3d { "3D EQ" }, spaceTab { "3D Audio" };

    std::shared_ptr<MediaSource> media;
    juce::String mediaPathLoaded;
    int mediaRequest = 0;
    std::unique_ptr<juce::FileChooser> chooser;

    int view = 0;
    double introStartMs = 0.0;
    float introTime = 100.0f;
    bool introPlaying = false;
    bool inputEnabled = true;
    bool settingsOpen = false;
    float settingsAmount = 0.0f;
    float viewFade = 1.0f;
    int seenLookVersion = 0;
    juce::Colour appliedAccent;

    juce::String toastText;
    double toastStartMs = 0.0;

    using SliderAtt = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAtt = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using ComboAtt  = juce::AudioProcessorValueTreeState::ComboBoxAttachment;

    // Declared after the controls so they are destroyed first
    std::unique_ptr<SliderAtt> freqAtt, gainAtt, qAtt, outAtt;
    std::unique_ptr<ButtonAtt> onAtt;
    std::unique_ptr<ComboAtt> typeAtt, slopeAtt;
    std::unique_ptr<SliderAtt> spAroundAtt, spHeightAtt, spDistAtt, spWidthAtt, spOrbitAtt, spMixAtt;
    std::unique_ptr<ButtonAtt> spOnAtt;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ThreeQEditor)
};
