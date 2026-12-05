#include "Widgets.h"
#include "../PluginProcessor.h"

namespace ckt::ui
{
const ParamDef& def (const std::string& id)
{
    if (auto* d = findDef (id)) return *d;
    static ParamDef none;
    return none;
}

void styleButton (juce::Button& b, const Theme& t)
{
    b.setColour (juce::TextButton::buttonOnColourId, t.acc);
    b.setColour (juce::TextButton::buttonColourId, col::panel2);
    b.setColour (juce::TextButton::textColourOnId, juce::Colours::white);
    b.setColour (juce::TextButton::textColourOffId, col::text.withAlpha (0.8f));
}

// ============================================================================ MIDI learn
void showMidiMenu (juce::Component& from, const std::string& paramId)
{
    auto* ed = from.findParentComponentOfClass<juce::AudioProcessorEditor>();
    auto* proc = ed != nullptr ? dynamic_cast<CktAudioProcessor*> (ed->getAudioProcessor()) : nullptr;
    if (proc == nullptr || findDef (paramId) == nullptr) return;

    const auto mapped = proc->midiLabel (paramId);
    const bool learning = proc->learningParam() == paramId;
    juce::PopupMenu m;
    m.addSectionHeader (juce::String (def (paramId).name));
    if (learning) m.addItem (3, "Cancel MIDI learn");
    else          m.addItem (1, mapped.isEmpty() ? "MIDI Learn" : "MIDI Learn again");
    if (mapped.isNotEmpty()) m.addItem (2, "Forget MIDI (" + mapped + ")");
    for (int k = 0; k < kNumPads; ++k)
        if (paramId == std::string ("pad_") + padKey (k))
            m.addItem (-1, "Also plays from MIDI note " + juce::MidiMessage::getMidiNoteName (CktAudioProcessor::padNoteBase + k, true, true, 3), false, false);
    if (CktAudioProcessor::canAssignToMacro (paramId))
    {
        const int now = proc->macroOf (paramId);
        m.addSeparator();
        for (int k = 0; k < kNumMacros; ++k)
        {
            const bool full = (int) proc->macroTargets (k).size() >= kMacroSlots && now != k;
            m.addItem (10 + k, "Assign to Macro " + juce::String (k + 1) + (full ? " (full)" : ""), ! full, now == k);
        }
        if (now >= 0) m.addItem (20, "Remove from Macro " + juce::String (now + 1));
    }

    juce::Component::SafePointer<juce::AudioProcessorEditor> safe (ed);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&from), [safe, proc, paramId] (int r)
    {
        if (safe == nullptr) return;
        if (r == 1) proc->startMidiLearn (paramId);
        else if (r == 2) proc->forgetMidi (paramId);
        else if (r == 3) proc->cancelMidiLearn();
        else if (r >= 10 && r < 10 + kNumMacros) proc->assignMacro (r - 10, paramId);
        else if (r == 20) proc->unassignMacro (paramId);
    });
}

void LearnSlider::mouseDown (const juce::MouseEvent& e)
{
    menuClick = e.mods.isPopupMenu();
    if (menuClick) { showMidiMenu (*this, learnId); return; }
    juce::Slider::mouseDown (e);
}
void LearnSlider::mouseUp (const juce::MouseEvent& e)
{
    if (menuClick) { menuClick = false; return; }
    juce::Slider::mouseUp (e);
}

void LearnButton::mouseDown (const juce::MouseEvent& e)
{
    menuClick = e.mods.isPopupMenu();
    if (menuClick) { showMidiMenu (*this, learnId); return; }
    juce::TextButton::mouseDown (e);
}
void LearnButton::mouseUp (const juce::MouseEvent& e)
{
    if (menuClick) { menuClick = false; return; }
    juce::TextButton::mouseUp (e);
}

