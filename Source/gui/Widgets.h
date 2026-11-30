#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "CktLookAndFeel.h"

namespace ckt::ui
{
using APVTS = juce::AudioProcessorValueTreeState;
using LnF = CktLookAndFeel;
const ParamDef& def (const std::string& id);

/** A rotary knob bound to one parameter: title above, value below, glowing in its theme colour. */
class Knob final : public juce::Component, public juce::SettableTooltipClient
{
public:
    Knob (APVTS& s, const std::string& paramId, const Theme& theme, juce::String title = {});
    void setTheme (const Theme& t);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }

    /** Text under the knob; defaults to the parameter's own text. */
    std::function<juce::String (float plain)> format;
    float titleSize = 9.0f, valueSize = 11.0f;
    bool showTitle = true, showValue = true;
    int titleH = 14, valueH = 16;
    juce::Slider slider;
    const std::string id;
private:
    juce::String title;
    juce::RangedAudioParameter* param;
    std::unique_ptr<APVTS::SliderAttachment> attach;
};

/** A switch bound to an on/off parameter. */
class ParamToggle final : public juce::TextButton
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
class ChoiceButton final : public juce::TextButton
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
