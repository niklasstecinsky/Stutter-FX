#pragma once
#include <juce_core/juce_core.h>
#include <array>
#include <cmath>
#include <complex>

// Passiver Röhren-Programm-EQ (im Stil klassischer Passiv-EQs der 1950er):
//  - Programm-Sektion: Bass-Anhebung (LC, steil, resonant) + Bass-Absenkung (RC, flach) -> der berühmte "Trick",
//    Höhen-Glocke mit Bandbreite, Höhen-Absenkung (RC)
//  - Mitten-Sektion: Low Peak, Dip, High Peak
//  - Röhren-/Übertrager-Stufe
// Alle Filter laufen mit 2x Oversampling -> kein "Zusammendrücken" der Kurven nahe Nyquist.
namespace pfx
{
constexpr double pi = 3.14159265358979323846;

inline const std::array<float, 4>&  lowFreqs()     { static const std::array<float, 4>  v { 20, 30, 60, 100 }; return v; }
inline const std::array<float, 7>&  highFreqs()    { static const std::array<float, 7>  v { 3000, 4000, 5000, 8000, 10000, 12000, 16000 }; return v; }
inline const std::array<float, 3>&  attenFreqs()   { static const std::array<float, 3>  v { 5000, 10000, 20000 }; return v; }
inline const std::array<float, 5>&  midLowFreqs()  { static const std::array<float, 5>  v { 200, 300, 500, 700, 1000 }; return v; }
inline const std::array<float, 11>& dipFreqs()     { static const std::array<float, 11> v { 200, 300, 500, 700, 1000, 1500, 2000, 3000, 4000, 5000, 7000 }; return v; }
inline const std::array<float, 5>&  midHighFreqs() { static const std::array<float, 5>  v { 1500, 2000, 3000, 4000, 5000 }; return v; }

// Abstimmung (aus der Kurven-Analyse): steile, leicht resonante LC-Anhebung; flache RC-Absenkung knapp darunter
constexpr double lowBoostMaxDb = 11.75, lowBoostQ = 1.25;  // Spitze bei voller Anhebung +13,5 dB (LC-Resonanz)
constexpr double lowAttenMaxDb = 17.5, lowAttenCentre = 0.65;
constexpr double highBoostMaxDb = 18.0, highAttenMaxDb = 16.0;
constexpr double midMaxDb = 10.0, midLowQ = 0.8, dipQ = 1.0, midHighQ = 0.9;

inline double bandwidthToQ (double bw) { return 2.5 * std::pow (0.35 / 2.5, juce::jlimit (0.0, 10.0, bw) / 10.0); }   // scharf .. breit

struct Settings
{
    bool eqpOn = true, meqOn = true, analog = true;
    int lowFreq = 2;  float lowBoost = 0.0f, lowAtten = 0.0f;
    int highFreq = 4; float highBoost = 0.0f, bandwidth = 5.0f;
    int attenSel = 1; float highAtten = 0.0f;
    int midLowFreq = 1;  float midLowBoost = 0.0f;
    int dipFreq = 4;     float dip = 0.0f;
    int midHighFreq = 2; float midHighBoost = 0.0f;
    float drive = 0.3f, outputDb = 0.0f;
    int mode = 0;   // 0 Stereo, 1 nur Mitte, 2 nur Seite

    // stufenlose Frequenzen (für Automation/Sweeps) statt der klassischen Rasterstufen
    bool freeFreq = false;
    float lowHz = 60, highHz = 10000, attenHz = 10000, midLowHz = 300, dipHz = 1000, midHighHz = 3000;
    // Filter (12 dB/Okt.), Ein-/Ausgang
    float hpf = 10.0f, lpf = 22000.0f;   // 10 Hz / 22 kHz = aus
    float inputDb = 0.0f, mix = 1.0f;
    bool autoGain = false, delta = false;
};

// Kontinuierliche Kurvenwerte (werden geglättet, damit Automation nicht knackt)
struct Curve
{
    double lbF = 60, lbDb = 0, laF = 60, laDb = 0, hbF = 10000, hbDb = 0, hbQ = 1, haF = 10000, haDb = 0;
    double mlF = 300, mlDb = 0, dpF = 1000, dpDb = 0, mhF = 3000, mhDb = 0;
    double hpF = 10, lpF = 22000;

