#include "PluginEditor.h"

using namespace pfx;

namespace Palette
{
    const juce::Colour bg       { 0xff15191c };
    const juce::Colour panelTop { 0xff34464f };
    const juce::Colour panelBot { 0xff2a3a42 };
    const juce::Colour cream    { 0xfff1e7cf };
    const juce::Colour creamDim { 0xffb9b09b };
    const juce::Colour copper   { 0xffd08a4e };
    const juce::Colour screen   { 0xff0f1417 };
    const juce::Colour amber    { 0xffffb347 };
    const juce::Colour teal     { 0xff7fc1c9 };
    const juce::Colour knob     { 0xff1a1a1a };
}

static juce::String u8 (const char* s) { return juce::String::fromUTF8 (s); }

static std::vector<float> stepList (const juce::String& id)
{
    auto v = [] (const auto& a) { return std::vector<float> (a.begin(), a.end()); };
    if (id == "lowFreq")     return v (lowFreqs());
    if (id == "highFreq")    return v (highFreqs());
    if (id == "attenSel")    return v (attenFreqs());
    if (id == "midLowFreq")  return v (midLowFreqs());
    if (id == "dipFreq")     return v (dipFreqs());
    if (id == "midHighFreq") return v (midHighFreqs());
    return {};
}

static int nearestStep (const std::vector<float>& list, double f)
{
    int best = 0;
    for (int i = 1; i < (int) list.size(); ++i)
        if (std::abs (std::log (list[(size_t) i] / f)) < std::abs (std::log (list[(size_t) best] / f))) best = i;
    return best;
}

static double gainMaxDb (const juce::String& id)
{
    if (id == "lowBoost")  return lowBoostMaxDb;
    if (id == "lowAtten")  return lowAttenMaxDb;
    if (id == "highBoost") return highBoostMaxDb;
    if (id == "highAtten") return highAttenMaxDb;
    if (id == "midLowBoost" || id == "dip" || id == "midHighBoost") return midMaxDb;
    return 0.0;
}

static juce::String freqText (double f)
{
    return f >= 1000.0 ? juce::String (f / 1000.0, f >= 10000.0 ? 1 : 2) + " kHz" : juce::String (juce::roundToInt (f)) + " Hz";
}

// Eingabe wie "4.5", "+6 dB", "120 Hz", "2.5k", "35 %", "off"
static bool parseValue (const juce::String& id, juce::RangedAudioParameter& p, juce::String t, float& out)
{
    t = t.trim().replaceCharacter (',', '.');
    if (t.isEmpty()) return false;
    const auto range = p.getNormalisableRange();
    if (auto* ch = dynamic_cast<juce::AudioParameterChoice*> (&p))
    {
        for (int i = 0; i < ch->choices.size(); ++i)
            if (ch->choices[i].equalsIgnoreCase (t)) { out = (float) i; return true; }
        const auto list = stepList (id);
        double f = t.retainCharacters ("0123456789.").getDoubleValue();
        if (list.empty() || f <= 0.0) return false;
        if (t.containsIgnoreCase ("k") || (list.front() >= 1000.0f && f < 100.0)) f *= 1000.0;
        out = (float) nearestStep (list, f);
        return true;
    }
    if (t.equalsIgnoreCase ("off") || t.equalsIgnoreCase ("aus"))
    {
        if (id == "hpf") { out = 10.0f; return true; }
        if (id == "lpf") { out = 22000.0f; return true; }
    }
    const auto num = t.retainCharacters ("0123456789.-+");
    if (num.isEmpty()) return false;
    double v = num.getDoubleValue();
    if (p.getLabel() == "Hz")
    {
        if (t.containsIgnoreCase ("k") || (range.start >= 1000.0f && v < 100.0)) v *= 1000.0;
    }
    else if (t.containsIgnoreCase ("db") && gainMaxDb (id) > 0.0)
        v = 10.0 * std::abs (v) / gainMaxDb (id);
    else if ((id == "drive" || id == "mix") && (t.contains ("%") || v > 1.0))
        v /= 100.0;
    out = (float) juce::jlimit ((double) range.start, (double) range.end, v);
    return true;
}

//==============================================================================
VintageLookAndFeel::VintageLookAndFeel()
{
    setColour (juce::ComboBox::backgroundColourId, Palette::screen);
    setColour (juce::ComboBox::textColourId, Palette::cream);
    setColour (juce::ComboBox::outlineColourId, Palette::copper.withAlpha (0.5f));
    setColour (juce::PopupMenu::backgroundColourId, Palette::panelBot);
    setColour (juce::PopupMenu::textColourId, Palette::cream);
    setColour (juce::PopupMenu::headerTextColourId, Palette::copper);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, Palette::copper);
    setColour (juce::PopupMenu::highlightedTextColourId, Palette::bg);
}

void VintageLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s)
{
    const auto* dial = dynamic_cast<Dial*> (&s);
    const bool selector = dial != nullptr && dial->selector;
    auto b = juce::Rectangle<int> (x, y, w, h).toFloat();
    const float r = juce::jmin (b.getWidth(), b.getHeight()) / 2.0f - 22.0f;
    const auto c = b.getCentre();
    const float ang = a0 + pos * (a1 - a0);

    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.fillEllipse (c.x - r + 2, c.y - r + 4, r * 2, r * 2);

    if (selector)
    {
        // Stufenschalter ("Hühnerkopf")
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3a3a3a), c.x, c.y - r * 0.6f, Palette::knob, c.x, c.y + r * 0.6f, false));
        g.fillEllipse (c.x - r * 0.62f, c.y - r * 0.62f, r * 1.24f, r * 1.24f);
        juce::Path head;
        head.startNewSubPath (0.0f, -r * 1.02f);
        head.quadraticTo (r * 0.42f, -r * 0.1f, r * 0.30f, r * 0.55f);
        head.quadraticTo (0.0f, r * 0.78f, -r * 0.30f, r * 0.55f);
        head.quadraticTo (-r * 0.42f, -r * 0.1f, 0.0f, -r * 1.02f);
        head.closeSubPath();
        const auto tr = juce::AffineTransform::rotation (ang).translated (c);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff444444), c.x - r * 0.3f, c.y - r * 0.5f, Palette::knob, c.x + r * 0.3f, c.y + r * 0.6f, false));
        g.fillPath (head, tr);
        g.setColour (juce::Colours::white.withAlpha (s.isMouseOverOrDragging() ? 0.25f : 0.08f));
        g.strokePath (head, juce::PathStrokeType (1.0f), tr);
        juce::Path line;
        line.addRoundedRectangle (-1.6f, -r * 0.95f, 3.2f, r * 0.55f, 1.6f);
        g.setColour (Palette::cream);
        g.fillPath (line, tr);
    }
    else
    {
        // Bakelit-Knopf mit Rändelung und Strichmarke
        g.setColour (juce::Colour (0xff0d0d0d));
        g.fillEllipse (c.x - r, c.y - r, r * 2, r * 2);
        if (s.isMouseOverOrDragging())
        {
            g.setColour (Palette::copper.withAlpha (0.45f));
            g.drawEllipse (c.x - r - 1.5f, c.y - r - 1.5f, r * 2 + 3, r * 2 + 3, 1.2f);
        }
        for (int k = 0; k < 36; ++k)
        {
            const float a = (float) k * juce::MathConstants<float>::twoPi / 36.0f;
            g.setColour (juce::Colours::white.withAlpha (0.06f));
            g.drawLine (c.x + std::sin (a) * r * 0.82f, c.y - std::cos (a) * r * 0.82f, c.x + std::sin (a) * r * 0.98f, c.y - std::cos (a) * r * 0.98f, 1.0f);
        }
        const float in = r * 0.74f;
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3c3c3c), c.x, c.y - in, Palette::knob, c.x, c.y + in, false));
        g.fillEllipse (c.x - in, c.y - in, in * 2, in * 2);
        juce::Path p;
        p.addRoundedRectangle (-1.7f, -r * 0.96f, 3.4f, r * 0.5f, 1.7f);
        g.setColour (Palette::cream);
        g.fillPath (p, juce::AffineTransform::rotation (ang).translated (c));
    }
}

void VintageLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool hi, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    if (b.getProperties()["combo"])
    {
        g.setColour (hi ? Palette::screen.brighter (0.08f) : Palette::screen);
        g.fillRoundedRectangle (r, 4.0f);
        g.setColour (Palette::copper.withAlpha (hi ? 0.9f : 0.5f));
        g.drawRoundedRectangle (r, 4.0f, 1.0f);
        juce::Path a;
        const float ax = r.getRight() - 12.0f, ay = r.getCentreY();
        a.startNewSubPath (ax - 4, ay - 2); a.lineTo (ax, ay + 2); a.lineTo (ax + 4, ay - 2);
        g.setColour (Palette::copper);
        g.strokePath (a, juce::PathStrokeType (1.5f));
        return;
    }
    const bool lit = ! b.getClickingTogglesState() && b.getToggleState();   // z. B. aktive A/B-Seite
    g.setColour (down ? Palette::screen : lit ? Palette::copper.withAlpha (0.55f)
                                         : (hi ? Palette::panelTop.brighter (0.1f) : Palette::panelBot.darker (0.2f)));
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (Palette::copper.withAlpha (b.isEnabled() ? 0.6f : 0.2f));
    g.drawRoundedRectangle (r, 5.0f, 1.0f);
    if (b.getClickingTogglesState())   // Kontrolllampe
    {
        auto led = juce::Rectangle<float> (8.0f, 8.0f).withCentre ({ r.getX() + 12.0f, r.getCentreY() });
        g.setColour (b.getToggleState() ? juce::Colour (0xffff5a36) : juce::Colour (0xff3b1a14));
        g.fillEllipse (led);
        if (b.getToggleState()) { g.setColour (juce::Colour (0x55ff5a36)); g.fillEllipse (led.expanded (3.0f)); }
    }
}

void VintageLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool)
{
    auto r = b.getLocalBounds();
    if (b.getProperties()["combo"])
    {
        g.setColour (Palette::cream);
        g.setFont (juce::FontOptions (13.5f));
        g.drawText (b.getButtonText(), r.reduced (10, 0).withTrimmedRight (16), juce::Justification::centredLeft, true);
        return;
    }
    g.setColour (Palette::cream.withAlpha (b.isEnabled() ? 1.0f : 0.35f));
    g.setFont (juce::FontOptions (11.5f, juce::Font::bold));
    if (b.getClickingTogglesState()) r.removeFromLeft (16);
    g.drawText (b.getButtonText(), r, juce::Justification::centred);
}

void VintageLookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox&)
{
    auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
    g.setColour (Palette::screen);
    g.fillRoundedRectangle (r, 4.0f);
    g.setColour (Palette::copper.withAlpha (0.5f));
    g.drawRoundedRectangle (r, 4.0f, 1.0f);
    juce::Path a;
    const float ax = (float) w - 11.0f, ay = (float) h * 0.5f;
    a.startNewSubPath (ax - 4, ay - 2); a.lineTo (ax, ay + 2); a.lineTo (ax + 4, ay - 2);
    g.setColour (Palette::copper);
    g.strokePath (a, juce::PathStrokeType (1.5f));
}

//==============================================================================
Dial::Dial (bool isSelector, std::vector<Mark> m, int t) : selector (isSelector), marks (std::move (m)), ticks (t)
{
    setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    setScrollWheelEnabled (true);
}

void Dial::mouseDown (const juce::MouseEvent& e)
{
    menuClick = e.mods.isPopupMenu();
    if (menuClick)
    {
        if (onRightClick) onRightClick();
        return;
    }
    // Shift beim Anklicken = Feinmodus (4x feiner)
    setMouseDragSensitivity (e.mods.isShiftDown() ? (selector ? 400 : 1000) : (selector ? 160 : 250));
    juce::Slider::mouseDown (e);
}

void Dial::mouseDrag (const juce::MouseEvent& e) { if (! menuClick) juce::Slider::mouseDrag (e); }
void Dial::mouseUp (const juce::MouseEvent& e)   { if (! menuClick) juce::Slider::mouseUp (e); menuClick = false; }

void Dial::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    const auto c = b.getCentre();
    const float r = juce::jmin (b.getWidth(), b.getHeight()) / 2.0f - 22.0f;
    const auto rp = getRotaryParameters();
    auto angleAt = [&] (float t) { return rp.startAngleRadians + t * (rp.endAngleRadians - rp.startAngleRadians); };
    for (int i = 0; i < ticks; ++i)
    {
        const float a = angleAt (ticks > 1 ? (float) i / (float) (ticks - 1) : 0.0f);
        const float sx = std::sin (a), sy = -std::cos (a);
        g.setColour (Palette::cream.withAlpha (0.8f));
        g.drawLine (c.x + sx * (r + 3), c.y + sy * (r + 3), c.x + sx * (r + 8), c.y + sy * (r + 8), 1.2f);
    }
    g.setFont (juce::FontOptions (selector ? 10.5f : 10.0f, juce::Font::bold));
    for (const auto& m : marks)
    {
        if (m.text.isEmpty()) continue;
        const float a = angleAt (m.pos);
        const float rad = r + 13.0f + 5.0f * std::abs (std::sin (a));
        const float lx = c.x + std::sin (a) * rad, ly = c.y - std::cos (a) * rad;
        g.setColour (Palette::cream);
        g.drawText (m.text, juce::Rectangle<float> (lx - 20, ly - 7, 40, 14), juce::Justification::centred);
    }
    juce::Slider::paint (g);
}

//==============================================================================
const std::array<CurveDisplay::Node, 9>& CurveDisplay::nodes()
{
    static const std::array<Node, 9> n {{
        { "LB", "LOW BOOST",  "lowFreq",     "lowHz",     "lowBoost",     +1, lowBoostMaxDb,  1.0,            0,
          "steile Bass-Anhebung. Hoch/runter = Boost, seitlich = Frequenz." },
        { "LA", "LOW ATTEN",  "lowFreq",     "lowHz",     "lowAtten",     -1, lowAttenMaxDb,  lowAttenCentre, 0,
          "flache Bass-Absenkung (teilt sich die Frequenz mit LB). LB + LA zusammen = Low-Trick." },
        { "HB", "HIGH BOOST", "highFreq",    "highHz",    "highBoost",    +1, highBoostMaxDb, 1.0,            0,
          "Höhen-Glocke. Mausrad = Bandbreite." },
        { "HA", "HIGH ATTEN", "attenSel",    "attenHz",   "highAtten",    -1, highAttenMaxDb, 1.0,            0,
          "sanfte Höhen-Absenkung." },
        { "M1", "LOW PEAK",   "midLowFreq",  "midLowHz",  "midLowBoost",  +1, midMaxDb,       1.0,            1,
          "breite Anhebung für Körper und Wärme." },
        { "D",  "DIP",        "dipFreq",     "dipHz",     "dip",          -1, midMaxDb,       1.0,            1,
          "Absenkung: Mulm (300 Hz), Pappe (500 Hz), Härte (3 kHz)." },
        { "M2", "HIGH PEAK",  "midHighFreq", "midHighHz", "midHighBoost", +1, midMaxDb,       1.0,            1,
          "Präsenz-Anhebung." },
        { "HP", "HIGH-PASS",  nullptr,       "hpf",       nullptr,         0, 0.0,            1.0,            2,
          "12 dB/Okt. Ganz links = aus. Doppelklick = aus." },
        { "LP", "LOW-PASS",   nullptr,       "lpf",       nullptr,         0, 0.0,            1.0,            2,
          "12 dB/Okt. Ganz rechts = aus. Doppelklick = aus." },
    }};
    return n;
}

CurveDisplay::CurveDisplay (PassiveFXAudioProcessor& p) : proc (p) {}

float CurveDisplay::raw (const char* id) const { return proc.apvts.getRawParameterValue (id)->load(); }

const char* CurveDisplay::freqParamId (int node) const
{
    const auto& n = nodes()[(size_t) node];
    return (n.stepId == nullptr || raw ("freeFreq") > 0.5f) ? n.freeId : n.stepId;
}

juce::Rectangle<float> CurveDisplay::plotArea() const { return getLocalBounds().toFloat().reduced (12.0f, 10.0f); }

float CurveDisplay::xOf (double f) const
{
    const auto p = plotArea();
    return p.getX() + (float) (p.getWidth() * std::log (juce::jlimit (20.0, 20000.0, f) / 20.0) / std::log (1000.0));
}

float CurveDisplay::yOf (double db) const
{
    const auto p = plotArea();
    return p.getCentreY() - (float) (juce::jlimit (-20.0, 20.0, db) / 20.0) * p.getHeight() * 0.48f;
}

double CurveDisplay::nodeFreq (int i, const Curve& c) const
{
    switch (i)
    {
        case 0: return c.lbF;  case 1: return c.laF;  case 2: return c.hbF;
        case 3: return c.haF;  case 4: return c.mlF;  case 5: return c.dpF;
        case 6: return c.mhF;  case 7: return c.hpF;  default: return c.lpF;
    }
}

double CurveDisplay::nodeDb (int i) const
{
    const auto& n = nodes()[(size_t) i];
    return n.gainId != nullptr ? n.polarity * n.maxDb * raw (n.gainId) / 10.0 : 0.0;
}

juce::Point<float> CurveDisplay::nodePos (int i, const Curve& c) const
{
    return { xOf (nodeFreq (i, c) * nodes()[(size_t) i].xFactor), yOf (nodeDb (i)) };
}

std::vector<int> CurveDisplay::hitNodes (juce::Point<float> p) const
{
    const auto c = Curve::fromSettings (proc.currentSettings());
    std::vector<std::pair<float, int>> hits;
    for (int i = 0; i < (int) nodes().size(); ++i)
    {
        const float d = nodePos (i, c).getDistanceFrom (p);
        if (d < 12.0f) hits.push_back ({ d, i });
    }
    std::sort (hits.begin(), hits.end());
    std::vector<int> r;
    for (auto& h : hits) r.push_back (h.second);
    return r;
}

void CurveDisplay::startDrag (int node, juce::Point<float> anchor)
{
    const auto& n = nodes()[(size_t) node];
    const auto c = Curve::fromSettings (proc.currentSettings());
    active = node;
    anchorPos = anchor;
    startFreq = nodeFreq (node, c);
    if (node == 7) startFreq = juce::jmax (startFreq, 20.0);      // HP: aus (10 Hz) liegt am linken Rand
    if (node == 8) startFreq = juce::jmin (startFreq, 20000.0);   // LP: aus (22 kHz) liegt am rechten Rand
    startMag = n.gainId != nullptr ? n.maxDb * raw (n.gainId) / 10.0 : 0.0;
    if (auto* p = proc.apvts.getParameter (freqParamId (node))) p->beginChangeGesture();
    if (n.gainId != nullptr) if (auto* p = proc.apvts.getParameter (n.gainId)) p->beginChangeGesture();
}

void CurveDisplay::finishDrag()
{
    if (active >= 0)
    {
        const auto& n = nodes()[(size_t) active];
        if (auto* p = proc.apvts.getParameter (freqParamId (active))) p->endChangeGesture();
        if (n.gainId != nullptr) if (auto* p = proc.apvts.getParameter (n.gainId)) p->endChangeGesture();
    }
    active = -1;
    pending.clear();
}

void CurveDisplay::setFreq (int node, double f)
{
    const auto& n = nodes()[(size_t) node];
    const juce::String id (freqParamId (node));
    auto* p = proc.apvts.getParameter (id);
    if (p == nullptr) return;
    if (n.stepId != nullptr && id == n.stepId)
        p->setValueNotifyingHost (p->convertTo0to1 ((float) nearestStep (stepList (id), f)));
    else
        p->setValueNotifyingHost (p->convertTo0to1 ((float) f));
}

void CurveDisplay::setGainMag (int node, double mag)
{
    const auto& n = nodes()[(size_t) node];
    if (n.gainId == nullptr) return;
    if (auto* p = proc.apvts.getParameter (n.gainId))
        p->setValueNotifyingHost (p->convertTo0to1 ((float) (10.0 * juce::jlimit (0.0, n.maxDb, mag) / n.maxDb)));
}

