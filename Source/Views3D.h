#pragma once

#include "PluginProcessor.h"
#include "Look.h"
#include "Camera3D.h"

class EQDisplay;

//==============================================================================
// 3D / "4D" EQ: the curve stands in 3D space while the spectrum flows back
// through time behind it. Drag to spin, scroll to zoom, drag the dots to EQ.
class EQ3DView : public juce::Component
{
public:
    EQ3DView (ThreeQProcessor&, const Look&, EQDisplay& shared);

    void tick (double nowMs);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    static constexpr int kPts = 120, kRows = 46;
    static constexpr float kX = 1.35f, zFront = -0.85f, zBack = 1.3f, floorY = -0.62f;

    float xOfFreq (float f) const;
    float freqOfX (float x) const;
    static float yOfGain (float db) { return db / 24.0f * 0.5f; }
    static float gainOfY (float y)  { return y / 0.5f * 24.0f; }
    static float yOfDb (float db)   { return floorY + (juce::jlimit (-90.0f, 6.0f, db) + 90.0f) / 96.0f * 1.05f; }
    int hitNode (juce::Point<float>) const;
    void interacted();

    ThreeQProcessor& proc;
    const Look& look;
    EQDisplay& display;
    Camera3D cam;

    float baseYaw = -0.32f, basePitch = 0.34f, zoom = 1.0f;
    bool floating = true;
    double lastInteractMs = -10000.0, lastRowMs = 0.0, nowMs = 0.0;

    std::vector<std::vector<float>> rows;
    int newest = 0;

    int dragNode = -1, hovered = -1;
    bool rotating = false;
    juce::Point<float> lastMouse;

    juce::TextButton resetButton { "Reset view" }, floatButton { "Float" };
};

//==============================================================================
// 3D headphone audio: drag the glowing sound around your head.
class SpaceView : public juce::Component
{
public:
    SpaceView (ThreeQProcessor&, const Look&);

    void tick (double nowMs);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    static constexpr float floorY = -0.45f, headR = 0.22f;
    Vec3 soundPosition() const;
    float radiusFor (float dist01) const { return 0.6f + dist01 * 1.0f; }

    ThreeQProcessor& proc;
    const Look& look;
    Camera3D cam;
    float yaw = 0.35f, pitch = 0.62f, zoom = 1.0f;
    double nowMs = 0.0;

    bool dragOrb = false, rotating = false;
    juce::Point<float> lastMouse;
    juce::TextButton resetButton { "Reset view" };
};
