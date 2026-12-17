#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
juce::NormalisableRange<float> logRange (float lo, float hi)
{
    return juce::NormalisableRange<float> (
        lo, hi,
        [] (float s, float e, float t) { return s * std::pow (e / s, t); },
        [] (float s, float e, float v) { return std::log (v / s) / std::log (e / s); },
        [] (float s, float e, float v) { return juce::jlimit (s, e, v); });
}
} // namespace

const juce::StringArray& ThreeQProcessor::typeNames()
{
    static const juce::StringArray names { "Bell", "Low Shelf", "High Shelf", "Low Cut", "High Cut", "Notch", "Band Pass" };
    return names;
}

const juce::StringArray& ThreeQProcessor::slopeNames()
{
    static const juce::StringArray names { "12 dB/oct", "24 dB/oct", "48 dB/oct" };
    return names;
}

juce::String ThreeQProcessor::formatFreq (float hz)
{
    return hz >= 1000.0f ? juce::String (hz / 1000.0f, 2) + " kHz"
                         : juce::String (hz, hz < 100.0f ? 1 : 0) + " Hz";
}

juce::AudioProcessorValueTreeState::ParameterLayout ThreeQProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    const float defaultFreqs[numBands] = { 40.f, 120.f, 300.f, 800.f, 2000.f, 5000.f, 10000.f, 16000.f };

    for (int i = 0; i < numBands; ++i)
    {
        const String n = "Band " + String (i + 1) + " ";
        auto group = std::make_unique<AudioProcessorParameterGroup> ("band" + String (i), "Band " + String (i + 1), "|");

        group->addChild (std::make_unique<AudioParameterBool> (ParameterID { paramID (i, "on"), 1 }, n + "On", false));

        group->addChild (std::make_unique<AudioParameterChoice> (ParameterID { paramID (i, "type"), 1 }, n + "Type", typeNames(), 0));

        group->addChild (std::make_unique<AudioParameterFloat> (
            ParameterID { paramID (i, "freq"), 1 }, n + "Freq", logRange (20.f, 20000.f), defaultFreqs[i],
            AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return formatFreq (v); })));

        group->addChild (std::make_unique<AudioParameterFloat> (
            ParameterID { paramID (i, "gain"), 1 }, n + "Gain", NormalisableRange<float> (-30.f, 30.f, 0.01f), 0.f,
            AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int)
                { return (v > 0 ? "+" : "") + String (v, 1) + " dB"; })));

        group->addChild (std::make_unique<AudioParameterFloat> (
            ParameterID { paramID (i, "q"), 1 }, n + "Q", logRange (0.1f, 18.f), 1.0f,
            AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v, 2); })));

        group->addChild (std::make_unique<AudioParameterChoice> (ParameterID { paramID (i, "slope"), 1 }, n + "Slope", slopeNames(), 1));

        layout.add (std::move (group));
    }

    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { "output", 1 }, "Output Gain", NormalisableRange<float> (-24.f, 24.f, 0.01f), 0.f,
        AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int)
            { return (v > 0 ? "+" : "") + String (v, 1) + " dB"; })));

    // ---- 3D headphone audio
    auto degText = [] (float v, int) { return String (juce::roundToInt (v)) + juce::String::fromUTF8 ("\xc2\xb0"); };
    auto pctText = [] (float v, int) { return String (juce::roundToInt (v)) + " %"; };
    auto sp = std::make_unique<AudioProcessorParameterGroup> ("space", "3D Audio", "|");
    sp->addChild (std::make_unique<AudioParameterBool> (ParameterID { "sp_on", 1 }, "3D Audio On", false));
    sp->addChild (std::make_unique<AudioParameterFloat> (ParameterID { "sp_az", 1 }, "3D Around",
        NormalisableRange<float> (-180.f, 180.f, 0.1f), 0.f, AudioParameterFloatAttributes().withStringFromValueFunction (degText)));
    sp->addChild (std::make_unique<AudioParameterFloat> (ParameterID { "sp_el", 1 }, "3D Height",
        NormalisableRange<float> (-40.f, 80.f, 0.1f), 0.f, AudioParameterFloatAttributes().withStringFromValueFunction (degText)));
    sp->addChild (std::make_unique<AudioParameterFloat> (ParameterID { "sp_dist", 1 }, "3D Distance",
        NormalisableRange<float> (0.f, 100.f, 0.1f), 20.f, AudioParameterFloatAttributes().withStringFromValueFunction (pctText)));
    sp->addChild (std::make_unique<AudioParameterFloat> (ParameterID { "sp_width", 1 }, "3D Width",
        NormalisableRange<float> (0.f, 200.f, 0.1f), 100.f, AudioParameterFloatAttributes().withStringFromValueFunction (pctText)));
    sp->addChild (std::make_unique<AudioParameterFloat> (ParameterID { "sp_orbit", 1 }, "3D Orbit Speed",
        NormalisableRange<float> (0.f, 2.f, 0.001f, 0.4f), 0.f,
        AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int)
            { return v < 0.001f ? String ("Off") : String (v, 2) + " Hz"; })));
    sp->addChild (std::make_unique<AudioParameterFloat> (ParameterID { "sp_mix", 1 }, "3D Mix",
        NormalisableRange<float> (0.f, 100.f, 0.1f), 100.f, AudioParameterFloatAttributes().withStringFromValueFunction (pctText)));
    layout.add (std::move (sp));

    return layout;
}