void CurveDisplay::mouseMove (const juce::MouseEvent& e)
{
    const auto h = hitNodes (e.position);
    const int nh = h.empty() ? -1 : h.front();
    if (nh != hover) { hover = nh; repaint(); }
    setMouseCursor (hover >= 0 ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor);
}

void CurveDisplay::mouseExit (const juce::MouseEvent&)
{
    if (active < 0 && hover >= 0) { hover = -1; repaint(); }
}

void CurveDisplay::mouseDown (const juce::MouseEvent& e)
{
    finishDrag();
    if (e.mods.isPopupMenu()) return;
    fine = e.mods.isShiftDown();
    pending = hitNodes (e.position);
    anchorPos = e.position;
    if (pending.empty()) return;
    const auto c = Curve::fromSettings (proc.currentSettings());
    // übereinanderliegende Punkte (z. B. HB/HA bei 10 kHz): Richtung der ersten Bewegung entscheidet
    if (pending.size() == 1 || nodePos (pending[0], c).getDistanceFrom (nodePos (pending[1], c)) > 4.0f)
    {
        startDrag (pending[0], e.position);
        pending.clear();
    }
}

void CurveDisplay::mouseDrag (const juce::MouseEvent& e)
{
    if (active < 0 && ! pending.empty())
    {
        const auto d = e.position - anchorPos;
        if (d.getDistanceFromOrigin() < 3.0f) return;
        int pick = pending.front();
        const int want = std::abs (d.y) > std::abs (d.x) ? (d.y < 0 ? 1 : -1) : 0;
        for (int n : pending) if (nodes()[(size_t) n].polarity == want) { pick = n; break; }
        startDrag (pick, anchorPos);
        pending.clear();
    }
    if (active < 0) return;
    const auto& n = nodes()[(size_t) active];
    if (e.mods.isShiftDown() != fine)   // Feinmodus während des Ziehens umschalten, ohne Sprung
    {
        fine = e.mods.isShiftDown();
        anchorPos = e.position;
        startFreq = nodeFreq (active, Curve::fromSettings (proc.currentSettings()));
        if (active == 7) startFreq = juce::jmax (startFreq, 20.0);
        if (active == 8) startFreq = juce::jmin (startFreq, 20000.0);
        startMag = n.gainId != nullptr ? n.maxDb * raw (n.gainId) / 10.0 : 0.0;
    }
    const auto plot = plotArea();
    const double k = fine ? 0.2 : 1.0;
    setFreq (active, startFreq * std::exp ((e.position.x - anchorPos.x) * k * std::log (1000.0) / plot.getWidth()));
    if (n.gainId != nullptr)
    {
        const double dbPerPx = 20.0 / (plot.getHeight() * 0.48);
        setGainMag (active, startMag + n.polarity * (anchorPos.y - e.position.y) * dbPerPx * k);
    }
    hover = active;
    repaint();
}

void CurveDisplay::mouseUp (const juce::MouseEvent&) { finishDrag(); }

void CurveDisplay::mouseDoubleClick (const juce::MouseEvent& e)
{
    finishDrag();
    const auto h = hitNodes (e.position);
    if (h.empty()) return;
    const auto& n = nodes()[(size_t) h.front()];
    if (n.gainId != nullptr) proc.setParam (n.gainId, 0.0f);
    else proc.setParam (n.freeId, h.front() == 7 ? 10.0f : 22000.0f);
    repaint();
}

void CurveDisplay::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    const auto h = hitNodes (e.position);
    if (h.empty() || active >= 0 || w.deltaY == 0.0f) { Component::mouseWheelMove (e, w); return; }
    const int node = h.front();
    const auto& n = nodes()[(size_t) node];
    const float dir = (w.deltaY > 0 ? 1.0f : -1.0f) * (w.isReversed ? -1.0f : 1.0f);
    const float step = e.mods.isShiftDown() ? 0.25f : 1.0f;
    proc.undoManager.beginNewTransaction();
    if (node == 2)
        proc.setParam ("bandwidth", juce::jlimit (0.0f, 10.0f, raw ("bandwidth") + dir * 0.5f * step));
    else if (n.gainId != nullptr)
        proc.setParam (n.gainId, juce::jlimit (0.0f, 10.0f, raw (n.gainId) + dir * 0.25f * step));
    else
        proc.setParam (n.freeId, raw (n.freeId) * std::pow (1.06f, dir * step));
    repaint();
}

juce::String CurveDisplay::currentHelp() const
{
    const int i = active >= 0 ? active : hover;
    if (i < 0)
        return u8 ("KURVE – Punkte direkt ziehen: seitlich = Frequenz, hoch/runter = Boost/Cut. Shift = fein, Doppelklick = zurücksetzen, Mausrad = Feinjustage.");
    const auto& n = nodes()[(size_t) i];
    const auto c = Curve::fromSettings (proc.currentSettings());
    juce::String t = juce::String (n.name) + "  " + freqText (nodeFreq (i, c));
    if (i == 7 && hpOff (c.hpF)) t = "HIGH-PASS  OFF";
    if (i == 8 && lpOff (c.lpF)) t = "LOW-PASS  OFF";
    if (n.gainId != nullptr)
    {
        const double db = nodeDb (i);
        t << "  " << (db > 0 ? "+" : (db < 0 ? "-" : "")) << juce::String (std::abs (db), 1) << " dB";
    }
    if (i == 2) t << "  Q " << juce::String (bandwidthToQ (raw ("bandwidth")), 2);
    if (n.stepId != nullptr && raw ("freeFreq") < 0.5f) t << u8 ("  (Raster – FREE FREQ für stufenlos)");
    return t + u8 ("  –  ") + u8 (n.help);
}

void CurveDisplay::updateSpectrum()
{
    constexpr int N = 4096;
    if (! showSpectrum) { specValid = false; return; }
    if (fftData.empty())
    {
        fftData.assign (2 * N, 0.0f);
        window.resize (N);
        for (int k = 0; k < N; ++k) window[(size_t) k] = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) k / (float) (N - 1));
        specDb.assign (N / 2, -140.0f);
    }
    const int w = proc.analyzerWrite.load (std::memory_order_acquire);
    specValid = true;
    if (w == lastWrite)   // keine neuen Samples (Transport steht) -> ausblenden
    {
        for (auto& d : specDb) d = juce::jmax (-140.0f, d - 2.0f);
        return;
    }
    lastWrite = w;
    for (int k = 0; k < N; ++k)
        fftData[(size_t) k] = proc.analyzerBuf[(size_t) ((w - N + k) & (PassiveFXAudioProcessor::analyzerSize - 1))] * window[(size_t) k];
    std::fill (fftData.begin() + N, fftData.end(), 0.0f);
    fft.performFrequencyOnlyForwardTransform (fftData.data(), true);
    for (int b = 0; b < N / 2; ++b)
    {
        const float db = juce::Decibels::gainToDecibels (fftData[(size_t) b] * 4.0f / (float) N, -140.0f);
        auto& s = specDb[(size_t) b];
        s = db > s ? db : s + (db - s) * 0.25f;   // schnell hoch, langsam runter
    }
}