    static Curve fromSettings (const Settings& s)
    {
        auto idx = [] (int i, size_t n) { return (size_t) juce::jlimit (0, (int) n - 1, i); };
        Curve c;
        c.lbF = c.laF = lowFreqs()[idx (s.lowFreq, 4)];
        c.hbF = highFreqs()[idx (s.highFreq, 7)];
        c.hbQ = bandwidthToQ (s.bandwidth);
        c.haF = attenFreqs()[idx (s.attenSel, 3)];
        c.mlF = midLowFreqs()[idx (s.midLowFreq, 5)];
        c.dpF = dipFreqs()[idx (s.dipFreq, 11)];
        c.mhF = midHighFreqs()[idx (s.midHighFreq, 5)];
        if (s.freeFreq)
        {
            c.lbF = c.laF = s.lowHz;
            c.hbF = s.highHz;
            c.haF = s.attenHz;
            c.mlF = s.midLowHz;
            c.dpF = s.dipHz;
            c.mhF = s.midHighHz;
        }
        c.hpF = s.hpf;
        c.lpF = s.lpf;
        if (s.eqpOn)
        {
            c.lbDb = lowBoostMaxDb * s.lowBoost / 10.0;
            c.laDb = lowAttenMaxDb * s.lowAtten / 10.0;
            c.hbDb = highBoostMaxDb * s.highBoost / 10.0;
            c.haDb = highAttenMaxDb * s.highAtten / 10.0;
        }
        if (s.meqOn)
        {
            c.mlDb = midMaxDb * s.midLowBoost / 10.0;
            c.dpDb = midMaxDb * s.dip / 10.0;
            c.mhDb = midMaxDb * s.midHighBoost / 10.0;
        }
        return c;
    }

    // exponentielle Annäherung: Frequenzen/Q logarithmisch, Pegel linear in dB
    Curve approach (const Curve& t, double a) const
    {
        auto lin = [a] (double x, double y) { return std::abs (y - x) < 1e-4 ? y : x + (y - x) * a; };
        auto lg = [a] (double x, double y) { return std::abs (y - x) < 1e-4 * y ? y : std::exp (std::log (x) + (std::log (y) - std::log (x)) * a); };
        Curve r;
        r.lbF = lg (lbF, t.lbF); r.lbDb = lin (lbDb, t.lbDb); r.laF = lg (laF, t.laF); r.laDb = lin (laDb, t.laDb);
        r.hbF = lg (hbF, t.hbF); r.hbDb = lin (hbDb, t.hbDb); r.hbQ = lg (hbQ, t.hbQ);
        r.haF = lg (haF, t.haF); r.haDb = lin (haDb, t.haDb);
        r.mlF = lg (mlF, t.mlF); r.mlDb = lin (mlDb, t.mlDb); r.dpF = lg (dpF, t.dpF); r.dpDb = lin (dpDb, t.dpDb);
        r.mhF = lg (mhF, t.mhF); r.mhDb = lin (mhDb, t.mhDb);
        r.hpF = lg (hpF, t.hpF); r.lpF = lg (lpF, t.lpF);
        return r;
    }
    bool operator== (const Curve& o) const { return std::memcmp (this, &o, sizeof (Curve)) == 0; }
};

//==============================================================================
struct Coeffs
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;

    static Coeffs norm (double b0, double b1, double b2, double a0, double a1, double a2)
    { return { b0 / a0, b1 / a0, b2 / a0, a1 / a0, a2 / a0 }; }

