#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include "Biquad.h"
#include "Look.h"
#include "Spatializer.h"

class ThreeQProcessor : public juce::AudioProcessor
{
public:
    static constexpr int numBands = 8;

    ThreeQProcessor();
    ~ThreeQProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::String paramID (int band, const char* name) { return "b" + juce::String (band) + "_" + name; }
    static const juce::StringArray& typeNames();
    static const juce::StringArray& slopeNames();
    static juce::String formatFreq (float hz);

    juce::AudioProcessorValueTreeState apvts;

    // Appearance (message thread only). lookVersion changes when a project is loaded.
    Look getLook() const;
    void setLook (const Look&);
    std::atomic<int> lookVersion { 0 };

    // Where the 3D sound currently is (includes orbit movement), for the 3D Audio view
    std::atomic<float> effectiveAzimuth { 0.0f };

    // Called from the GUI thread: reads post-EQ mono samples for the spectrum analyzer
    int pullAnalyzerSamples (float* dest, int maxNum);

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void pushAnalyzerSamples (const float* src, int num);

    struct Band
    {
        std::atomic<float>* onP = nullptr;
        std::atomic<float>* typeP = nullptr;
        std::atomic<float>* freqP = nullptr;
        std::atomic<float>* gainP = nullptr;
        std::atomic<float>* qP = nullptr;
        std::atomic<float>* slopeP = nullptr;

        juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> freq, q;
        juce::SmoothedValue<float> gain;

        bool on = false;
        int type = -1, slope = -1, numStages = 1;
        bool needsUpdate = true;

        std::array<eq::Coeffs, eq::kMaxStages> coeffs;
        eq::State state[2][eq::kMaxStages];

        void resetState()
        {
            for (auto& ch : state)
                for (auto& s : ch) s.reset();
        }
    };

    std::array<Band, numBands> bands;
    std::atomic<float>* outputP = nullptr;
    juce::SmoothedValue<float> outputGain;

    space::Spatializer spatializer;
    std::atomic<float>* spOn = nullptr;
    std::atomic<float>* spAz = nullptr;
    std::atomic<float>* spEl = nullptr;
    std::atomic<float>* spDist = nullptr;
    std::atomic<float>* spWidth = nullptr;
    std::atomic<float>* spOrbit = nullptr;
    std::atomic<float>* spMix = nullptr;
    double currentSampleRate = 44100.0;

    static constexpr int kSubBlock = 32; // coefficient update interval while knobs move

    juce::AbstractFifo analyzerFifo { 32768 };
    std::vector<float> analyzerBuffer = std::vector<float> (32768, 0.0f);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ThreeQProcessor)
};