void CurveDisplay::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (Palette::screen);
    g.fillRoundedRectangle (r, 8.0f);
    g.setColour (Palette::copper.withAlpha (0.35f));
    g.drawRoundedRectangle (r.reduced (0.5f), 8.0f, 1.0f);
    const auto plot = plotArea();
    const float w = plot.getWidth();

    g.setFont (juce::FontOptions (10.0f));
    for (double f : { 30.0, 60.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0 })
    {
        g.setColour (juce::Colours::white.withAlpha (0.05f));
        g.drawVerticalLine ((int) xOf (f), plot.getY(), plot.getBottom());
        g.setColour (Palette::creamDim.withAlpha (0.6f));
        g.drawText (f >= 1000 ? juce::String ((int) (f / 1000)) + "k" : juce::String ((int) f), (int) xOf (f) + 3, (int) plot.getBottom() - 12, 30, 12, juce::Justification::left);
    }
    for (double db : { -12.0, -6.0, 6.0, 12.0 })
    {
        g.setColour (juce::Colours::white.withAlpha (0.04f));
        g.drawHorizontalLine ((int) yOf (db), plot.getX(), plot.getRight());
        g.setColour (Palette::creamDim.withAlpha (0.5f));
        g.drawText ((db > 0 ? "+" : "") + juce::String ((int) db), (int) plot.getX(), (int) yOf (db) - 6, 24, 12, juce::Justification::left);
    }
    g.setColour (juce::Colours::white.withAlpha (0.12f));
    g.drawHorizontalLine ((int) yOf (0), plot.getX(), plot.getRight());

    // Analyzer (Ausgang, rosa gewichtet: +3 dB/Okt.)
    if (showSpectrum && specValid && ! specDb.empty())
    {
        constexpr int N = 4096;
        const double binHz = proc.getOversampledRate() / 2.0 / N;
        juce::Path sp;
        for (int px = 0; px <= (int) w; px += 2)
        {
            const double f0 = 20.0 * std::pow (1000.0, px / (double) w), f1 = 20.0 * std::pow (1000.0, (px + 2) / (double) w);
            const double b0 = f0 / binHz, b1 = f1 / binHz;
            float db;
            if (b1 - b0 < 1.0)
            {
                const int i = juce::jlimit (0, N / 2 - 2, (int) b0);
                const float t = (float) juce::jlimit (0.0, 1.0, b0 - i);
                db = specDb[(size_t) i] + (specDb[(size_t) i + 1] - specDb[(size_t) i]) * t;
            }
            else
            {
                db = -140.0f;
                for (int i = (int) b0; i <= juce::jmin (N / 2 - 1, (int) b1); ++i) db = juce::jmax (db, specDb[(size_t) i]);
            }
            db += 3.0f * (float) std::log2 (f0 / 1000.0);
            const float y = juce::jmap (juce::jlimit (-96.0f, -12.0f, db), -96.0f, -12.0f, plot.getBottom(), plot.getY() + 4.0f);
            if (px == 0) sp.startNewSubPath (plot.getX(), y); else sp.lineTo (plot.getX() + (float) px, y);
        }
        juce::Path fillSp (sp);
        fillSp.lineTo (plot.getRight(), plot.getBottom()); fillSp.lineTo (plot.getX(), plot.getBottom()); fillSp.closeSubPath();
        g.setColour (Palette::teal.withAlpha (0.10f));
        g.fillPath (fillSp);
        g.setColour (Palette::teal.withAlpha (0.30f));
        g.strokePath (sp, juce::PathStrokeType (1.0f));
    }

    // EQ-Kurve (exakt das, was digital passiert: inkl. Filter, bei 2x-Rate)
    const auto s = proc.currentSettings();
    const auto curveSet = Curve::fromSettings (s);
    const double fs2 = proc.getOversampledRate();
    const auto co = design (curveSet, fs2);
    juce::Path p;
    for (int px = 0; px <= (int) w; px += 2)
    {
        const double f = 20.0 * std::pow (1000.0, px / (double) w);
        std::complex<double> H (1.0, 0.0);
        for (const auto& c : co) H *= c.response (fs2, f);
        const float y = yOf (20.0 * std::log10 (std::abs (H)));
        if (px == 0) p.startNewSubPath (plot.getX() + (float) px, y); else p.lineTo (plot.getX() + (float) px, y);
    }
    juce::Path fill (p);
    fill.lineTo (plot.getRight(), yOf (0)); fill.lineTo (plot.getX(), yOf (0)); fill.closeSubPath();
    g.setColour (Palette::amber.withAlpha (0.10f));
    g.fillPath (fill);
    g.setColour (Palette::amber.withAlpha (0.25f));
    g.strokePath (p, juce::PathStrokeType (6.0f));
    g.setColour (Palette::amber);
    g.strokePath (p, juce::PathStrokeType (2.0f));

    // Ziehpunkte
    const bool sectionOn[3] { s.eqpOn, s.meqOn, true };
    for (int i = (int) nodes().size(); --i >= 0;)
    {
        const auto& n = nodes()[(size_t) i];
        const auto pos = nodePos (i, curveSet);
        const bool hot = i == hover || i == active;
        const bool used = n.gainId != nullptr ? raw (n.gainId) > 0.0f : (i == 7 ? ! hpOff (curveSet.hpF) : ! lpOff (curveSet.lpF));
        const auto col = n.section == 0 ? Palette::copper : (n.section == 1 ? Palette::teal : Palette::cream);
        const float alpha = sectionOn[n.section] ? (used || hot ? 1.0f : 0.55f) : 0.3f;
        const float rad = hot ? 10.0f : 8.5f;
        g.setColour (Palette::screen.withAlpha (0.85f));
        g.fillEllipse (pos.x - rad, pos.y - rad, rad * 2, rad * 2);
        g.setColour (col.withAlpha (alpha * (used ? 0.85f : 0.25f)));
        g.fillEllipse (pos.x - rad + 1.5f, pos.y - rad + 1.5f, rad * 2 - 3, rad * 2 - 3);
        g.setColour (col.withAlpha (alpha));
        g.drawEllipse (pos.x - rad, pos.y - rad, rad * 2, rad * 2, hot ? 2.0f : 1.2f);
        g.setColour ((used ? Palette::screen : Palette::cream).withAlpha (alpha));
        g.setFont (juce::FontOptions (8.5f, juce::Font::bold));
        g.drawText (n.tag, juce::Rectangle<float> (pos.x - rad, pos.y - rad, rad * 2, rad * 2), juce::Justification::centred);
    }
    const int hi = active >= 0 ? active : hover;
    if (hi >= 0)
    {
        const auto& n = nodes()[(size_t) hi];
        const auto pos = nodePos (hi, curveSet);
        juce::String t = juce::String (n.name) + "  " + freqText (nodeFreq (hi, curveSet));
        if ((hi == 7 && hpOff (curveSet.hpF)) || (hi == 8 && lpOff (curveSet.lpF))) t = juce::String (n.name) + "  OFF";
        if (n.gainId != nullptr)
        {
            const double db = nodeDb (hi);
            t << "  " << (db > 0 ? "+" : (db < 0 ? "-" : "")) << juce::String (std::abs (db), 1) << " dB";
        }
        if (hi == 2) t << "  Q " << juce::String (bandwidthToQ (raw ("bandwidth")), 2);
        g.setFont (juce::FontOptions (11.5f, juce::Font::bold));
        const float tw = juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), t) + 16.0f;
        auto box = juce::Rectangle<float> (tw, 20.0f).withCentre ({ pos.x, pos.y + (pos.y > plot.getCentreY() ? -24.0f : 24.0f) });
        box = box.constrainedWithin (plot);
        g.setColour (Palette::bg.withAlpha (0.92f));
        g.fillRoundedRectangle (box, 4.0f);
        g.setColour (Palette::copper.withAlpha (0.8f));
        g.drawRoundedRectangle (box, 4.0f, 1.0f);
        g.setColour (Palette::cream);
        g.drawText (t, box, juce::Justification::centred);
    }

    g.setColour (Palette::creamDim);
    g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
    juce::String info = s.mode == 1 ? "MID ONLY" : (s.mode == 2 ? "SIDE ONLY" : "STEREO");
    if (s.analog) info << u8 ("  \xc2\xb7  TUBE ") << juce::roundToInt (s.drive * 100) << " %";
    if (s.autoGain) info << u8 ("  \xc2\xb7  AUTO GAIN ") << (proc.autoGainShown.load() > 0 ? "+" : "") << juce::String (proc.autoGainShown.load(), 1) << " dB";
    if (s.mix < 0.995f) info << u8 ("  \xc2\xb7  MIX ") << juce::roundToInt (s.mix * 100) << " %";
    if (s.delta) info << u8 ("  \xc2\xb7  DELTA");
    g.drawText (info, plot.toNearestInt().removeFromTop (12), juce::Justification::right);
}

//==============================================================================
void VuMeter::tick()
{
    const float target = juce::jlimit (-22.0f, 4.0f, proc.vuDb.load() + 18.0f);   // 0 VU = -18 dBFS
    needle += (target - needle) * 0.35f;
    peakHold = proc.peakDb.load() > -0.3f ? 1.0f : peakHold * 0.92f;
    repaint();
}

void VuMeter::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (juce::Colour (0xff1b1b1b));
    g.fillRoundedRectangle (r, 6.0f);
    auto face = r.reduced (5.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff6edd6), face.getCentreX(), face.getY(), juce::Colour (0xffe0cfa3), face.getCentreX(), face.getBottom(), false));
    g.fillRoundedRectangle (face, 4.0f);
    g.saveState();
    g.reduceClipRegion (face.toNearestInt());

    const juce::Point<float> pivot (face.getCentreX(), face.getBottom() + 16.0f);
    const float len = face.getHeight() * 0.95f;
    auto angOf = [] (float vu) { return juce::jmap (juce::jlimit (-20.0f, 3.0f, vu), -20.0f, 3.0f, -0.6f, 0.6f); };
    juce::Path arc, red;
    arc.addCentredArc (pivot.x, pivot.y, len * 0.86f, len * 0.86f, 0.0f, angOf (-20), angOf (0), true);
    red.addCentredArc (pivot.x, pivot.y, len * 0.86f, len * 0.86f, 0.0f, angOf (0), angOf (3), true);
    g.setColour (juce::Colour (0xff2b2b2b)); g.strokePath (arc, juce::PathStrokeType (1.5f));
    g.setColour (juce::Colour (0xffc0392b)); g.strokePath (red, juce::PathStrokeType (3.0f));
    g.setFont (juce::FontOptions (9.5f, juce::Font::bold));
    for (float vu : { -20.0f, -10.0f, -7.0f, -5.0f, -3.0f, -2.0f, -1.0f, 0.0f, 1.0f, 2.0f, 3.0f })
    {
        const float a = angOf (vu);
        g.setColour (vu >= 0 ? juce::Colour (0xffc0392b) : juce::Colour (0xff2b2b2b));
        g.drawLine (pivot.x + std::sin (a) * len * 0.86f, pivot.y - std::cos (a) * len * 0.86f,
                    pivot.x + std::sin (a) * len * 0.93f, pivot.y - std::cos (a) * len * 0.93f, 1.3f);
    }
    for (float vu : { -20.0f, -10.0f, -5.0f, 0.0f, 3.0f })
    {
        const float a = angOf (vu);
        g.setColour (vu >= 0 ? juce::Colour (0xffc0392b) : juce::Colour (0xff2b2b2b));
        g.drawText (vu > 0 ? "+" + juce::String ((int) vu) : juce::String ((int) vu),
                    juce::Rectangle<float> (pivot.x + std::sin (a) * len * 0.74f - 13, pivot.y - std::cos (a) * len * 0.74f - 6, 26, 12), juce::Justification::centred);
    }
    g.setColour (juce::Colour (0xff2b2b2b));
    g.setFont (juce::FontOptions (14.0f, juce::Font::bold));
    g.drawText ("VU", face.withTrimmedTop (face.getHeight() * 0.55f).withTrimmedBottom (face.getHeight() * 0.08f), juce::Justification::centred);
    const float a = angOf (needle);
    g.setColour (juce::Colour (0xff141414));
    g.drawLine (pivot.x + std::sin (a) * len * 0.35f, pivot.y - std::cos (a) * len * 0.35f, pivot.x + std::sin (a) * len * 0.95f, pivot.y - std::cos (a) * len * 0.95f, 1.6f);
    g.restoreState();

    auto led = juce::Rectangle<float> (8.0f, 8.0f).withPosition (face.getX() + 6, face.getY() + 6);
    g.setColour (juce::Colour (0xffff3b2f).withAlpha (0.25f + 0.75f * peakHold));
    g.fillEllipse (led);
    g.setFont (juce::FontOptions (8.5f, juce::Font::bold));
    g.setColour (juce::Colour (0xff4a3b28));
    g.drawText ("PEAK", juce::Rectangle<float> (face.getX() + 17, face.getY() + 3, 40, 14), juce::Justification::left);
}

