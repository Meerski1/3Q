#pragma once
// Filter maths for ClearEQ (RBJ "Audio EQ Cookbook" biquads).
// No JUCE dependency, so the GUI and the audio thread share exactly the same curves.

#include <algorithm>
#include <cmath>
#include <complex>

namespace eq
{
constexpr double kPi = 3.14159265358979323846;
constexpr int kMaxStages = 4; // 4 x 12 dB/oct = 48 dB/oct

enum class FilterType : int { Bell = 0, LowShelf, HighShelf, LowCut, HighCut, Notch, BandPass };

inline bool typeUsesGain (FilterType t)
{
    return t == FilterType::Bell || t == FilterType::LowShelf || t == FilterType::HighShelf;
}

struct Coeffs
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;

    double magnitudeAt (double freq, double sampleRate) const
    {
        const double w = 2.0 * kPi * freq / sampleRate;
        const std::complex<double> z1 = std::polar (1.0, -w);
        const std::complex<double> z2 = z1 * z1;
        const auto num = b0 + b1 * z1 + b2 * z2;
        const auto den = 1.0 + a1 * z1 + a2 * z2;
        return std::abs (num / den);
    }
};

// Transposed Direct Form II, double precision state (quiet and stable at low frequencies)
struct State
{
    double z1 = 0, z2 = 0;
    void reset() noexcept { z1 = z2 = 0; }

    inline float process (float in, const Coeffs& c) noexcept
    {
        const double x = in;
        const double y = c.b0 * x + z1;
        z1 = c.b1 * x - c.a1 * y + z2;
        z2 = c.b2 * x - c.a2 * y;
        return (float) y;
    }
};

inline Coeffs normalise (double b0, double b1, double b2, double a0, double a1, double a2)
{
    Coeffs c;
    c.b0 = b0 / a0; c.b1 = b1 / a0; c.b2 = b2 / a0;
    c.a1 = a1 / a0; c.a2 = a2 / a0;
    return c;
}

struct Pre { double cw, sw, alpha; };
inline Pre pre (double f, double q, double sr)
{
    const double w = 2.0 * kPi * f / sr;
    return { std::cos (w), std::sin (w), std::sin (w) / (2.0 * q) };
}

inline Coeffs makeBell (double f, double q, double gainDb, double sr)
{
    const double A = std::pow (10.0, gainDb / 40.0);
    const auto p = pre (f, q, sr);
    return normalise (1 + p.alpha * A, -2 * p.cw, 1 - p.alpha * A,
                      1 + p.alpha / A, -2 * p.cw, 1 - p.alpha / A);
}

inline Coeffs makeLowShelf (double f, double q, double gainDb, double sr)
{
    const double A = std::pow (10.0, gainDb / 40.0), sA = std::sqrt (A);
    const auto p = pre (f, q, sr);
    return normalise (A * ((A + 1) - (A - 1) * p.cw + 2 * sA * p.alpha),
                      2 * A * ((A - 1) - (A + 1) * p.cw),
                      A * ((A + 1) - (A - 1) * p.cw - 2 * sA * p.alpha),
                      (A + 1) + (A - 1) * p.cw + 2 * sA * p.alpha,
                      -2 * ((A - 1) + (A + 1) * p.cw),
                      (A + 1) + (A - 1) * p.cw - 2 * sA * p.alpha);
}

inline Coeffs makeHighShelf (double f, double q, double gainDb, double sr)
{
    const double A = std::pow (10.0, gainDb / 40.0), sA = std::sqrt (A);
    const auto p = pre (f, q, sr);
    return normalise (A * ((A + 1) + (A - 1) * p.cw + 2 * sA * p.alpha),
                      -2 * A * ((A - 1) + (A + 1) * p.cw),
                      A * ((A + 1) + (A - 1) * p.cw - 2 * sA * p.alpha),
                      (A + 1) - (A - 1) * p.cw + 2 * sA * p.alpha,
                      2 * ((A - 1) - (A + 1) * p.cw),
                      (A + 1) - (A - 1) * p.cw - 2 * sA * p.alpha);
}

inline Coeffs makeHighPass (double f, double q, double sr)
{
    const auto p = pre (f, q, sr);
    return normalise ((1 + p.cw) / 2, -(1 + p.cw), (1 + p.cw) / 2,
                      1 + p.alpha, -2 * p.cw, 1 - p.alpha);
}

inline Coeffs makeLowPass (double f, double q, double sr)
{
    const auto p = pre (f, q, sr);
    return normalise ((1 - p.cw) / 2, 1 - p.cw, (1 - p.cw) / 2,
                      1 + p.alpha, -2 * p.cw, 1 - p.alpha);
}

inline Coeffs makeNotch (double f, double q, double sr)
{
    const auto p = pre (f, q, sr);
    return normalise (1, -2 * p.cw, 1, 1 + p.alpha, -2 * p.cw, 1 - p.alpha);
}

inline Coeffs makeBandPass (double f, double q, double sr)
{
    const auto p = pre (f, q, sr);
    return normalise (p.alpha, 0, -p.alpha, 1 + p.alpha, -2 * p.cw, 1 - p.alpha);
}

// slopeIndex: 0 = 12 dB/oct, 1 = 24 dB/oct, 2 = 48 dB/oct (cuts only)
// Fills `out` and returns the number of cascaded stages used.
inline int computeBandCoeffs (FilterType type, double freq, double gainDb, double q,
                              int slopeIndex, double sr, Coeffs* out)
{
    if (sr <= 0) sr = 44100.0;
    freq = std::clamp (freq, 10.0, sr * 0.49);
    q = std::max (q, 0.025);

    switch (type)
    {
        case FilterType::Bell:      out[0] = makeBell (freq, q, gainDb, sr);      return 1;
        case FilterType::LowShelf:  out[0] = makeLowShelf (freq, q, gainDb, sr);  return 1;
        case FilterType::HighShelf: out[0] = makeHighShelf (freq, q, gainDb, sr); return 1;
        case FilterType::Notch:     out[0] = makeNotch (freq, q, sr);             return 1;
        case FilterType::BandPass:  out[0] = makeBandPass (freq, q, sr);          return 1;

        case FilterType::LowCut:
        case FilterType::HighCut:
        {
            const bool lowCut = (type == FilterType::LowCut);
            if (slopeIndex <= 0)
            {
                out[0] = lowCut ? makeHighPass (freq, q, sr) : makeLowPass (freq, q, sr);
                return 1;
            }

            // Butterworth stage Qs; the Q knob scales the resonance of the last stage
            static const double q4[] = { 0.54119610, 1.30656296 };
            static const double q8[] = { 0.50979558, 0.60134489, 0.89997622, 2.56291545 };
            const double* qs = (slopeIndex == 1) ? q4 : q8;
            const int n = (slopeIndex == 1) ? 2 : 4;
            const double resonance = q / 0.70710678;

            for (int i = 0; i < n; ++i)
            {
                const double stageQ = qs[i] * (i == n - 1 ? resonance : 1.0);
                out[i] = lowCut ? makeHighPass (freq, stageQ, sr) : makeLowPass (freq, stageQ, sr);
            }
            return n;
        }
    }
    out[0] = Coeffs();
    return 1;
}
} // namespace eq
