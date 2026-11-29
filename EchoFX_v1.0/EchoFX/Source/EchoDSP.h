#pragma once
#include <juce_core/juce_core.h>
#include <cmath>
#include <vector>

// Bausteine für das Delay. Alle sind allokationsfrei im Audio-Thread.
namespace echo
{

//==============================================================================
// Delay-Leitung mit kubischer Hermite-Interpolation (für gebrochene Verzögerungen)
struct DelayLine
{
    std::vector<float> buf;
    int size = 4, w = 0;

    void prepare (int numSamples)
    {
        size = juce::jmax (8, numSamples);
        buf.assign ((size_t) size, 0.0f);
        w = 0;
    }
    void clear() { std::fill (buf.begin(), buf.end(), 0.0f); }

    void push (float x) noexcept
    {
        buf[(size_t) w] = x;
        if (++w >= size) w = 0;
    }

    // delay = Abstand in Samples zum Eingang (>= 3). delay = d liefert x[n - d].
    float read (double delay) const noexcept
    {
        const double pos = (double) w - delay;
        const double fl = std::floor (pos);
        const float f = (float) (pos - fl);
        auto i1 = (long long) fl % size;
        if (i1 < 0) i1 += size;
        const int b = (int) i1;
        const int a = b == 0 ? size - 1 : b - 1;
        const int c = b + 1 == size ? 0 : b + 1;
        const int d = c + 1 == size ? 0 : c + 1;
        const float y0 = buf[(size_t) a], y1 = buf[(size_t) b], y2 = buf[(size_t) c], y3 = buf[(size_t) d];
        const float c1 = 0.5f * (y2 - y0);
        const float c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
        const float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
        return ((c3 * f + c2) * f + c1) * f + y1;
    }
};

//==============================================================================
// TPT-State-Variable-Filter (12 dB/Okt.), liefert LP und HP
struct Svf
{
    float a1 = 0.0f, a2 = 0.0f, a3 = 0.0f, k = 1.41421356f, ic1 = 0.0f, ic2 = 0.0f;

    void setCutoff (float fc, float sr) noexcept
    {
        const float g = std::tan (juce::MathConstants<float>::pi * juce::jlimit (5.0f, sr * 0.49f, fc) / sr);
        a1 = 1.0f / (1.0f + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
    }
    void reset() noexcept { ic1 = ic2 = 0.0f; }

    void process (float v0, float& lp, float& hp) noexcept
    {
        const float v3 = v0 - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0f * v1 - ic1;
        ic2 = 2.0f * v2 - ic2;
        lp = v2;
        hp = v0 - k * v1 - v2;
    }
};

//==============================================================================
struct OnePoleLP
{
    float a = 0.0f, z = 0.0f;
    void setCutoff (float fc, float sr) noexcept { a = std::exp (-juce::MathConstants<float>::twoPi * fc / sr); }
    float process (float x) noexcept { z = x + a * (z - x); return z; }
    void reset() noexcept { z = 0.0f; }
};

struct OnePoleHP
{
    OnePoleLP lp;
    void setCutoff (float fc, float sr) noexcept { lp.setCutoff (fc, sr); }
    float process (float x) noexcept { return x - lp.process (x); }
    void reset() noexcept { lp.reset(); }
};

struct DcBlocker
{
    float x1 = 0.0f, y1 = 0.0f, r = 0.9995f;
    void prepare (float sr) noexcept { r = std::exp (-juce::MathConstants<float>::twoPi * 4.0f / sr); }
    float process (float x) noexcept
    {
        const float y = x - x1 + r * y1;
        x1 = x;
        y1 = y;
        return y;
    }
    void reset() noexcept { x1 = y1 = 0.0f; }
};

//==============================================================================
// Schroeder-Allpass für Diffusion (verschmiert Echos zu einer Hallfahne)
struct Allpass
{
    std::vector<float> buf;
    int pos = 0;

    void prepare (int len) { buf.assign ((size_t) juce::jmax (1, len), 0.0f); pos = 0; }
    void clear() { std::fill (buf.begin(), buf.end(), 0.0f); }

    float process (float x, float g) noexcept
    {
        const float d = buf[(size_t) pos];
        const float y = d - g * x;
        buf[(size_t) pos] = x + g * y;
        if (++pos >= (int) buf.size()) pos = 0;
        return y;
    }
};

//==============================================================================
// Sättigung mit Kleinsignal-Verstärkung 1 (Feedback-Schleife bleibt stabil)
inline float saturate (float x, float threshold, float bias) noexcept
{
    return threshold * (std::tanh ((x + bias) / threshold) - std::tanh (bias / threshold));
}

// Weicher Begrenzer: linear bis 1.0, darüber sanft bis max. 2.0 (+6 dBFS)
inline float softLimit (float x) noexcept
{
    const float ax = std::abs (x);
    if (ax <= 1.0f) return x;
    return std::copysign (1.0f + std::tanh (ax - 1.0f), x);
}

} // namespace echo
