#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "ParamDefs.h"

namespace ckt::ui
{
/** One glow colour: the accent, its lighter and darker ends, and a deep tint for fills. */
struct Theme
{
    juce::Colour acc, hi, lo, deep;
    juce::ColourGradient gradient (juce::Point<float> a, juce::Point<float> b) const { return juce::ColourGradient (lo, a, hi, b, false); }
};

namespace col
{
    const juce::Colour bg     { 15, 15, 18 };
    const juce::Colour panel  { 24, 24, 30 };
    const juce::Colour panel2 { 32, 32, 40 };
    const juce::Colour edge   { 39, 39, 49 };
    const juce::Colour text   { 237, 237, 242 };
    const juce::Colour dim    { 138, 138, 152 };
    const juce::Colour faint  { 86, 86, 100 };

    inline const Theme& violet() { static const Theme t { { 170, 92, 255 }, { 214, 170, 255 }, { 118, 46, 230 }, { 52, 26, 96 } }; return t; }
    inline const Theme& ice()    { static const Theme t { { 30, 210, 255 }, { 170, 240, 255 }, { 0, 140, 230 }, { 10, 52, 78 } }; return t; }
    inline const Theme& rose()   { static const Theme t { { 255, 58, 150 }, { 255, 160, 205 }, { 214, 20, 104 }, { 84, 16, 50 } }; return t; }

    /** Colours by effect: FILTER and PHASE glow cyan, ECHO and WASH violet, CRUSH and GATE rose. */
    inline const Theme& slot (int s)
    {
        switch (s) { case kFilter: case kPhase: return ice(); case kEcho: case kWash: return violet(); default: return rose(); }
    }
    /** Blend through the slot colours along the ring (0 = first slot, 1 = last). */
    juce::Colour ringBlend (const std::array<int, kNumSlots>& order, float t);
}

class CktLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    CktLookAndFeel();

    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool over, bool down) override;
    void drawTooltip (juce::Graphics&, const juce::String& text, int w, int h) override;
    juce::Rectangle<int> getTooltipBounds (const juce::String& text, juce::Point<int> pos, juce::Rectangle<int> parent) override;
    juce::Font getTextButtonFont (juce::TextButton&, int h) override;
    juce::Font getPopupMenuFont() override;
    void drawPopupMenuBackground (juce::Graphics&, int w, int h) override;

    enum class Weight { regular, medium, bold, extraBold, displayBlack, light };
    /** Inter (embedded) at a given point height, with optional letter spacing in points. */
    static juce::Font inter (Weight w, float size, float tracking = 0.0f);
    static juce::Typeface::Ptr typeface (Weight w);
};

/** Draws text with letter spacing, the way the headings in the design are set. */
void drawSpaced (juce::Graphics&, const juce::String& text, juce::Rectangle<float> r, const juce::Font& f,
                 juce::Justification j = juce::Justification::centredLeft);
/** Rounded panel in the CKT style. */
void drawPanel (juce::Graphics&, juce::Rectangle<float> r, const Theme* tint = nullptr, float radius = 9.0f);
/** A soft glow around a rounded rectangle. */
void drawGlow (juce::Graphics&, juce::Rectangle<float> r, juce::Colour c, float radius, float spread, float strength = 1.0f);
/** The CKT logo: the name in heavy italic, violet to rose, with a swoosh arrow. Drawn in a 210 x 60 box. */
void drawLogo (juce::Graphics&, juce::Rectangle<float> r, const juce::String& word);
/** The McEastlandAudio name (McEastland bold, Audio light, one word) with level bars on each side, centred on cx, in CKT's violet. */
void drawCompanyLogo (juce::Graphics&, float cx, float cy, float height);
} // namespace ckt::ui