//==============================================================================
void HelpBar::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (Palette::screen.withAlpha (0.85f));
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (Palette::copper.withAlpha (0.3f));
    g.drawRoundedRectangle (r.reduced (0.5f), 5.0f, 1.0f);
    auto area = getLocalBounds().reduced (12, 0);
    g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
    g.setColour (Palette::creamDim.withAlpha (0.8f));
    const auto keys = u8 ("Shift = fein  \xc2\xb7  Doppelklick = Standard  \xc2\xb7  Rechtsklick = Wert/Menü");
    g.drawText (keys, area.removeFromRight (330), juce::Justification::centredRight);
    g.setColour (Palette::cream);
    g.setFont (juce::FontOptions (12.5f));
    g.drawFittedText (text, area.withTrimmedRight (10), juce::Justification::centredLeft, 2, 0.9f);
}

void HelpOverlay::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (Palette::bg);
    g.fillRoundedRectangle (r, 10.0f);
    g.setColour (Palette::copper.withAlpha (0.7f));
    g.drawRoundedRectangle (r.reduced (0.5f), 10.0f, 1.2f);

    auto area = getLocalBounds().reduced (24, 16);
    auto head = area.removeFromTop (30);
    g.setColour (Palette::cream);
    g.setFont (juce::FontOptions (19.0f, juce::Font::bold));
    g.drawText (u8 ("PASSIVE FX  \xc2\xb7  KURZANLEITUNG"), head, juce::Justification::centredLeft);
    g.setColour (Palette::creamDim);
    g.setFont (juce::FontOptions (11.5f, juce::Font::bold));
    g.drawText (u8 ("Klicken zum Schließen"), head, juce::Justification::centredRight);
    area.removeFromTop (8);

    const char* cols[3][2] {
        { "REZEPTE",
          "Kick/808 – Low-Trick: LOW FREQ 60 (Sub: 30), BOOST 5–7 und ATTEN 3–5 gleichzeitig → mehr Sub, weniger Mulm.\n\n"
          "Luft (Vocals, Master): HIGH 10–12k, BOOST 2–4, BANDWIDTH breit (7–9). Mit HIGH ATTEN 1–2 bleibt es seidig.\n\n"
          "Härte raus: ATTEN FREQ 10k, ATTEN 2–4 – oder DIP 3k.\n\n"
          "Mulm/Pappe: DIP 300–500 Hz, 2–4.\n\n"
          "Club-Mono-Bass: MODE Side + HIGH-PASS 120–150 Hz.\n\n"
          "Wärme/Glue: ANALOG an, DRIVE 30–60 %, INPUT für mehr Sättigung, MIX zum Dosieren." },
        { "BEDIENUNG",
          "Regler: ziehen · Shift + ziehen = fein · Mausrad · Doppelklick = Standard · Rechtsklick = Wert eintippen (z. B. „+6 dB“, „2.5k“, „off“).\n\n"
          "Kurve: Punkte ziehen (seitlich = Frequenz, hoch/runter = Boost/Cut). Mausrad auf HB = Bandbreite.\n\n"
          "FREE FREQ: stufenlose Frequenzen statt Raster – der Klang bleibt beim Umschalten gleich.\n\n"
          "AUTO GAIN: gleicht die Lautheit der Kurve aus → ehrlicher Vorher/Nachher-Vergleich (kein „lauter = besser“).\n\n"
          "DELTA: nur hören, was der EQ verändert – ideal zum Finden von Problemfrequenzen.\n\n"
          "A/B + Kopieren: zwei Einstellungen vergleichen. UNDO/REDO für jeden Schritt." },
        { "IN FL STUDIO",
          "Einsetzen: Mixer → Insert → Slot → PassiveFX. Für Drums/Bass gern auf den Gruppen-Bus.\n\n"
          "Automation: Regler bewegen → Tools › Last tweaked › Create automation clip. Alle Regler sind ohne Knacksen automatisierbar.\n\n"
          "Build-up: „High-Pass“ von OFF/20 Hz auf 300–600 Hz fahren, im Drop zurück. Für Frequenz-Sweeps FREE FREQ an und „… Freq (free)“ automatisieren.\n\n"
          "Hardware-Regler: Regler bewegen → Tools › Last tweaked › Link to controller.\n\n"
          "Eigene Presets: SAVE. Ordner: %APPDATA%\\MyPlugins\\PassiveFX\\Presets.\n\n"
          "Latenz (63 Samples) gleicht FL automatisch aus." },
    };
    const int gap = 24;
    const int cw = (area.getWidth() - 2 * gap) / 3;
    for (int i = 0; i < 3; ++i)
    {
        auto col = area.removeFromLeft (cw);
        area.removeFromLeft (gap);
        g.setColour (Palette::copper);
        g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
        g.drawText (cols[i][0], col.removeFromTop (22), juce::Justification::centredLeft);
        juce::AttributedString as;
        as.append (u8 (cols[i][1]), juce::FontOptions (13.0f), Palette::cream);
        as.setLineSpacing (2.0f);
        juce::TextLayout tl;
        tl.createLayout (as, (float) col.getWidth());
        tl.draw (g, col.toFloat());
    }
}

