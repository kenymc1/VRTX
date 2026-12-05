#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "CktLookAndFeel.h"

namespace ckt::ui
{
using APVTS = juce::AudioProcessorValueTreeState;
using LnF = CktLookAndFeel;
const ParamDef& def (const std::string& id);

/** The right-click menu every control shares: MIDI Learn, Forget MIDI, Cancel learning, Assign to Macro. */
void showMidiMenu (juce::Component& from, const std::string& paramId);

/** A slider that opens the MIDI menu on right-click instead of moving. */
class LearnSlider final : public juce::Slider
{
public:
    std::string learnId;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override { if (! menuClick) juce::Slider::mouseDrag (e); }
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseDoubleClick (const juce::MouseEvent& e) override { if (! e.mods.isPopupMenu()) juce::Slider::mouseDoubleClick (e); }
private:
    bool menuClick = false;
};

/** A button that opens the MIDI menu on right-click instead of clicking. */
class LearnButton : public juce::TextButton
{
public:
    LearnButton (const juce::String& label, std::string paramId) : juce::TextButton (label), learnId (std::move (paramId)) {}
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override { if (! menuClick) juce::TextButton::mouseDrag (e); }
    void mouseUp (const juce::MouseEvent& e) override;
    const std::string learnId;
private:
    bool menuClick = false;
};

/** A rotary knob bound to one parameter: title above, value below, glowing in its theme colour. */
class Knob final : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    Knob (APVTS& s, const std::string& paramId, const Theme& theme, juce::String title = {});
    void setTheme (const Theme& t);
    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }

    /** Text under the knob; defaults to the parameter's own text. */
    std::function<juce::String (float plain)> format;
    float titleSize = 9.0f, valueSize = 11.0f;
    bool showTitle = true, showValue = true;
    int titleH = 14, valueH = 16;
    LearnSlider slider;
    const std::string id;
private:
    juce::String title;
    juce::RangedAudioParameter* param;
    APVTS& state;
    std::unique_ptr<APVTS::SliderAttachment> attach;
    void timerCallback() override;
    int shownMacro = -1;
    float shownMod = -1.0f;
};

/** A switch bound to an on/off parameter. */
class ParamToggle final : public LearnButton
{
public:
    ParamToggle (APVTS& s, const std::string& paramId, const Theme& theme, juce::String text);
    void setTheme (const Theme& t);
    const std::string id;
private:
    std::unique_ptr<APVTS::ButtonAttachment> attach;
};

/** A row of chips that picks one of a parameter's choices. */
class ChoiceChips final : public juce::Component
{
public:
    ChoiceChips (APVTS& s, const std::string& paramId, const Theme& theme, juce::StringArray labels = {});
    void setTheme (const Theme& t);
    void resized() override;
    int gap = 4;
    juce::OwnedArray<juce::TextButton> buttons;
private:
    void update (float v);
    std::unique_ptr<juce::ParameterAttachment> attach;
};

/** One button that shows a choice and opens a menu of all of them. */
class ChoiceButton final : public LearnButton
{
public:
    ChoiceButton (APVTS& s, const std::string& paramId, const Theme& theme);
    void setTheme (const Theme& t);
    std::function<juce::String (int)> format;
    void paintButton (juce::Graphics&, bool over, bool down) override;
    bool solid = false;   // filled in the theme colour
    bool arrow = true;
    int value() const { return current; }
    const std::string id;
private:
    void clicked() override;
    int current = 0;
    juce::RangedAudioParameter* param;
    std::unique_ptr<juce::ParameterAttachment> attach;
    const Theme* theme;
};

/** Colours a TextButton in a theme. */
void styleButton (juce::Button& b, const Theme& t);
} // namespace ckt::ui
