#pragma once
// 3Q headphone 3D audio ("binaural-style" panner).
// Each input channel becomes a virtual sound source placed around the listener's head.
// Cues: interaural time delay, level difference, head shadow on the far ear,
// darker sound from behind, brighter from above, and distance (level + air absorption).
// Orbit spins the sources around the head ("8D audio").

#include <algorithm>
#include <array>
#include <cmath>

namespace space
{
constexpr float kPi = 3.14159265358979f;

struct OnePole
{
    float z = 0.0f, a = 0.0f;
    void setCutoff (float fc, float sr) { a = (fc >= 18000.0f) ? 0.0f : std::exp (-2.0f * kPi * fc / sr); }
    inline float process (float x) noexcept { z = (1.0f - a) * x + a * z; return z; }
    void reset() { z = 0.0f; }
};

class DelayLine
{
public:
    void reset() { buf.fill (0.0f); w = 0; }
    inline void push (float x) noexcept { buf[(size_t) w] = x; w = (w + 1) & (kSize - 1); }

    // d = samples back from the newest sample (fractional)
    inline float read (float d) const noexcept
    {
        float pos = (float) (w - 1) - d;
        while (pos < 0.0f) pos += (float) kSize;
        const int i0 = (int) pos;
        const float fr = pos - (float) i0;
        return buf[(size_t) (i0 & (kSize - 1))] * (1.0f - fr) + buf[(size_t) ((i0 + 1) & (kSize - 1))] * fr;
    }

private:
    static constexpr int kSize = 256;
    std::array<float, kSize> buf {};
    int w = 0;
};

struct Params
{
    bool on = false;
    float azimuthDeg = 0.0f;   // 0 = front, +90 = right, 180 = behind
    float elevationDeg = 0.0f; // + = above
    float distance = 0.2f;     // 0..1
    float width = 1.0f;        // 0..2 (spread of the stereo image)
    float orbitHz = 0.0f;      // 0 = static
    float mix = 1.0f;          // 0..1
};

class Spatializer
{
public:
    void prepare (double sampleRate)
    {
        sr = (float) sampleRate;
        reset();
    }

    void reset()
    {
        for (auto& s : sources)
        {
            s.line.reset();
            for (auto& e : s.ear) { e.shadow.reset(); e.back.reset(); e.elev.reset(); e.delay = 0.0f; e.gain = 1.0f; }
        }
        for (auto& a : air) a.reset();
        mixCur = 0.0f;
    }

    float getEffectiveAzimuth() const { return effectiveAz; }

    void process (float* left, float* right, int numSamples, const Params& p)
    {
        const float target = p.on ? std::clamp (p.mix, 0.0f, 1.0f) : 0.0f;
        const float baseAz = p.azimuthDeg * kPi / 180.0f;

        if (mixCur < 1.0e-4f && target < 1.0e-4f)
        {
            mixCur = 0.0f;
            effectiveAz = wrapDeg (p.azimuthDeg + orbitPhase * 180.0f / kPi);
            return;
        }

        const float el = std::clamp (p.elevationDeg, -60.0f, 90.0f) * kPi / 180.0f;
        const float cosEl = std::cos (el);
        const float spread = (30.0f * kPi / 180.0f) * std::clamp (p.width, 0.0f, 2.0f);
        const float dist = std::clamp (p.distance, 0.0f, 1.0f);
        const float distGain = 1.0f / (1.0f + 1.6f * dist);
        const float hfGain = 1.0f + 0.5f * std::sin (el);
        const float maxItd = 0.00066f * sr;

        for (auto& a : air)
            a.setCutoff (20000.0f * std::pow (0.3f, dist), sr);

        for (int pos = 0; pos < numSamples; pos += kBlock)
        {
            const int n = std::min (kBlock, numSamples - pos);

            orbitPhase += 2.0f * kPi * p.orbitHz * (float) n / sr;
            if (orbitPhase > kPi)  orbitPhase -= 2.0f * kPi;
            if (orbitPhase < -kPi) orbitPhase += 2.0f * kPi;
            const float az = baseAz + orbitPhase;
            effectiveAz = wrapDeg (az * 180.0f / kPi);

            // Target cues for each virtual source and ear
            float dStart[2][2], dEnd[2][2], gStart[2][2], gEnd[2][2];
            for (int s = 0; s < 2; ++s)
            {
                const float a = az + (s == 0 ? -spread : spread);
                const float lateral = std::sin (a) * cosEl;          // -1 left .. +1 right
                const float behind = std::max (0.0f, -std::cos (a)) * cosEl;

                for (int e = 0; e < 2; ++e)
                {
                    auto& ear = sources[(size_t) s].ear[(size_t) e];
                    const float side = (e == 0) ? -1.0f : 1.0f;
                    const float far = std::max (0.0f, -lateral * side);
                    const float near = std::max (0.0f, lateral * side);

                    dStart[s][e] = ear.delay;
                    gStart[s][e] = ear.gain;
                    dEnd[s][e] = far * maxItd;
                    gEnd[s][e] = 1.0f - 0.5f * far + 0.2f * near;
                    ear.delay = dEnd[s][e];
                    ear.gain = gEnd[s][e];

                    ear.shadow.setCutoff (20000.0f * std::pow (0.08f, far), sr);
                    ear.back.setCutoff (20000.0f * std::pow (0.25f, behind), sr);
                    ear.elev.setCutoff (6000.0f, sr);
                }
            }

            const float mixStart = mixCur;
            mixCur += (target - mixCur) * (1.0f - std::exp (-(float) n / (0.03f * sr)));
            const float mixEnd = mixCur;

            for (int i = 0; i < n; ++i)
            {
                const float t = (float) (i + 1) / (float) n;
                const float inL = left[pos + i];
                const float inR = right[pos + i];
                float out[2] = { 0.0f, 0.0f };

                for (int s = 0; s < 2; ++s)
                {
                    auto& src = sources[(size_t) s];
                    src.line.push (s == 0 ? inL : inR);

                    for (int e = 0; e < 2; ++e)
                    {
                        auto& ear = src.ear[(size_t) e];
                        float v = src.line.read (dStart[s][e] + (dEnd[s][e] - dStart[s][e]) * t);
                        v = ear.shadow.process (v);
                        v = ear.back.process (v);
                        const float lp = ear.elev.process (v);
                        v = v + (hfGain - 1.0f) * (v - lp);
                        out[e] += v * (gStart[s][e] + (gEnd[s][e] - gStart[s][e]) * t);
                    }
                }

                const float wetL = air[0].process (out[0]) * distGain * 0.62f;
                const float wetR = air[1].process (out[1]) * distGain * 0.62f;
                const float m = mixStart + (mixEnd - mixStart) * t;
                left[pos + i]  = inL + (wetL - inL) * m;
                right[pos + i] = inR + (wetR - inR) * m;
            }
        }
    }

private:
    static float wrapDeg (float d)
    {
        d = std::fmod (d + 180.0f, 360.0f);
        if (d < 0.0f) d += 360.0f;
        return d - 180.0f;
    }

    struct Ear { OnePole shadow, back, elev; float delay = 0.0f, gain = 1.0f; };
    struct Source { DelayLine line; std::array<Ear, 2> ear; };

    static constexpr int kBlock = 32;
    std::array<Source, 2> sources;
    std::array<OnePole, 2> air;
    float sr = 44100.0f, orbitPhase = 0.0f, mixCur = 0.0f, effectiveAz = 0.0f;
};
} // namespace space