//==============================================================================
PassiveFXAudioProcessorEditor::PassiveFXAudioProcessorEditor (PassiveFXAudioProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);
    content.setBounds (0, 0, baseWidth, baseHeight);
    content.addAndMakeVisible (curve);
    content.addAndMakeVisible (vu);
    content.addAndMakeVisible (helpBar);
    content.addMouseListener (this, true);   // jede Mausgeste = eigener Undo-Schritt

    auto param = [this] (const char* id) { return proc.apvts.getParameter (id); };
    auto sel = [&] (const char* id)
    {
        std::vector<Dial::Mark> m;
        if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (param (id)))
            for (int i = 0; i < c->choices.size(); ++i) m.push_back ({ c->choices.size() > 1 ? (float) i / (float) (c->choices.size() - 1) : 0.0f, c->choices[i] });
        return m;
    };
    auto at = [&] (const char* id, std::initializer_list<std::pair<float, const char*>> l)
    {
        std::vector<Dial::Mark> m;
        for (auto& [v, t] : l) m.push_back ({ param (id)->convertTo0to1 (v), t });
        return m;
    };
    const std::vector<Dial::Mark> scale { { 0.0f, "0" }, { 0.5f, "5" }, { 1.0f, "10" } };
    auto selCount = [&] (const char* id) { return (int) sel (id).size(); };

    add ("lowFreq", "FREQ", true, sel ("lowFreq"), selCount ("lowFreq"),
         "LOW FREQ – Frequenz für Bass-Boost und -Atten (20/30/60/100 Hz). 60 Hz = Kick-Punch, 30 Hz = Sub.", 1);
    add ("lowHz", "FREQ", false, at ("lowHz", { { 15.0f, "15" }, { 50.0f, "50" }, { 200.0f, "200" } }), 11,
         "LOW FREQ (stufenlos) – 15–200 Hz für Boost und Atten. Automatisierbar ohne Knacksen.", 2);
    add ("lowBoost", "BOOST", false, scale, 11,
         "LOW BOOST – steile, leicht resonante Bass-Anhebung. Zusammen mit ATTEN = der klassische Low-Trick.");
    add ("lowAtten", "ATTEN", false, scale, 11,
         "LOW ATTEN – flache Bass-Absenkung, greift höher als der Boost → nimmt Mulm, der Sub bleibt.");
    add ("highFreq", "FREQ", true, sel ("highFreq"), selCount ("highFreq"),
         "HIGH BOOST FREQ – Mittenfrequenz der Höhen-Glocke (3–16 kHz). 10–12k = Luft, 3–5k = Präsenz/Klick.", 1);
    add ("highHz", "FREQ", false, at ("highHz", { { 2000.0f, "2k" }, { 8000.0f, "8k" }, { 20000.0f, "20k" } }), 11,
         "HIGH BOOST FREQ (stufenlos) – 2–20 kHz. Für Sweeps im Build-up automatisieren.", 2);
    add ("highBoost", "BOOST", false, scale, 11, "HIGH BOOST – Höhen-Anhebung (Glocke).");
    add ("bandwidth", "BANDWIDTH", false, { { 0.0f, "SHARP" }, { 1.0f, "BROAD" } }, 11,
         "BANDWIDTH – Breite der Höhen-Glocke: SHARP = gezielt, BROAD = seidig und luftig.");
    add ("attenSel", "FREQ", true, sel ("attenSel"), selCount ("attenSel"),
         "HIGH ATTEN FREQ – Eckfrequenz der Höhen-Absenkung (5/10/20 kHz).", 1);
    add ("attenHz", "FREQ", false, at ("attenHz", { { 3000.0f, "3k" }, { 9000.0f, "9k" }, { 20000.0f, "20k" } }), 11,
         "HIGH ATTEN FREQ (stufenlos) – 3–20 kHz.", 2);
    add ("highAtten", "ATTEN", false, scale, 11,
         "HIGH ATTEN – sanfte Höhen-Absenkung. Mit HIGH BOOST kombiniert = Glanz ohne Härte.");
    add ("midLowFreq", "FREQ", true, sel ("midLowFreq"), selCount ("midLowFreq"),
         "LOW PEAK FREQ – 200 Hz bis 1 kHz.", 1);
    add ("midLowHz", "FREQ", false, at ("midLowHz", { { 150.0f, "150" }, { 450.0f, "450" }, { 1500.0f, "1.5k" } }), 11,
         "LOW PEAK FREQ (stufenlos) – 150 Hz bis 1,5 kHz.", 2);
    add ("midLowBoost", "BOOST", false, scale, 11, "LOW PEAK – breite Anhebung für Körper und Wärme (bis +10 dB).");
    // DIP hat 11 Stufen: nur 200 / 700 / 1.5k / 3k / 7k beschriften (die exakte Stufe steht darunter)
    auto dipMarks = [&] { auto m = sel ("dipFreq"); for (size_t i = 0; i < m.size(); ++i) if (i != 0 && i != 3 && i != 5 && i != 7 && i != 10) m[i].text = {}; return m; };
    add ("dipFreq", "FREQ", true, dipMarks(), selCount ("dipFreq"),
         "DIP FREQ – 200 Hz bis 7 kHz: 300 = Mulm, 500 = Pappe, 3k = Härte.", 1);
    add ("dipHz", "FREQ", false, at ("dipHz", { { 150.0f, "150" }, { 1000.0f, "1k" }, { 8000.0f, "8k" } }), 11,
         "DIP FREQ (stufenlos) – 150 Hz bis 8 kHz.", 2);
    add ("dip", "CUT", false, scale, 11, "DIP – Mitten-Absenkung (bis -10 dB).");
    add ("midHighFreq", "FREQ", true, sel ("midHighFreq"), selCount ("midHighFreq"),
         "HIGH PEAK FREQ – 1,5 bis 5 kHz.", 1);
    add ("midHighHz", "FREQ", false, at ("midHighHz", { { 1000.0f, "1k" }, { 3000.0f, "3k" }, { 8000.0f, "8k" } }), 11,
         "HIGH PEAK FREQ (stufenlos) – 1 bis 8 kHz.", 2);
    add ("midHighBoost", "BOOST", false, scale, 11, "HIGH PEAK – Präsenz: Vocals nach vorn, Leads setzen sich durch.");
    add ("hpf", "HIGH-PASS", false, at ("hpf", { { 10.0f, "OFF" }, { 100.0f, "100" }, { 1000.0f, "1k" } }), 11,
         "HIGH-PASS 12 dB/Okt. – ganz links = aus. 20–40 Hz gegen Rumpeln, für Build-ups bis 600 Hz automatisieren.");
    add ("lpf", "LOW-PASS", false, at ("lpf", { { 1000.0f, "1k" }, { 6000.0f, "6k" }, { 22000.0f, "OFF" } }), 11,
         "LOW-PASS 12 dB/Okt. – ganz rechts = aus. Für Telefon/Lo-Fi oder Filterfahrten.");
    add ("input", "INPUT", false, at ("input", { { -12.0f, "-12" }, { 0.0f, "0" }, { 12.0f, "+12" } }), 9,
         "INPUT – Pegel in EQ und Röhre: mehr = mehr Sättigung. Mit OUTPUT ausgleichen.");
    add ("drive", "DRIVE", false, scale, 11,
         "TUBE DRIVE – Röhren-/Übertrager-Sättigung (vor allem 2. Harmonische, der Bass sättigt zuerst).");
    add ("mix", "MIX", false, at ("mix", { { 0.0f, "0" }, { 0.5f, "50" }, { 1.0f, "100" } }), 11,
         "MIX – parallele Mischung trocken/bearbeitet (laufzeitkorrigiert, keine Kammfilter).");
    add ("output", "OUTPUT", false, at ("output", { { -12.0f, "-12" }, { 0.0f, "0" }, { 12.0f, "+12" } }), 9,
         "OUTPUT – Ausgangspegel.");

    // Schalter
    for (auto* b : { &eqpButton, &meqButton, &analogButton, &freeButton, &autoGainButton, &deltaButton, &analyzerButton })
    {
        b->setClickingTogglesState (true);
        content.addAndMakeVisible (*b);
    }
    eqpAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "eqpOn", eqpButton);
    meqAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "meqOn", meqButton);
    analogAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "analog", analogButton);
    autoGainAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "autoGain", autoGainButton);
    deltaAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "delta", deltaButton);
    freeButton.setToggleState (proc.apvts.getRawParameterValue ("freeFreq")->load() > 0.5f, juce::dontSendNotification);
    freeButton.onClick = [this] { proc.setFreeFrequencies (freeButton.getToggleState()); };
    analyzerButton.setToggleState (proc.showAnalyzer, juce::dontSendNotification);
    analyzerButton.onClick = [this]
    {
        proc.showAnalyzer = analyzerButton.getToggleState();
        curve.showSpectrum = proc.showAnalyzer;
        proc.analyzerEnabled = proc.showAnalyzer;
    };
    curve.showSpectrum = proc.showAnalyzer;
    proc.analyzerEnabled = proc.showAnalyzer;

    setHelp (eqpButton, "PROGRAM EQ IN – Bass- und Höhen-Sektion an/aus (weich überblendet, kein Knacksen).");
    setHelp (meqButton, "MID EQ IN – Mitten-Sektion an/aus.");
    setHelp (analogButton, "ANALOG – Röhre & Übertrager. Aus = komplett sauberer, rein passiver EQ.");
    setHelp (freeButton, "FREE FREQ – stufenlose Frequenzen statt Raster: für Feintuning und Sweeps per Automation. Umschalten ändert den Klang nicht.");
    setHelp (autoGainButton, "AUTO GAIN – gleicht die Lautheit der EQ-Kurve aus (aus der Kurve berechnet, pumpt nicht) → fairer Vergleich.");
    setHelp (deltaButton, "DELTA – nur hören, was EQ und Röhre verändern. Zum Finden von Problemfrequenzen.");
    setHelp (analyzerButton, "ANALYZER – Spektrum des Ausgangs hinter der Kurve (rosa gewichtet).");
    setHelp (vu, "VU-Meter – 0 VU = -18 dBFS (RMS, 300 ms). PEAK leuchtet ab -0,3 dBFS.");
    setHelp (curve, "KURVE");

    modeBox.addItemList ({ "Stereo", "Mid", "Side" }, 1);
    content.addAndMakeVisible (modeBox);
    modeAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "mode", modeBox);
    setHelp (modeBox, "MODE – Stereo, nur Mitte (Kick/Bass/Lead-Vocal) oder nur Seiten (Breite; mit HIGH-PASS = Mono-Bass).");

    // Presets
    presetButton.getProperties().set ("combo", true);
    presetButton.onClick = [this] { showPresetMenu(); };
    prevPreset.onClick = [this] { stepPreset (-1); };
    nextPreset.onClick = [this] { stepPreset (1); };
    saveButton.onClick = [this] { savePresetDialog(); };
    setHelp (presetButton, "PRESETS nach Einsatzzweck (Drums, Bass, Vocals, Synths, Master, FX, Mid/Side). Menü: speichern, löschen, kopieren/einfügen. * = verändert.");
    setHelp (prevPreset, "Vorheriges Preset.");
    setHelp (nextPreset, "Nächstes Preset.");
    setHelp (saveButton, "Aktuelle Einstellung als eigenes Preset speichern.");

    // A/B, Undo
    aButton.onClick = [this] { if (proc.abSlot() != 0) proc.switchAB(); };
    bButton.onClick = [this] { if (proc.abSlot() != 1) proc.switchAB(); };
    copyButton.onClick = [this] { proc.copyToOtherSlot(); };
    undoButton.onClick = [this] { proc.apvts.copyState(); proc.undoManager.undo(); };
    redoButton.onClick = [this] { proc.undoManager.redo(); };
    helpButton.onClick = [this] { overlay.setVisible (! overlay.isVisible()); overlay.toFront (false); };
    helpButton.setComponentID ("helpButton");
    setHelp (aButton, "A/B – Einstellung A. Klick auf B wechselt (beide Seiten werden im Projekt gespeichert).");
    setHelp (bButton, "A/B – Einstellung B.");
    setHelp (copyButton, "Kopiert die aktuelle Einstellung auf die andere A/B-Seite.");
    setHelp (undoButton, "Rückgängig – jede Reglerbewegung, jeder Preset-Wechsel.");
    setHelp (redoButton, "Wiederholen.");
    setHelp (helpButton, "Kurzanleitung: Rezepte, Bedienung, Tipps für FL Studio.");

    for (auto* c : { (juce::Component*) &presetButton, (juce::Component*) &prevPreset, (juce::Component*) &nextPreset,
                     (juce::Component*) &saveButton, (juce::Component*) &aButton, (juce::Component*) &bButton,
                     (juce::Component*) &copyButton, (juce::Component*) &undoButton, (juce::Component*) &redoButton,
                     (juce::Component*) &helpButton })
        content.addAndMakeVisible (c);

    content.addChildComponent (overlay);

    setResizable (true, true);
    setResizeLimits (baseWidth * 6 / 10, baseHeight * 6 / 10, baseWidth * 2, baseHeight * 2);
    getConstrainer()->setFixedAspectRatio ((double) baseWidth / baseHeight);
    const float scale0 = juce::jlimit (0.6f, 2.0f, proc.uiScale);
    setSize (juce::roundToInt (baseWidth * scale0), juce::roundToInt (baseHeight * scale0));
    refreshUi();
    startTimerHz (30);
}

PassiveFXAudioProcessorEditor::~PassiveFXAudioProcessorEditor()
{
    stopTimer();
    proc.analyzerEnabled = false;
    content.removeMouseListener (this);
    setLookAndFeel (nullptr);
}

void PassiveFXAudioProcessorEditor::setHelp (juce::Component& c, const char* text)
{
    c.getProperties().set ("help", u8 (text));
}

PassiveFXAudioProcessorEditor::Control& PassiveFXAudioProcessorEditor::add (const juce::String& id, const juce::String& title, bool selector,
                                                                            std::vector<Dial::Mark> marks, int ticks, const char* help, int freeMode)
{
    auto c = std::make_unique<Control>();
    c->id = id;
    c->title = title;
    c->freeMode = freeMode;
    c->dial = std::make_unique<Dial> (selector, std::move (marks), ticks);
    content.addChildComponent (*c->dial);
    c->dial->setVisible (freeMode == 0);
    c->attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, id, *c->dial);
    if (auto* param = proc.apvts.getParameter (id))
        c->dial->setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));
    setHelp (*c->dial, help);
    auto* raw = c.get();
    c->dial->onRightClick = [this, raw] { showDialMenu (*raw); };
    controls.push_back (std::move (c));
    return *controls.back();
}