// ============================================================================ Knob
Knob::Knob (APVTS& s, const std::string& paramId, const Theme& theme, juce::String t)
    : id (paramId), title (t.isNotEmpty() ? t : juce::String (def (paramId).name).toUpperCase()), param (s.getParameter (paramId)), state (s)
{
    slider.learnId = paramId;
    slider.setSliderStyle (juce::Slider::RotaryVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (juce::degreesToRadians (225.0f), juce::degreesToRadians (495.0f), true);
    slider.setMouseDragSensitivity (220);
    slider.setVelocityBasedMode (false);
    slider.onValueChange = [this] { repaint(); };
    addAndMakeVisible (slider);
    attach = std::make_unique<APVTS::SliderAttachment> (s, paramId, slider);
    slider.setDoubleClickReturnValue (true, def (paramId).def);
    setTheme (theme);
    setTooltip (def (paramId).tip);
    slider.setTooltip (def (paramId).tip);
    startTimerHz (15);
}

void Knob::setTheme (const Theme& t)
{
    slider.setColour (juce::Slider::rotarySliderFillColourId, t.acc);
    slider.setColour (juce::Slider::rotarySliderOutlineColourId, t.lo);
    slider.setColour (juce::Slider::thumbColourId, t.hi);
    repaint();
}

void Knob::resized()
{
    auto r = getLocalBounds();
    if (showTitle) r.removeFromTop (titleH);
    if (showValue) r.removeFromBottom (valueH);
    const int s = std::min (r.getWidth(), r.getHeight());
    slider.setBounds (r.withSizeKeepingCentre (s, s));
}

void Knob::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    if (showTitle)
    {
        g.setColour (col::text.withAlpha (0.85f));
        g.setFont (LnF::inter (LnF::Weight::bold, titleSize, 0.4f));
        g.drawText (title, r.removeFromTop ((float) titleH), juce::Justification::centred, false);
    }
    if (showValue)
    {
        const float v = param->convertFrom0to1 (param->getValue());
        g.setColour (col::text);
        g.setFont (LnF::inter (LnF::Weight::medium, valueSize));
        g.drawText (format ? format (v) : param->getCurrentValueAsText(), r.removeFromBottom ((float) valueH), juce::Justification::centred, false);
    }
}

void Knob::paintOverChildren (juce::Graphics& g)
{
    if (auto* proc = dynamic_cast<CktAudioProcessor*> (&state.processor))
    {
        const int m = proc->macroOf (id);
        if (m >= 0)
        {
            // a small tag says which macro turns this knob, and a dot on the knob shows where it has pushed it
            const auto sb = slider.getBounds().toFloat();
            g.setColour (col::violet().hi);
            g.setFont (LnF::inter (LnF::Weight::extraBold, 7.0f, 0.4f));
            g.drawText ("M" + juce::String (m + 1), juce::Rectangle<float> (sb.getRight() - 6.0f, sb.getY() - 2.0f, 14.0f, 9.0f), juce::Justification::centredLeft, false);
            const float mod = param->convertTo0to1 (proc->modulatedPlain (id));
            if (std::abs (mod - param->getValue()) > 0.004f)
            {
                const float a = juce::degreesToRadians (225.0f) + mod * juce::degreesToRadians (270.0f);
                const float rad = sb.getWidth() * 0.5f - 1.5f;
                const auto c = sb.getCentre();
                g.setColour (col::violet().hi);
                g.fillEllipse (c.x + rad * std::sin (a) - 2.5f, c.y - rad * std::cos (a) - 2.5f, 5.0f, 5.0f);
            }
        }
    }
}

void Knob::timerCallback()
{
    // follow the macros: redraw when the tag or the pushed position changes
    auto* proc = dynamic_cast<CktAudioProcessor*> (&state.processor);
    if (proc == nullptr) return;
    const int m = proc->macroOf (id);
    const float mod = m >= 0 ? param->convertTo0to1 (proc->modulatedPlain (id)) : -1.0f;
    if (m != shownMacro || std::abs (mod - shownMod) > 0.002f) { shownMacro = m; shownMod = mod; repaint(); }
}

// ============================================================================ ParamToggle
ParamToggle::ParamToggle (APVTS& s, const std::string& paramId, const Theme& theme, juce::String text)
    : LearnButton (text, paramId), id (paramId)
{
    setClickingTogglesState (true);
    attach = std::make_unique<APVTS::ButtonAttachment> (s, paramId, *this);
    setTheme (theme);
    setTooltip (def (paramId).tip);
}
void ParamToggle::setTheme (const Theme& t) { styleButton (*this, t); repaint(); }