    // 2. Ordnung (bilinear mit Vorverzerrung auf w0 = RBJ-Kochbuch)
    static Coeffs lowShelf (double fs, double f, double q, double db)
    {
        const double A = std::pow (10.0, db / 40.0), w = 2 * pi * f / fs, cw = std::cos (w), al = std::sin (w) / (2 * q), sA = 2 * std::sqrt (A) * al;
        return norm (A * ((A + 1) - (A - 1) * cw + sA), 2 * A * ((A - 1) - (A + 1) * cw), A * ((A + 1) - (A - 1) * cw - sA),
                     (A + 1) + (A - 1) * cw + sA, -2 * ((A - 1) + (A + 1) * cw), (A + 1) + (A - 1) * cw - sA);
    }
    // Glocke nach Vicanek, "Matched Second Order Digital Filters" (2016): Pole wie im Analogen (Impulsinvarianz),
    // Nullstellen so, dass der Betrag bei 0 Hz, Mittenfrequenz und Nyquist exakt der Analogkurve entspricht.
    // -> folgt der analogen Glocke auch nahe Nyquist (keine Stauchung wie bei der bilinearen Transformation).
    static Coeffs peak (double fs, double f, double q, double db)
    {
        if (std::abs (db) < 1.0e-6) return {};
        const double w0 = 2 * pi * f / fs, G = std::pow (10.0, db / 20.0);
        const double zeta = 1.0 / (2.0 * q * std::sqrt (G));           // Polgüte der Analog-Glocke = Q * sqrt(G)
        const double a1 = zeta <= 1.0 ? -2.0 * std::exp (-zeta * w0) * std::cos (std::sqrt (1.0 - zeta * zeta) * w0)
                                      : -2.0 * std::exp (-zeta * w0) * std::cosh (std::sqrt (zeta * zeta - 1.0) * w0);
        const double a2 = std::exp (-2.0 * zeta * w0);
        const double A0 = (1 + a1 + a2) * (1 + a1 + a2), A1 = (1 - a1 + a2) * (1 - a1 + a2), A2 = -4.0 * a2;
        const double phi1 = std::sin (w0 / 2) * std::sin (w0 / 2), phi0 = 1.0 - phi1, phi2 = 4.0 * phi0 * phi1;
        const double R1 = (A0 * phi0 + A1 * phi1 + A2 * phi2) * G * G;
        const double R2 = (-A0 + A1 + 4.0 * (phi0 - phi1) * A2) * G * G;
        const double B0 = A0;
        const double B2 = (R1 - R2 * phi1 - B0) / (4.0 * phi1 * phi1);
        const double B1 = R2 + B0 + 4.0 * (phi1 - phi0) * B2;
        const double sB0 = std::sqrt (B0), sB1 = std::sqrt (juce::jmax (0.0, B1));
        const double W = 0.5 * (sB0 + sB1);
        const double b0 = 0.5 * (W + std::sqrt (juce::jmax (0.0, W * W + B2)));
        const double b1 = 0.5 * (sB0 - sB1);
        const double b2 = -B2 / (4.0 * b0);
        return { b0, b1, b2, a1, a2 };
    }
    // 1. Ordnung: H(s) = (n1 s + n0) / (d1 s + d0), bilinear mit Vorverzerrung auf fc
    static Coeffs firstOrder (double fs, double fc, double n1, double n0, double d1, double d0)
    {
        const double wc = 2 * pi * fc;
        const double K = wc / std::tan (juce::jmin (wc / (2 * fs), 1.5));
        return norm (n0 + n1 * K, n0 - n1 * K, 0.0, d0 + d1 * K, d0 - d1 * K, 0.0);
    }

    std::complex<double> response (double fs, double f) const
    {
        const auto z1 = std::polar (1.0, -2 * pi * f / fs), z2 = z1 * z1;
        return (b0 + b1 * z1 + b2 * z2) / (1.0 + a1 * z1 + a2 * z2);
    }
};

constexpr int numStages = 9;

// Allgemeines "Matched"-Verfahren (Vicanek 2016): Nenner (Pole) vorgegeben, Zähler 2. Ordnung so gewählt,
// dass |H| bei 0 Hz, bei fm und bei Nyquist exakt den Sollwerten h0, hm, hN entspricht.
inline Coeffs matchedNumerator (double fs, double a1, double a2, double h0, double fm, double hm, double hN)
{
    const double A0 = (1 + a1 + a2) * (1 + a1 + a2), A1 = (1 - a1 + a2) * (1 - a1 + a2), A2 = -4.0 * a2;
    const double wm = 2 * pi * fm / fs;
    const double p1 = std::sin (wm / 2) * std::sin (wm / 2), p0 = 1.0 - p1, p2 = 4.0 * p0 * p1;
    const double B0 = h0 * h0 * A0, B1 = hN * hN * A1;
    const double B2 = (hm * hm * (A0 * p0 + A1 * p1 + A2 * p2) - B0 * p0 - B1 * p1) / p2;
    const double sB0 = std::sqrt (B0), sB1 = std::sqrt (juce::jmax (0.0, B1));
    const double W = 0.5 * (sB0 + sB1);
    const double b0 = 0.5 * (W + std::sqrt (juce::jmax (0.0, W * W + B2)));
    const double bb1 = 0.5 * (sB0 - sB1);
    return { b0, bb1, -B2 / (4.0 * b0), a1, a2 };
}