juce::String PassiveFXAudioProcessorEditor::readout (const Control& c) const
{
    const float v = (float) c.dial->getValue();
    if (c.dial->selector)
    {
        const auto list = stepList (c.id);
        return list.empty() ? juce::String() : freqText (list[(size_t) juce::jlimit (0, (int) list.size() - 1, juce::roundToInt (v))]);
    }
    auto db = [] (double x, bool cut)
    {
        const auto t = juce::String (std::abs (x), 1);
        return (t == "0.0" ? juce::String() : juce::String (cut ? "-" : "+")) + t + " dB";
    };
    if (c.id == "lowBoost") return db (lowBoostMaxDb * v / 10.0, false);
    if (c.id == "lowAtten") return db (lowAttenMaxDb * v / 10.0, true);
    if (c.id == "highBoost") return db (highBoostMaxDb * v / 10.0, false);
    if (c.id == "highAtten") return db (highAttenMaxDb * v / 10.0, true);
    if (c.id == "midLowBoost" || c.id == "midHighBoost") return db (midMaxDb * v / 10.0, false);
    if (c.id == "dip") return db (midMaxDb * v / 10.0, true);
    if (c.id == "bandwidth") return "Q " + juce::String (bandwidthToQ (v), 2);
    if (auto* p = proc.apvts.getParameter (c.id)) return p->getCurrentValueAsText();
    return {};
}

void PassiveFXAudioProcessorEditor::mouseDown (const juce::MouseEvent&)
{
    proc.apvts.copyState();                 // offene Änderungen in den vorigen Undo-Schritt schreiben
    proc.undoManager.beginNewTransaction();
}

void PassiveFXAudioProcessorEditor::mouseUp (const juce::MouseEvent&)
{
    proc.apvts.copyState();
}

void PassiveFXAudioProcessorEditor::showDialMenu (Control& c)
{
    auto* p = proc.apvts.getParameter (c.id);
    if (p == nullptr) return;
    juce::PopupMenu m;
    m.addSectionHeader (p->getName (60) + ":  " + p->getCurrentValueAsText());
    m.addItem (1, u8 ("Auf Standard zurücksetzen"));
    m.addItem (2, u8 ("Wert eingeben …"));
    if (auto* ch = dynamic_cast<juce::AudioParameterChoice*> (p))
    {
        m.addSeparator();
        for (int i = 0; i < ch->choices.size(); ++i) m.addItem (100 + i, ch->choices[i], true, ch->getIndex() == i);
    }
    m.addSeparator();
    m.addItem (3, u8 ("Automation in FL Studio – so geht's"));
    juce::Component::SafePointer<PassiveFXAudioProcessorEditor> safe (this);
    const auto id = c.id;
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (c.dial.get()), [safe, id] (int r)
    {
        if (safe == nullptr || r == 0) return;
        auto& pr = safe->proc;
        auto* prm = pr.apvts.getParameter (id);
        pr.undoManager.beginNewTransaction();
        if (r == 1) pr.setParam (id, prm->convertFrom0to1 (prm->getDefaultValue()));
        else if (r == 2) safe->enterValue (id);
        else if (r == 3) { safe->overlay.setVisible (true); safe->overlay.toFront (false); }
        else if (r >= 100) pr.setParam (id, (float) (r - 100));
    });
}

void PassiveFXAudioProcessorEditor::enterValue (const juce::String& id)
{
    auto* p = proc.apvts.getParameter (id);
    if (p == nullptr) return;
    auto* w = new juce::AlertWindow (p->getName (60), u8 ("Neuer Wert – z. B. 4.5  ·  +6 dB  ·  120 Hz  ·  2.5k  ·  35 %  ·  off"), juce::MessageBoxIconType::NoIcon);
    w->addTextEditor ("v", p->getCurrentValueAsText());
    w->addButton ("OK", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Abbrechen", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<PassiveFXAudioProcessorEditor> safe (this);
    w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, w, id] (int r)
    {
        if (r != 1 || safe == nullptr) return;
        auto* prm = safe->proc.apvts.getParameter (id);
        float v = 0.0f;
        if (prm != nullptr && parseValue (id, *prm, w->getTextEditorContents ("v"), v))
        {
            safe->proc.undoManager.beginNewTransaction();
            safe->proc.setParam (id, v);
        }
    }), true);
}

void PassiveFXAudioProcessorEditor::stepPreset (int delta)
{
    const auto& fp = PassiveFXAudioProcessor::factoryPresets();
    const auto user = proc.userPresets();
    const int total = (int) fp.size() + user.size();
    int pos = proc.getCurrentProgram();
    if (proc.isUserPresetActive())
        for (int j = 0; j < user.size(); ++j)
            if (user[j].getFileNameWithoutExtension() == juce::File::createLegalFileName (proc.currentPresetName)) pos = (int) fp.size() + j;
    const int next = ((pos + delta) % total + total) % total;
    if (next < (int) fp.size()) proc.loadFactoryPreset (next);
    else proc.loadUserPreset (user[next - (int) fp.size()]);
}

void PassiveFXAudioProcessorEditor::showPresetMenu()
{
    const auto& fp = PassiveFXAudioProcessor::factoryPresets();
    const bool user = proc.isUserPresetActive();
    const int cur = proc.getCurrentProgram();
    juce::PopupMenu m;
    juce::StringArray cats;
    for (auto& p : fp) if (juce::String (p.category) != "Init") cats.addIfNotAlreadyThere (p.category);
    m.addItem (1000, "Flat (Init)", true, ! user && cur == 0);
    for (auto& cat : cats)
    {
        juce::PopupMenu sub;
        bool any = false;
        for (int i = 0; i < (int) fp.size(); ++i)
            if (cat == fp[(size_t) i].category)
            {
                const bool t = ! user && cur == i;
                any |= t;
                sub.addItem (1000 + i, fp[(size_t) i].name, true, t);
            }
        m.addSubMenu (cat, sub, true, nullptr, any);
    }
    const auto files = proc.userPresets();
    juce::PopupMenu u;
    bool anyUser = false;
    for (int j = 0; j < files.size(); ++j)
    {
        const bool t = user && files[j].getFileNameWithoutExtension() == juce::File::createLegalFileName (proc.currentPresetName);
        anyUser |= t;
        u.addItem (2000 + j, files[j].getFileNameWithoutExtension(), true, t);
    }
    if (files.isEmpty()) u.addItem (-1, u8 ("(noch keine – mit SAVE anlegen)"), false);
    m.addSubMenu ("User", u, true, nullptr, anyUser);
    m.addSeparator();
    m.addItem (1, u8 ("Preset speichern …"));
    m.addItem (2, u8 ("Eigenes Preset löschen"), user);
    m.addItem (3, u8 ("Preset-Ordner öffnen"));
    m.addSeparator();
    m.addItem (4, u8 ("Einstellungen kopieren (in andere Instanz einfügen)"));
    m.addItem (5, u8 ("Einstellungen einfügen"), juce::SystemClipboard::getTextFromClipboard().contains ("PassiveFX"));

    juce::Component::SafePointer<PassiveFXAudioProcessorEditor> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&presetButton), [safe, files] (int r)
    {
        if (safe == nullptr || r == 0) return;
        auto& pr = safe->proc;
        if (r >= 2000 && r - 2000 < files.size()) pr.loadUserPreset (files[r - 2000]);
        else if (r >= 1000) pr.loadFactoryPreset (r - 1000);
        else if (r == 1) safe->savePresetDialog();
        else if (r == 2)
        {
            const auto file = PassiveFXAudioProcessor::userPresetFolder().getChildFile (juce::File::createLegalFileName (pr.currentPresetName) + ".pfxpreset");
            juce::AlertWindow::showAsync (juce::MessageBoxOptions().withIconType (juce::MessageBoxIconType::QuestionIcon)
                                              .withTitle (u8 ("Preset löschen"))
                                              .withMessage (u8 ("„") + pr.currentPresetName + u8 ("“ wirklich löschen?"))
                                              .withButton (u8 ("Löschen")).withButton ("Abbrechen"),
                                          [file] (int res) { if (res == 1) file.deleteFile(); });
        }
        else if (r == 3)
        {
            auto dir = PassiveFXAudioProcessor::userPresetFolder();
            dir.createDirectory();
            dir.startAsProcess();
        }
        else if (r == 4) juce::SystemClipboard::copyTextToClipboard (pr.settingsAsText());
        else if (r == 5)
        {
            pr.undoManager.beginNewTransaction();
            pr.applySettingsText (juce::SystemClipboard::getTextFromClipboard());
        }
    });
}

void PassiveFXAudioProcessorEditor::savePresetDialog()
{
    auto* w = new juce::AlertWindow (u8 ("Preset speichern"), u8 ("Name (gleicher Name = überschreiben):"), juce::MessageBoxIconType::NoIcon);
    w->addTextEditor ("name", proc.isUserPresetActive() ? proc.currentPresetName : juce::String());
    w->addButton ("Speichern", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Abbrechen", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<PassiveFXAudioProcessorEditor> safe (this);
    w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, w] (int r)
    {
        if (r == 1 && safe != nullptr) safe->proc.saveUserPreset (w->getTextEditorContents ("name"));
    }), true);
}

void PassiveFXAudioProcessorEditor::updateHelp()
{
    auto* under = juce::Desktop::getInstance().getMainMouseSource().getComponentUnderMouse();
    juce::String text;
    bool inside = false;
    for (auto* c = under; c != nullptr; c = c->getParentComponent())
    {
        if (c == this) { inside = true; break; }
        if (text.isEmpty() && c->getProperties().contains ("help"))
            text = (c == &curve) ? curve.currentHelp() : c->getProperties()["help"].toString();
    }
    if (! inside || text.isEmpty())
    {
        const auto& fp = PassiveFXAudioProcessor::factoryPresets();
        const int cur = proc.getCurrentProgram();
        if (! proc.isUserPresetActive() && cur > 0 && cur < (int) fp.size())
            text = "Preset  " + juce::String (fp[(size_t) cur].name) + u8 ("  –  ") + u8 (fp[(size_t) cur].hint);
        else
            text = u8 ("Fahre mit der Maus über ein Element für eine Erklärung.  ? oben rechts = Kurzanleitung mit Rezepten und FL-Studio-Tipps.");
    }
    helpBar.setText (text);
}