ThreeQProcessor::ThreeQProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    for (int i = 0; i < numBands; ++i)
    {
        auto& b = bands[(size_t) i];
        b.onP    = apvts.getRawParameterValue (paramID (i, "on"));
        b.typeP  = apvts.getRawParameterValue (paramID (i, "type"));
        b.freqP  = apvts.getRawParameterValue (paramID (i, "freq"));
        b.gainP  = apvts.getRawParameterValue (paramID (i, "gain"));
        b.qP     = apvts.getRawParameterValue (paramID (i, "q"));
        b.slopeP = apvts.getRawParameterValue (paramID (i, "slope"));
    }
    outputP = apvts.getRawParameterValue ("output");
    spOn    = apvts.getRawParameterValue ("sp_on");
    spAz    = apvts.getRawParameterValue ("sp_az");
    spEl    = apvts.getRawParameterValue ("sp_el");
    spDist  = apvts.getRawParameterValue ("sp_dist");
    spWidth = apvts.getRawParameterValue ("sp_width");
    spOrbit = apvts.getRawParameterValue ("sp_orbit");
    spMix   = apvts.getRawParameterValue ("sp_mix");

    // New instances start with your saved default look (colours, background, glass)
    apvts.state.appendChild (Look::loadUserDefault().toTree(), nullptr);
}

bool ThreeQProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return out == layouts.getMainInputChannelSet();
}

void ThreeQProcessor::prepareToPlay (double sampleRate, int)
{
    currentSampleRate = sampleRate > 0 ? sampleRate : 44100.0;

    for (auto& b : bands)
    {
        b.freq.reset (currentSampleRate, 0.04);
        b.gain.reset (currentSampleRate, 0.04);
        b.q.reset (currentSampleRate, 0.04);
        b.freq.setCurrentAndTargetValue (b.freqP->load());
        b.gain.setCurrentAndTargetValue (b.gainP->load());
        b.q.setCurrentAndTargetValue (b.qP->load());
        b.resetState();
        b.needsUpdate = true;
    }

    outputGain.reset (currentSampleRate, 0.04);
    outputGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (outputP->load()));
    analyzerFifo.reset();
    spatializer.prepare (currentSampleRate);
}

void ThreeQProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int totalIn = getTotalNumInputChannels();
    const int totalOut = getTotalNumOutputChannels();
    const int numSamples = buffer.getNumSamples();
    for (int ch = totalIn; ch < totalOut; ++ch)
        buffer.clear (ch, 0, numSamples);

    const int numCh = juce::jmin (2, totalIn, buffer.getNumChannels());

    // Read parameters once per block
    for (auto& b : bands)
    {
        const bool on = b.onP->load() > 0.5f;
        const int type = (int) b.typeP->load();
        const int slope = (int) b.slopeP->load();

        b.freq.setTargetValue (b.freqP->load());
        b.gain.setTargetValue (b.gainP->load());
        b.q.setTargetValue (b.qP->load());

        if (on && ! b.on)
        {
            // Band switched on: start clean, no ramp from stale values
            b.resetState();
            b.freq.setCurrentAndTargetValue (b.freqP->load());
            b.gain.setCurrentAndTargetValue (b.gainP->load());
            b.q.setCurrentAndTargetValue (b.qP->load());
            b.needsUpdate = true;
        }
        if (type != b.type || slope != b.slope)
        {
            b.type = type;
            b.slope = slope;
            b.needsUpdate = true;
        }
        b.on = on;
    }

    // Filter in short sub-blocks so moving controls stay smooth (no zipper noise)
    for (int pos = 0; pos < numSamples; pos += kSubBlock)
    {
        const int n = juce::jmin (kSubBlock, numSamples - pos);

        for (auto& b : bands)
        {
            if (! b.on)
                continue;

            if (b.needsUpdate || b.freq.isSmoothing() || b.gain.isSmoothing() || b.q.isSmoothing())
            {
                b.freq.skip (n);
                b.gain.skip (n);
                b.q.skip (n);

                const int stages = eq::computeBandCoeffs ((eq::FilterType) b.type,
                                                          b.freq.getCurrentValue(), b.gain.getCurrentValue(),
                                                          b.q.getCurrentValue(), b.slope,
                                                          currentSampleRate, b.coeffs.data());
                if (stages != b.numStages)
                    b.resetState();
                b.numStages = stages;
                b.needsUpdate = false;
            }

            for (int ch = 0; ch < numCh; ++ch)
            {
                float* d = buffer.getWritePointer (ch, pos);
                for (int s = 0; s < b.numStages; ++s)
                {
                    auto& st = b.state[ch][s];
                    const auto& c = b.coeffs[(size_t) s];
                    for (int i = 0; i < n; ++i)
                        d[i] = st.process (d[i], c);
                }
            }
        }
    }

    // 3D headphone audio (needs a stereo track)
    if (numCh == 2)
    {
        space::Params sp;
        sp.on = spOn->load() > 0.5f;
        sp.azimuthDeg = spAz->load();
        sp.elevationDeg = spEl->load();
        sp.distance = spDist->load() / 100.0f;
        sp.width = spWidth->load() / 100.0f;
        sp.orbitHz = spOrbit->load();
        sp.mix = spMix->load() / 100.0f;
        spatializer.process (buffer.getWritePointer (0), buffer.getWritePointer (1), numSamples, sp);
        effectiveAzimuth.store (spatializer.getEffectiveAzimuth());
    }

    // Output gain
    outputGain.setTargetValue (juce::Decibels::decibelsToGain (outputP->load()));
    if (outputGain.isSmoothing())
    {
        for (int i = 0; i < numSamples; ++i)
        {
            const float g = outputGain.getNextValue();
            for (int ch = 0; ch < numCh; ++ch)
                buffer.getWritePointer (ch)[i] *= g;
        }
    }
    else if (std::abs (outputGain.getTargetValue() - 1.0f) > 1.0e-6f)
    {
        for (int ch = 0; ch < numCh; ++ch)
            buffer.applyGain (ch, 0, numSamples, outputGain.getTargetValue());
    }

    // Feed the analyzer (mono sum)
    if (numCh > 0)
    {
        float tmp[512];
        for (int start = 0; start < numSamples; start += 512)
        {
            const int n = juce::jmin (512, numSamples - start);
            const float* l = buffer.getReadPointer (0, start);
            const float* r = buffer.getReadPointer (numCh > 1 ? 1 : 0, start);
            for (int i = 0; i < n; ++i)
                tmp[i] = 0.5f * (l[i] + r[i]);
            pushAnalyzerSamples (tmp, n);
        }
    }
}

void ThreeQProcessor::pushAnalyzerSamples (const float* src, int num)
{
    int s1, n1, s2, n2;
    analyzerFifo.prepareToWrite (num, s1, n1, s2, n2);
    if (n1 > 0) std::copy (src, src + n1, analyzerBuffer.begin() + s1);
    if (n2 > 0) std::copy (src + n1, src + n1 + n2, analyzerBuffer.begin() + s2);
    analyzerFifo.finishedWrite (n1 + n2);
}

int ThreeQProcessor::pullAnalyzerSamples (float* dest, int maxNum)
{
    int s1, n1, s2, n2;
    analyzerFifo.prepareToRead (maxNum, s1, n1, s2, n2);
    if (n1 > 0) std::copy (analyzerBuffer.begin() + s1, analyzerBuffer.begin() + s1 + n1, dest);
    if (n2 > 0) std::copy (analyzerBuffer.begin() + s2, analyzerBuffer.begin() + s2 + n2, dest + n1);
    analyzerFifo.finishedRead (n1 + n2);
    return n1 + n2;
}

void ThreeQProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void ThreeQProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        if (xml->hasTagName (apvts.state.getType()))
        {
            apvts.replaceState (juce::ValueTree::fromXml (*xml));

            // Older projects without a saved look get your default look
            if (! apvts.state.getChildWithName ("LOOK").isValid())
                apvts.state.appendChild (Look::loadUserDefault().toTree(), nullptr);

            ++lookVersion;
        }
    }
}

Look ThreeQProcessor::getLook() const
{
    return Look::fromTree (apvts.state.getChildWithName ("LOOK"), Look::defaults());
}

void ThreeQProcessor::setLook (const Look& look)
{
    auto t = apvts.state.getOrCreateChildWithName ("LOOK", nullptr);
    t.copyPropertiesFrom (look.toTree(), nullptr);
}

juce::AudioProcessorEditor* ThreeQProcessor::createEditor()
{
    return new ThreeQEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ThreeQProcessor();
}