// Matched für das analoge Glied 1. Ordnung H(s) = (n1 s + n0) / (s + p): Pol per Impulsinvarianz,
// Betrag exakt bei 0 Hz, bei fm und bei Nyquist
inline Coeffs firstOrderMatched (double fs, double n1, double n0, double p, double fm)
{
    auto mag = [&] (double f) { const std::complex<double> s (0.0, 2 * pi * f); return std::abs ((n1 * s + n0) / (s + p)); };
    fm = juce::jmin (fm, 0.42 * fs);
    return matchedNumerator (fs, -std::exp (-p / fs), 0.0, n0 / p, fm, mag (fm), mag (0.5 * fs));
}

// Bass-Absenkung (RC): Gleichanteil g, Übergang geometrisch um 'centre'
inline Coeffs lowAttenStage (double fs, double f, double db)
{
    if (db < 1.0e-6) return {};
    const double g = std::pow (10.0, -db / 20.0), wc = 2 * pi * f * lowAttenCentre, sg = std::sqrt (g);
    return firstOrderMatched (fs, 1.0, wc * sg, wc / sg, f * lowAttenCentre);
}
// Höhen-Absenkung (RC): 1 bei tiefen Frequenzen, g ganz oben, Mitte bei f
inline Coeffs highAttenStage (double fs, double f, double db)
{
    if (db < 1.0e-6) return {};
    const double g = std::pow (10.0, -db / 20.0), wc = 2 * pi * f, sg = std::sqrt (g);
    return firstOrderMatched (fs, g, wc * sg, wc * sg, f);
}

// Hoch-/Tiefpass 12 dB/Okt. (Butterworth), matched: Pole wie analog, Betrag exakt bei 0 Hz, fc und Nyquist
constexpr double filterQ = 0.70710678;
inline bool hpOff (double f) { return f <= 10.5; }
inline bool lpOff (double f) { return f >= 21900.0; }

// Koeffizienten zwischen "neutral" (t = 0) und c (t = 1) überblenden - bleibt stabil (Pole skalieren nach innen)
inline Coeffs blendFromIdentity (const Coeffs& c, double t)
{
    Coeffs r;
    r.b0 = 1.0 + (c.b0 - 1.0) * t; r.b1 = c.b1 * t; r.b2 = c.b2 * t; r.a1 = c.a1 * t; r.a2 = c.a2 * t;
    return r;
}

inline Coeffs filterStage (double fs, double fc, bool highpass)
{
    if (highpass ? hpOff (fc) : lpOff (fc)) return {};
    // aus "Off" heraus weich einblenden (10,5-14 Hz bzw. 21,9-18 kHz): kein Phasensprung beim Automatisieren
    const double t = highpass ? juce::jlimit (0.0, 1.0, (fc - 10.5) / (14.0 - 10.5))
                              : juce::jlimit (0.0, 1.0, (21900.0 - fc) / (21900.0 - 18000.0));
    fc = juce::jmin (fc, 0.42 * fs);
    const double w = 2 * pi * fc, zeta = 1.0 / (2.0 * filterQ), w0 = w / fs;
    const double a1 = -2.0 * std::exp (-zeta * w0) * std::cos (std::sqrt (1.0 - zeta * zeta) * w0);
    const double a2 = std::exp (-2.0 * zeta * w0);
    Coeffs c;
    if (highpass)
    {
        // doppelte Nullstelle bei 0 Hz + impulsinvariante Pole, Betrag bei fc exakt -3 dB:
        // deckt sich im Hörbereich praktisch exakt mit dem analogen Butterworth (echte 12 dB/Okt. bis 0 Hz)
        const auto z = std::polar (1.0, -2 * pi * fc / fs);
        const double k = std::sqrt (0.5) / std::abs ((1.0 - z) * (1.0 - z) / (1.0 + a1 * z + a2 * z * z));
        c.b0 = k; c.b1 = -2.0 * k; c.b2 = k; c.a1 = a1; c.a2 = a2;
    }
    else
    {
        auto mag = [&] (double f)
        {
            const std::complex<double> s (0.0, 2 * pi * f);
            return std::abs (w * w / (s * s + s * w / filterQ + w * w));
        };
        c = matchedNumerator (fs, a1, a2, 1.0, fc, mag (fc), mag (0.5 * fs));
    }
    return t < 1.0 ? blendFromIdentity (c, t) : c;
}

