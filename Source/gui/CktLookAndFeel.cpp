#include "CktLookAndFeel.h"
#include "BinaryData.h"

namespace ckt::ui
{
juce::Colour col::ringBlend (const std::array<int, kNumSlots>& order, float t)
{
    t = juce::jlimit (0.0f, 1.0f, t) * (kNumSlots - 1);
    const int i = juce::jlimit (0, kNumSlots - 2, (int) t);
    return slot (order[(size_t) i]).acc.interpolatedWith (slot (order[(size_t) i + 1]).acc, t - (float) i);
}

CktLookAndFeel::CktLookAndFeel()
{
    if (auto tf = typeface (Weight::regular)) setDefaultSansSerifTypeface (tf);
    setColour (juce::ResizableWindow::backgroundColourId, col::bg);
    setColour (juce::Label::textColourId, col::text);
    setColour (juce::TextButton::buttonColourId, col::panel2);
    setColour (juce::TextButton::buttonOnColourId, col::violet().acc);
    setColour (juce::TextButton::textColourOffId, col::text.withAlpha (0.85f));
    setColour (juce::TextButton::textColourOnId, juce::Colours::white);
    setColour (juce::TooltipWindow::backgroundColourId, col::panel2);
    setColour (juce::TooltipWindow::textColourId, col::text);
    setColour (juce::PopupMenu::backgroundColourId, col::panel2);
    setColour (juce::PopupMenu::textColourId, col::text);
    setColour (juce::PopupMenu::headerTextColourId, col::violet().hi);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, col::violet().lo);
    setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
    setColour (juce::AlertWindow::backgroundColourId, col::panel);
    setColour (juce::AlertWindow::textColourId, col::text);
    setColour (juce::AlertWindow::outlineColourId, col::violet().acc);
    setColour (juce::TextEditor::backgroundColourId, col::bg);
    setColour (juce::TextEditor::textColourId, col::text);
    setColour (juce::TextEditor::outlineColourId, col::edge);
    setColour (juce::TextEditor::focusedOutlineColourId, col::violet().acc);
    setColour (juce::CaretComponent::caretColourId, col::violet().hi);
}

juce::Typeface::Ptr CktLookAndFeel::typeface (Weight w)
{
    static juce::Typeface::Ptr faces[6];
    auto& f = faces[(int) w];
    if (f == nullptr)
    {
        switch (w)
        {
            case Weight::regular:      f = juce::Typeface::createSystemTypefaceFor (BinaryData::InterRegular_otf, BinaryData::InterRegular_otfSize); break;
            case Weight::medium:       f = juce::Typeface::createSystemTypefaceFor (BinaryData::InterMedium_otf, BinaryData::InterMedium_otfSize); break;
            case Weight::bold:         f = juce::Typeface::createSystemTypefaceFor (BinaryData::InterBold_otf, BinaryData::InterBold_otfSize); break;
            case Weight::extraBold:    f = juce::Typeface::createSystemTypefaceFor (BinaryData::InterExtraBold_otf, BinaryData::InterExtraBold_otfSize); break;
            case Weight::displayBlack: f = juce::Typeface::createSystemTypefaceFor (BinaryData::InterDisplayBlack_otf, BinaryData::InterDisplayBlack_otfSize); break;
            case Weight::light:        f = juce::Typeface::createSystemTypefaceFor (BinaryData::InterLight_otf, BinaryData::InterLight_otfSize); break;
        }
    }
    return f;
}

juce::Font CktLookAndFeel::inter (Weight w, float size, float tracking)
{
    auto tf = typeface (w);
    auto o = tf != nullptr ? juce::FontOptions (tf) : juce::FontOptions();
    o = o.withPointHeight (size);
    if (tracking != 0.0f) o = o.withKerningFactor (tracking / size);
    return juce::Font (o);
}

void drawSpaced (juce::Graphics& g, const juce::String& text, juce::Rectangle<float> r, const juce::Font& f, juce::Justification j)
{
    g.setFont (f);
    g.drawText (text, r, j, false);
}

void drawGlow (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c, float radius, float spread, float strength)
{
    for (int i = 6; i >= 1; --i)
    {
        const float k = (float) i / 6.0f;
        g.setColour (c.withAlpha (0.035f * strength * (1.0f - k * 0.6f)));
        g.fillRoundedRectangle (r.expanded (spread * k), radius + spread * k);
    }
}

void drawPanel (juce::Graphics& g, juce::Rectangle<float> r, const Theme* tint, float radius)
{
    if (tint != nullptr)
    {
        juce::ColourGradient gr (tint->deep.withAlpha (0.55f), r.getX(), r.getY(), col::panel, r.getX(), r.getBottom(), false);
        g.setGradientFill (gr);
    }
    else g.setColour (col::panel);
    g.fillRoundedRectangle (r, radius);
    g.setColour (tint != nullptr ? tint->acc.withAlpha (0.45f) : col::edge);
    g.drawRoundedRectangle (r.reduced (0.5f), radius, 1.0f);
}

void CktLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s)
{
    const auto acc = s.findColour (juce::Slider::rotarySliderFillColourId);
    const auto lo  = s.findColour (juce::Slider::rotarySliderOutlineColourId);
    const auto hi  = s.findColour (juce::Slider::thumbColourId);
    auto b = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (2.0f);
    const float r = std::min (b.getWidth(), b.getHeight()) * 0.5f;
    const auto c = b.getCentre();
    const float track = std::max (2.5f, r * 0.12f);
    const float angle = a0 + pos * (a1 - a0);
    const float ar = r - track * 0.5f;

    juce::Path bgArc;
    bgArc.addCentredArc (c.x, c.y, ar, ar, 0.0f, a0, a1, true);
    g.setColour (col::edge.brighter (0.15f));
    g.strokePath (bgArc, juce::PathStrokeType (track, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    const bool bipolar = s.getMinimum() < 0.0 && s.getMaximum() > 0.0 && std::abs (s.getMinimum() + s.getMaximum()) < 1.0e-3;
    const float from = bipolar ? (a0 + a1) * 0.5f : a0;
    if (std::abs (angle - from) > 0.01f)
    {
        juce::Path val;
        val.addCentredArc (c.x, c.y, ar, ar, 0.0f, std::min (from, angle), std::max (from, angle), true);
        juce::ColourGradient gr (lo, c.x - r, c.y + r, hi, c.x + r, c.y - r, false);
        g.setGradientFill (gr);
        g.strokePath (val, juce::PathStrokeType (track, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (acc.withAlpha (0.18f));
        g.strokePath (val, juce::PathStrokeType (track * 2.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    const float br = r - track * 2.2f;
    juce::ColourGradient body (juce::Colour (48, 48, 58), c.x, c.y - br, juce::Colour (16, 16, 20), c.x, c.y + br, false);
    g.setGradientFill (body);
    g.fillEllipse (c.x - br, c.y - br, br * 2.0f, br * 2.0f);
    g.setColour (juce::Colour (60, 60, 72));
    g.drawEllipse (c.x - br, c.y - br, br * 2.0f, br * 2.0f, 1.0f);

    juce::Path ptr;
    ptr.startNewSubPath (0.0f, -br * 0.38f);
    ptr.lineTo (0.0f, -br * 0.84f);
    g.setColour (s.isMouseOverOrDragging() ? hi : col::text);
    g.strokePath (ptr, juce::PathStrokeType (std::max (1.8f, br * 0.11f), juce::PathStrokeType::curved, juce::PathStrokeType::rounded),
                  juce::AffineTransform::rotation (angle).translated (c.x, c.y));
}

void CktLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour& base, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    const bool on = b.getToggleState();
    const auto accent = b.findColour (juce::TextButton::buttonOnColourId);
    if (on)
    {
        juce::ColourGradient gr (accent.brighter (0.25f), r.getX(), r.getY(), accent.darker (0.25f), r.getX(), r.getBottom(), false);
        g.setGradientFill (gr);
    }
    else g.setColour (over ? base.brighter (0.12f) : base);
    if (down) g.setColour (accent.darker (0.3f));
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (on ? accent.brighter (0.4f) : col::edge.brighter (0.2f));
    g.drawRoundedRectangle (r, 5.0f, 1.0f);
}

void CktLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool)
{
    g.setFont (getTextButtonFont (b, b.getHeight()));
    g.setColour (b.findColour (b.getToggleState() ? juce::TextButton::textColourOnId : juce::TextButton::textColourOffId)
                  .withMultipliedAlpha (b.isEnabled() ? 1.0f : 0.4f));
    g.drawFittedText (b.getButtonText(), b.getLocalBounds().reduced (3, 1), juce::Justification::centred, 1, 0.8f);
}

juce::Font CktLookAndFeel::getTextButtonFont (juce::TextButton&, int h)
{
    return inter (Weight::bold, std::min (13.0f, (float) h * 0.42f));
}

juce::Font CktLookAndFeel::getPopupMenuFont() { return inter (Weight::medium, 11.0f); }

void CktLookAndFeel::drawPopupMenuBackground (juce::Graphics& g, int w, int h)
{
    g.fillAll (col::panel2);
    g.setColour (col::violet().acc.withAlpha (0.5f));
    g.drawRect (0, 0, w, h, 1);
}

juce::Rectangle<int> CktLookAndFeel::getTooltipBounds (const juce::String& text, juce::Point<int> pos, juce::Rectangle<int> parent)
{
    juce::AttributedString s; s.append (text, inter (Weight::regular, 10.5f), col::text);
    juce::TextLayout tl; tl.createLayoutWithBalancedLineLengths (s, 280.0f);
    const int w = (int) tl.getWidth() + 20, h = (int) tl.getHeight() + 14;
    return juce::Rectangle<int> (pos.x > parent.getCentreX() ? pos.x - (w + 12) : pos.x + 12,
                                 pos.y > parent.getCentreY() ? pos.y - (h + 6) : pos.y + 18, w, h).constrainedWithin (parent);
}

void CktLookAndFeel::drawTooltip (juce::Graphics& g, const juce::String& text, int w, int h)
{
    auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h);
    g.setColour (col::panel2); g.fillRoundedRectangle (r, 6.0f);
    g.setColour (col::violet().acc.withAlpha (0.6f)); g.drawRoundedRectangle (r.reduced (0.5f), 6.0f, 1.0f);
    juce::AttributedString s; s.append (text, inter (Weight::regular, 10.5f), col::text);
    juce::TextLayout tl; tl.createLayoutWithBalancedLineLengths (s, 280.0f);
    tl.draw (g, r.reduced (10.0f, 7.0f));
}
void drawLogo (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& word)
{
    // the plugin name in heavy italic, violet to rose, with a swoosh arrow running under it
    juce::GlyphArrangement ga;
    const auto f = CktLookAndFeel::inter (CktLookAndFeel::Weight::displayBlack, 44.0f, 1.0f);
    ga.addLineOfText (f, word, 0.0f, 0.0f);
    juce::Path text;
    ga.createPath (text);
    const auto b = text.getBounds();
    text.applyTransform (juce::AffineTransform::translation (-b.getX(), -b.getY())
                            .sheared (-0.18f, 0.0f)
                            .translated (r.getX() + 10.0f, r.getY() + 8.0f));
    const auto tb = text.getBounds();

    juce::Path swoosh;
    swoosh.startNewSubPath (r.getX(), tb.getBottom() + 8.0f);
    swoosh.cubicTo (r.getX() + 60.0f, tb.getBottom() + 14.0f, tb.getRight() + 10.0f, tb.getBottom() + 6.0f, tb.getRight() + 52.0f, tb.getY() + 6.0f);
    const auto tip = swoosh.getCurrentPosition();
    juce::ColourGradient sg (col::ice().acc.withAlpha (0.2f), r.getX(), 0, col::rose().acc, tip.x, 0, false);
    sg.addColour (0.5, col::violet().acc);
    g.setGradientFill (sg);
    g.strokePath (swoosh, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    juce::Path head;
    head.addTriangle (tip.x + 6.0f, tip.y - 6.0f, tip.x - 9.0f, tip.y - 3.0f, tip.x - 1.0f, tip.y + 9.0f);
    g.setColour (col::rose().acc);
    g.fillPath (head);

    for (int i = 3; i > 0; --i)
    {
        g.setColour (col::violet().acc.withAlpha (0.07f));
        g.strokePath (text, juce::PathStrokeType ((float) i * 3.0f));
    }
    juce::ColourGradient tg (col::violet().hi, tb.getX(), tb.getY(), col::rose().acc, tb.getRight(), tb.getBottom(), false);
    tg.addColour (0.55, col::violet().acc);
    g.setGradientFill (tg);
    g.fillPath (text);
}


void drawCompanyLogo (juce::Graphics& g, float cx, float cy, float h)
{
    // logo C: McEastland bold + Audio light, one word, one-colour level bars on each side that shrink outward
    using W = CktLookAndFeel::Weight;
    const auto fb = CktLookAndFeel::inter (W::extraBold, h * 1.38f), fl = CktLookAndFeel::inter (W::light, h * 1.38f);
    const float w1 = juce::GlyphArrangement::getStringWidth (fb, "McEastland");
    const float w2 = juce::GlyphArrangement::getStringWidth (fl, "Audio");
    const float tw = w1 + w2, x = cx - tw * 0.5f;
    const float base = cy + fb.getAscent() * 0.36f;
    g.setFont (fb); g.setColour (col::text);
    g.drawSingleLineText ("McEastland", juce::roundToInt (x), juce::roundToInt (base));
    g.setFont (fl); g.setColour (col::violet().hi.withAlpha (0.85f));
    g.drawSingleLineText ("Audio", juce::roundToInt (x + w1), juce::roundToInt (base));

    static const float heights[] = { 1.0f, 0.8f, 0.66f, 0.92f, 0.55f, 0.7f, 0.42f };   // nearest the word first
    const float bw = h * 0.22f, gap = h * 0.2f, pad = h * 0.55f, mh = h * 1.15f;
    const auto edge = col::violet().lo, mid = col::violet().hi;
    for (int side = -1; side <= 1; side += 2)
        for (int i = 0; i < 7; ++i)
        {
            const float hh = heights[i] * mh * (1.0f - 0.06f * (float) i);
            const float xc = side < 0 ? cx - tw * 0.5f - pad - (float) i * (bw + gap) - bw * 0.5f
                                      : cx + tw * 0.5f + pad + (float) i * (bw + gap) + bw * 0.5f;
            const float alpha = 1.0f - 0.1f * (float) i;
            juce::ColourGradient gr (edge.withAlpha (alpha), xc, cy - hh * 0.5f, edge.withAlpha (alpha), xc, cy + hh * 0.5f, false);
            gr.addColour (0.5, mid.withAlpha (alpha));
            g.setGradientFill (gr);
            g.fillRect (xc - bw * 0.5f, cy - hh * 0.5f, bw, hh);
        }
}
} // namespace ckt::ui