void PassiveFXAudioProcessorEditor::timerCallback()
{
    refreshUi();
}

void PassiveFXAudioProcessorEditor::refreshUi()
{
    vu.tick();
    curve.updateSpectrum();
    bool changed = lastReadouts.size() != controls.size();
    lastReadouts.resize (controls.size());
    for (size_t i = 0; i < controls.size(); ++i)
    {
        const auto r = readout (*controls[i]);
        if (r != lastReadouts[i]) { lastReadouts[i] = r; changed = true; }
    }
    const bool free = proc.apvts.getRawParameterValue ("freeFreq")->load() > 0.5f;
    if (free != lastFree || changed)
    {
        lastFree = free;
        for (auto& c : controls) c->dial->setVisible (c->freeMode == 0 || (c->freeMode == 2) == free);
        changed = true;
    }
    freeButton.setToggleState (free, juce::dontSendNotification);
    aButton.setToggleState (proc.abSlot() == 0, juce::dontSendNotification);
    bButton.setToggleState (proc.abSlot() == 1, juce::dontSendNotification);
    copyButton.setButtonText (proc.abSlot() == 0 ? u8 ("A \xe2\x86\x92 B") : u8 ("B \xe2\x86\x92 A"));
    undoButton.setEnabled (proc.undoManager.canUndo());
    redoButton.setEnabled (proc.undoManager.canRedo());
    const auto name = (proc.currentPresetName.isEmpty() ? juce::String ("Flat") : proc.currentPresetName)
                      + (proc.isPresetModified() ? " *" : "");
    if (presetButton.getButtonText() != name) presetButton.setButtonText (name);
    const float ag = proc.autoGainShown.load();
    const auto agText = autoGainButton.getToggleState() ? "AUTO GAIN " + juce::String (ag > 0 ? "+" : "") + juce::String (ag, 1) : juce::String ("AUTO GAIN");
    if (autoGainButton.getButtonText() != agText) autoGainButton.setButtonText (agText);
    updateHelp();
    curve.repaint();
    if (changed) repaint();
}

void PassiveFXAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (Palette::bg);
    g.addTransform (content.getTransform());

    auto plate = juce::Rectangle<float> (6, 6, baseWidth - 12, baseHeight - 12);
    g.setGradientFill (juce::ColourGradient (Palette::panelTop, 0, plate.getY(), Palette::panelBot, 0, plate.getBottom(), false));
    g.fillRoundedRectangle (plate, 10.0f);
    for (int k = 0; k < 170; ++k)   // feine Bürstung
    {
        g.setColour (juce::Colours::white.withAlpha (k % 3 == 0 ? 0.015f : 0.008f));
        g.drawHorizontalLine (10 + k * 4, plate.getX(), plate.getRight());
    }
    for (auto pt : { juce::Point<float> (22, 22), juce::Point<float> ((float) baseWidth - 22, 22),
                     juce::Point<float> (22, (float) baseHeight - 22), juce::Point<float> ((float) baseWidth - 22, (float) baseHeight - 22) })
    {
        g.setColour (juce::Colour (0xff9aa3a8));
        g.fillEllipse (pt.x - 6, pt.y - 6, 12, 12);
        g.setColour (juce::Colour (0xff5a6266));
        g.drawLine (pt.x - 4, pt.y - 4, pt.x + 4, pt.y + 4, 1.5f);
    }

    g.setColour (Palette::cream);
    g.setFont (juce::FontOptions (25.0f, juce::Font::bold));
    g.drawText ("PASSIVE", 40, 10, 140, 40, juce::Justification::centredLeft);
    g.setColour (Palette::copper);
    g.drawText ("FX", 157, 10, 60, 40, juce::Justification::centredLeft);
    g.setColour (Palette::creamDim);
    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    g.drawText (u8 ("TUBE PROGRAM EQUALIZER  \xc2\xb7  v" JucePlugin_VersionString), 196, 14, 300, 36, juce::Justification::centredLeft);
    g.drawText ("MODE", 588, 55, 44, 24, juce::Justification::centredRight);

    for (const auto& pnl : panels)
    {
        auto r = pnl.area.toFloat();
        g.setColour (juce::Colours::black.withAlpha (0.18f));
        g.fillRoundedRectangle (r, 8.0f);
        g.setColour (Palette::cream.withAlpha (0.25f));
        g.drawRoundedRectangle (r.reduced (0.5f), 8.0f, 1.0f);
        g.setColour (Palette::copper);
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        g.drawText (pnl.title, pnl.area.reduced (12, 0).removeFromTop (24), juce::Justification::centredLeft);
    }

    // Untergruppen in MID EQ und FILTERS
    g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
    for (auto [x, t] : { std::pair<int, const char*> { 32, "LOW PEAK" }, { 262, "DIP" }, { 492, "HIGH PEAK" } })
    {
        g.setColour (Palette::teal.withAlpha (0.25f));
        g.drawHorizontalLine (467, (float) x + 6, (float) x + 70);
        g.drawHorizontalLine (467, (float) x + 152, (float) x + 216);
        g.setColour (Palette::teal.withAlpha (0.9f));
        g.drawText (t, x, 460, 222, 14, juce::Justification::centred);
    }
    g.setColour (Palette::creamDim);
    g.drawText ("12 dB / OCT", 730, 460, 252, 14, juce::Justification::centred);

    for (size_t i = 0; i < controls.size(); ++i)
    {
        const auto& c = *controls[i];
        if (! c.dial->isVisible()) continue;
        const auto b = c.dial->getBounds();
        g.setColour (Palette::cream);
        g.setFont (juce::FontOptions (11.5f, juce::Font::bold));
        g.drawText (c.title, b.getX() - 10, b.getY() - 14, b.getWidth() + 20, 14, juce::Justification::centred);
        {
            g.setColour (Palette::amber.withAlpha (0.9f));
            g.setFont (juce::FontOptions (11.0f));
            g.drawText (i < lastReadouts.size() ? lastReadouts[i] : juce::String(), b.getX() - 10, b.getBottom() - 6, b.getWidth() + 20, 14, juce::Justification::centred);
        }
    }
}

void PassiveFXAudioProcessorEditor::resized()
{
    const float scale = (float) getWidth() / baseWidth;
    content.setTransform (juce::AffineTransform::scale (scale));
    proc.uiScale = scale;

    // Kopfzeile
    prevPreset.setBounds (512, 16, 28, 28);
    presetButton.setBounds (544, 16, 270, 28);
    nextPreset.setBounds (818, 16, 28, 28);
    saveButton.setBounds (850, 16, 56, 28);
    aButton.setBounds (920, 16, 30, 28);
    bButton.setBounds (952, 16, 30, 28);
    copyButton.setBounds (986, 16, 64, 28);
    undoButton.setBounds (1062, 16, 56, 28);
    redoButton.setBounds (1120, 16, 56, 28);
    helpButton.setBounds (1180, 16, 28, 28);

    // Werkzeugleiste
    freeButton.setBounds (40, 55, 112, 24);
    autoGainButton.setBounds (158, 55, 150, 24);
    deltaButton.setBounds (314, 55, 90, 24);
    analyzerButton.setBounds (410, 55, 112, 24);
    modeBox.setBounds (638, 55, 100, 24);

    curve.setBounds (24, 86, baseWidth - 48, 160);

    panels.clear();
    auto place = [this] (const juce::String& id, int x, int y, int w, int h)
    {
        for (auto& c : controls) if (c->id == id) c->dial->setBounds (x, y, w, h);
    };
    auto place2 = [&] (const char* stepped, const char* free, int x, int y, int w, int h) { place (stepped, x, y, w, h); place (free, x, y, w, h); };

    // Reihe 1: Programm-EQ
    const int r1 = 294;
    panels.push_back ({ "LOW FREQUENCY", { 24, 254, 360, 174 } });
    place2 ("lowFreq", "lowHz", 28, r1, 120, 110); place ("lowBoost", 146, r1, 120, 110); place ("lowAtten", 262, r1, 120, 110);
    panels.push_back ({ "HIGH FREQUENCY BOOST", { 390, 254, 360, 174 } });
    place2 ("highFreq", "highHz", 394, r1, 120, 110); place ("highBoost", 512, r1, 120, 110); place ("bandwidth", 628, r1, 120, 110);
    panels.push_back ({ "HIGH ATTEN", { 756, 254, 232, 174 } });
    place2 ("attenSel", "attenHz", 760, r1, 116, 110); place ("highAtten", 870, r1, 116, 110);
    eqpButton.setBounds (264, 258, 114, 20);

    // Reihe 2: Mitten-EQ + Filter
    const int r2 = 490;
    panels.push_back ({ "MID EQ", { 24, 436, 694, 204 } });
    place2 ("midLowFreq", "midLowHz", 32, r2, 112, 110);   place ("midLowBoost", 142, r2, 112, 110);
    place2 ("dipFreq", "dipHz", 262, r2, 112, 110);        place ("dip", 372, r2, 112, 110);
    place2 ("midHighFreq", "midHighHz", 492, r2, 112, 110); place ("midHighBoost", 602, r2, 112, 110);
    meqButton.setBounds (604, 440, 108, 20);
    panels.push_back ({ "FILTERS", { 724, 436, 264, 204 } });
    place ("hpf", 734, r2, 120, 110); place ("lpf", 858, r2, 120, 110);

    // Röhre & Ausgang
    panels.push_back ({ "TUBE & OUTPUT", { 994, 254, 222, 386 } });
    analogButton.setBounds (1108, 258, 102, 20);
    vu.setBounds (1006, 284, 198, 92);
    place ("input", 998, 398, 108, 100); place ("drive", 1104, 398, 108, 100);
    place ("mix", 998, 524, 108, 100);   place ("output", 1104, 524, 108, 100);

    helpBar.setBounds (40, 648, baseWidth - 80, 32);
    overlay.setBounds (24, 54, baseWidth - 48, 586);
    repaint();
}