inline std::array<Coeffs, numStages> design (const Curve& c, double fs)
{
    const double nyq = fs * 0.45;
    auto lim = [nyq] (double f) { return juce::jmin (f, nyq); };
    return { Coeffs::lowShelf (fs, c.lbF, lowBoostQ, c.lbDb),
             lowAttenStage (fs, c.laF, c.laDb),
             Coeffs::peak (fs, lim (c.hbF), c.hbQ, c.hbDb),
             highAttenStage (fs, lim (c.haF), c.haDb),
             Coeffs::peak (fs, c.mlF, midLowQ, c.mlDb),
             Coeffs::peak (fs, c.dpF, dipQ, -c.dpDb),
             Coeffs::peak (fs, c.mhF, midHighQ, c.mhDb),
             filterStage (fs, c.hpF, true),
             filterStage (fs, c.lpF, false) };
}

// Analoge Sollkurve (s-Ebene) - Referenz für Tests und Anzeige
inline double analogMagnitudeDb (const Curve& c, double f)
{
    const std::complex<double> s (0.0, 2 * pi * f);
    auto shelf2 = [&] (double fc, double q, double db)
    {
        const double A = std::pow (10.0, db / 40.0), w = 2 * pi * fc;
        return A * (s * s + std::sqrt (A) * w / q * s + A * w * w) / (A * s * s + std::sqrt (A) * w / q * s + w * w);
    };
    auto bell = [&] (double fc, double q, double db)
    {
        const double A = std::pow (10.0, db / 40.0), w = 2 * pi * fc;
        return (s * s + s * w * A / q + w * w) / (s * s + s * w / (A * q) + w * w);
    };
    const double gl = std::pow (10.0, -c.laDb / 20.0), wl = 2 * pi * c.laF * lowAttenCentre;
    const double gh = std::pow (10.0, -c.haDb / 20.0), wh = 2 * pi * c.haF;
    const auto H = shelf2 (c.lbF, lowBoostQ, c.lbDb)
                 * ((s + wl * std::sqrt (gl)) / (s + wl / std::sqrt (gl)))
                 * bell (c.hbF, c.hbQ, c.hbDb)
                 * ((gh * s + wh * std::sqrt (gh)) / (s + wh * std::sqrt (gh)))
                 * bell (c.mlF, midLowQ, c.mlDb) * bell (c.dpF, dipQ, -c.dpDb) * bell (c.mhF, midHighQ, c.mhDb);
    std::complex<double> F (1.0, 0.0);
    const double wf = 2 * pi * c.hpF, wl2 = 2 * pi * c.lpF;
    if (! hpOff (c.hpF)) F *= (s * s) / (s * s + s * wf / filterQ + wf * wf);
    if (! lpOff (c.lpF)) F *= (wl2 * wl2) / (s * s + s * wl2 / filterQ + wl2 * wl2);
    return 20.0 * std::log10 (std::abs (H * F));
}

// K-Gewichtung nach ITU-R BS.1770 (Lautheitsmessung, analoge Näherung): Leistungsgewicht bei f
inline double kWeightPower (double f)
{
    const double A = std::pow (10.0, 3.99984 / 40.0), q = 0.7071752;
    const std::complex<double> s (0.0, f / 1681.974450955533), s2 (0.0, f / 38.13547087602444);
    const auto shelf = A * (A * s * s + std::sqrt (A) / q * s + 1.0) / (s * s + std::sqrt (A) / q * s + A);
    const auto hp = s2 * s2 / (s2 * s2 + s2 / 0.5003270373238773 + 1.0);
    return std::norm (shelf * hp);
}