// ============================================================================ ChoiceChips
ChoiceChips::ChoiceChips (APVTS& s, const std::string& paramId, const Theme& theme, juce::StringArray labels)
{
    const auto& d = def (paramId);
    for (int i = 0; i < (int) d.choices.size(); ++i)
    {
        auto* b = buttons.add (new LearnButton (i < labels.size() ? labels[i] : juce::String (d.choices[(size_t) i]), paramId));
        b->setTooltip (d.tip);
        b->onClick = [this, i] { if (attach) attach->setValueAsCompleteGesture ((float) i); };
        addAndMakeVisible (b);
    }
    attach = std::make_unique<juce::ParameterAttachment> (*s.getParameter (paramId), [this] (float v) { update (v); });
    attach->sendInitialUpdate();
    setTheme (theme);
}
void ChoiceChips::setTheme (const Theme& t) { for (auto* b : buttons) styleButton (*b, t); repaint(); }
void ChoiceChips::update (float v)
{
    for (int i = 0; i < buttons.size(); ++i) buttons[i]->setToggleState (i == (int) std::lround (v), juce::dontSendNotification);
}
void ChoiceChips::resized()
{
    const int n = buttons.size();
    if (n == 0) return;
    const float w = (getWidth() - gap * (n - 1)) / (float) n;
    for (int i = 0; i < n; ++i)
        buttons[i]->setBounds (juce::roundToInt (i * (w + gap)), 0, juce::roundToInt (w), getHeight());
}

// ============================================================================ ChoiceButton
ChoiceButton::ChoiceButton (APVTS& s, const std::string& paramId, const Theme& t)
    : LearnButton ({}, paramId), id (paramId), param (s.getParameter (paramId)), theme (&t)
{
    attach = std::make_unique<juce::ParameterAttachment> (*param, [this] (float v) { current = (int) std::lround (v); repaint(); });
    attach->sendInitialUpdate();
    setTooltip (def (paramId).tip);
    styleButton (*this, t);
}
void ChoiceButton::setTheme (const Theme& t) { theme = &t; styleButton (*this, t); repaint(); }

void ChoiceButton::clicked()
{
    const auto& d = def (id);
    juce::PopupMenu m;
    for (int i = 0; i < (int) d.choices.size(); ++i)
        m.addItem (i + 1, format ? format (i) : juce::String (d.choices[(size_t) i]), true, i == current);
    juce::Component::SafePointer<ChoiceButton> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [safe] (int r)
    {
        if (safe != nullptr && r > 0 && safe->attach) safe->attach->setValueAsCompleteGesture ((float) (r - 1));
    });
}

void ChoiceButton::paintButton (juce::Graphics& g, bool over, bool)
{
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    if (solid)
    {
        juce::ColourGradient gr (theme->acc.brighter (0.2f), r.getX(), r.getY(), theme->lo, r.getX(), r.getBottom(), false);
        g.setGradientFill (gr);
    }
    else g.setColour (over ? col::panel2.brighter (0.1f) : col::panel2);
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (solid ? theme->hi.withAlpha (0.7f) : col::edge.brighter (0.25f));
    g.drawRoundedRectangle (r, 5.0f, 1.0f);
    const auto& d = def (id);
    const auto text = format ? format (current) : juce::String (d.choices[(size_t) juce::jlimit (0, (int) d.choices.size() - 1, current)]);
    auto tr = r.reduced (6.0f, 0.0f);
    if (arrow)
    {
        auto a = tr.removeFromRight (9.0f);
        juce::Path p; p.addTriangle (a.getX(), a.getCentreY() - 2.0f, a.getRight(), a.getCentreY() - 2.0f, a.getCentreX(), a.getCentreY() + 3.0f);
        g.setColour (col::text.withAlpha (0.8f)); g.fillPath (p);
        tr.removeFromRight (3.0f);
    }
    g.setColour (col::text);
    g.setFont (LnF::inter (LnF::Weight::bold, std::min (10.0f, (float) getHeight() * 0.45f)));
    g.drawFittedText (text, tr.toNearestInt(), arrow ? juce::Justification::centredRight : juce::Justification::centred, 1, 0.8f);
}
} // namespace ckt::ui