// Auto-Gain: Lautheitsänderung der EQ-Kurve für Musik (rosa Rauschen, K-gewichtet wie LUFS, 1/12 Oktave
// 20 Hz - 20 kHz) -> Gegenverstärkung. Aus der Kurve berechnet, daher kein Pumpen.
inline double autoGainDb (const Curve& c)
{
    double sum = 0.0, wsum = 0.0;
    for (int k = 0; k < 120; ++k)
    {
        const double f = 20.0 * std::pow (2.0, (k + 0.5) / 12.0);
        const double w = kWeightPower (f);
        sum += w * std::pow (10.0, analogMagnitudeDb (c, f) / 10.0);
        wsum += w;
    }
    return juce::jlimit (-18.0, 18.0, -10.0 * std::log10 (sum / wsum));
}

struct Biquad
{
    Coeffs c;
    double z1 = 0, z2 = 0;
    double process (double x) noexcept
    {
        const double y = c.b0 * x + z1;
        z1 = c.b1 * x - c.a1 * y + z2;
        z2 = c.b2 * x - c.a2 * y;
        return y;
    }
    void reset() { z1 = z2 = 0; }
};

//==============================================================================
// Halbband-FIR für 2x Oversampling: 127 Taps, Kaiser beta 9 -> flach bis 20 kHz (44,1 kHz), Sperrdämpfung ~90 dB
struct Halfband
{
    static constexpr int taps = 127, latency = (taps - 1) / 2;   // Hoch + Runter = 63 Samples bei Originalrate
    std::array<double, taps> h {};
    Halfband()
    {
        const double beta = 9.0, c = (taps - 1) / 2.0;
        auto i0 = [] (double x) { double s = 1, t = 1; for (int k = 1; k < 50; ++k) { t *= (x / (2.0 * k)) * (x / (2.0 * k)); s += t; } return s; };
        double sum = 0;
        for (int n = 0; n < taps; ++n)
        {
            const double t = n - c, r = t / c;
            const double sinc = t == 0 ? 0.5 : std::sin (pi * 0.5 * t) / (pi * t);
            h[(size_t) n] = sinc * i0 (beta * std::sqrt (juce::jmax (0.0, 1 - r * r))) / i0 (beta);
            sum += h[(size_t) n];
        }
        for (auto& v : h) v /= sum;
    }
};

struct FirLine
{
    std::array<double, Halfband::taps * 2> buf {};
    int pos = 0;
    void push (double x) noexcept
    {
        buf[(size_t) pos] = buf[(size_t) (pos + Halfband::taps)] = x;
        if (++pos >= Halfband::taps) pos = 0;
    }
    double output (const Halfband& f) const noexcept
    {
        const double* b = buf.data() + pos;
        double y = 0;
        for (int k = 0; k < Halfband::taps; ++k) y += f.h[(size_t) k] * b[k];
        return y;
    }
    void reset() { buf.fill (0); pos = 0; }
};

//==============================================================================
// Röhre (asymmetrisch -> v. a. 2. Oberton) + Übertrager (Sättigung im Bass), Kleinsignal-Verstärkung exakt 1
struct TubeStage
{
    double lpState = 0, lpCoef = 0, dcX = 0, dcY = 0, dcR = 0.9999;

    void prepare (double fs2)
    {
        lpCoef = std::exp (-2 * pi * 90.0 / fs2);
        dcR = std::exp (-2 * pi * 2.0 / fs2);   // Koppel-Hochpass 2 Hz
        lpState = dcX = dcY = 0;
    }

    double process (double x, double drive) noexcept
    {
        // Röhre
        const double k = 0.5 + 2.5 * drive * drive, bias = 0.03 + 0.17 * drive * drive;   // ~0,2 % Klirr bei -18 dBFS / 30 %
        const double sech = 1.0 / std::cosh (bias);
        double y = (std::tanh (k * x + bias) - std::tanh (bias)) / (k * sech * sech);
        // Übertrager: Bassanteil sättigt etwas früher
        lpState = y + lpCoef * (lpState - y);
        const double lf = lpState;
        const double amt = 0.35 * drive;
        y += amt * (std::tanh (2.5 * lf) / 2.5 - lf);
        // Gleichanteil (aus der Asymmetrie) entfernen
        const double out = y - dcX + dcR * dcY;
        dcX = y;
        dcY = out;
        return out;
    }
};
} // namespace pfx
