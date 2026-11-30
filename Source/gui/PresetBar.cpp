#include "PresetBar.h"
#include "../PluginProcessor.h"

namespace ckt::ui
{
PresetBar::PresetBar (CktAudioProcessor& p) : proc (p)
{
    for (auto* b : { &prev, &next, &saveButton, &roll, &copy, &undo, &redo })
    {
        styleButton (*b, col::violet());
        addAndMakeVisible (b);
    }
    roll.setColour (juce::TextButton::buttonColourId, col::violet().deep);
    prev.onClick = [this] { proc.stepPreset (-1); refresh(); };
    next.onClick = [this] { proc.stepPreset (1); refresh(); };
    saveButton.onClick = [this] { save(); };
    roll.onClick = [this] { proc.rollPreset(); refresh(); };
    copy.onClick = [this] { copyMenu(); };
    undo.onClick = [this] { proc.undo(); refresh(); };
    redo.onClick = [this] { proc.redo(); refresh(); };
    prev.setTooltip ("Previous preset.");
    next.setTooltip ("Next preset.");
    saveButton.setTooltip ("Save these settings as your own preset.");
    roll.setTooltip ("Roll a new idea: a preset in this mode, nudged, with two slots swapped. Press again for another.");
    copy.setTooltip ("Copy this snapshot to another letter.");
    undo.setTooltip ("Undo the last change.");
    redo.setTooltip ("Redo what you undid.");
    name.setTooltip ("Click to pick a preset.");
    addAndMakeVisible (name);

    const char* letters[] = { "A", "B", "C", "D" };
    for (int i = 0; i < 4; ++i)
    {
        auto& b = snaps[(size_t) i];
        b.setButtonText (letters[i]);
        b.setClickingTogglesState (false);
        styleButton (b, col::violet());
        b.setTooltip ("Snapshot " + juce::String (letters[i]) + ": four sets of settings to flip between. Changes are kept in the one you are on.");
        b.onClick = [this, i] { proc.selectSnapshot (i); refresh(); };
        addAndMakeVisible (b);
    }
    refresh();
}

void PresetBar::resized()
{
    prev.setBounds (0, 0, 22, 24);
    name.setBounds (26, 0, 276, 24);
    next.setBounds (306, 0, 22, 24);
    saveButton.setBounds (334, 0, 48, 24);
    roll.setBounds (388, 0, 66, 24);
    for (int i = 0; i < 4; ++i) snaps[(size_t) i].setBounds (592 + i * 32, 0, 28, 24);
    copy.setBounds (722, 0, 46, 24);
    undo.setBounds (864, 0, 50, 24);
    redo.setBounds (918, 0, 50, 24);
}

void PresetBar::refresh()
{
    const auto n = proc.getPresetName(), t = proc.getPresetTag();
    if (n != shownName || t != shownTag) { shownName = n; shownTag = t; name.repaint(); }
    int data = 0;
    for (int i = 0; i < 4; ++i) if (proc.snapshotHasData (i)) data |= 1 << i;
    const int a = proc.getActiveSnapshot();
    if (a != shownSnap || data != shownData)
    {
        shownSnap = a; shownData = data;
        for (int i = 0; i < 4; ++i)
        {
            snaps[(size_t) i].setToggleState (i == a, juce::dontSendNotification);
            snaps[(size_t) i].setAlpha ((data >> i) & 1 || i == a ? 1.0f : 0.6f);
        }
    }
    undo.setEnabled (proc.canUndo());
    redo.setEnabled (proc.canRedo());
}

void PresetBar::paint (juce::Graphics& g)
{
    g.setColour (col::faint.brighter (0.3f));
    g.setFont (LnF::inter (LnF::Weight::bold, 7.5f, 1.6f));
    g.drawText ("SNAPSHOTS", juce::Rectangle<float> (486, 0, 100, 24), juce::Justification::centredRight);
}

void PresetBar::NameBox::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (col::bg.brighter (0.03f));
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (col::edge.brighter (isMouseOver() ? 0.6f : 0.25f));
    g.drawRoundedRectangle (r, 5.0f, 1.0f);
    auto tr = r.reduced (10.0f, 0.0f);
    const auto& tag = bar.shownTag;
    if (tag.isNotEmpty())
    {
        const auto f = LnF::inter (LnF::Weight::bold, 7.5f, 1.0f);
        const float w = juce::GlyphArrangement::getStringWidth (f, tag) + 16.0f;
        auto chip = tr.removeFromRight (w).reduced (0.0f, 5.0f);
        const bool trans = bar.proc.getPlain ("mode") > 0.5f;
        const auto& th = trans ? col::violet() : col::ice();
        g.setColour (th.deep);
        g.fillRoundedRectangle (chip, 3.0f);
        g.setColour (th.hi);
        g.setFont (f);
        g.drawText (tag, chip, juce::Justification::centred);
        tr.removeFromRight (6.0f);
    }
    g.setColour (col::text);
    g.setFont (LnF::inter (LnF::Weight::bold, 11.0f));
    g.drawFittedText (bar.shownName, tr.toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
}

void PresetBar::showMenu()
{
    proc.refreshUserPresets();
    const auto& list = proc.getPresets();
    juce::PopupMenu m;
    juce::String section;
    const int current = proc.getPresetIndex();
    for (int i = 0; i < (int) list.size(); ++i)
    {
        const auto& pr = list[(size_t) i];
        const auto cat = pr.factoryIndex >= 0 ? pr.category : juce::String ("YOUR PRESETS");
        if (cat != section) { section = cat; m.addSectionHeader (section); }
        m.addItem (i + 1, pr.name + (pr.tag.isNotEmpty() ? "   " + pr.tag : juce::String()), true, i == current);
    }
    m.addSeparator();
    m.addItem (10000, "Show preset folder");
    juce::Component::SafePointer<PresetBar> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&name), [safe] (int r)
    {
        if (safe == nullptr || r <= 0) return;
        if (r == 10000) { auto f = CktAudioProcessor::presetFolder(); f.createDirectory(); f.revealToUser(); return; }
        safe->proc.loadPreset (r - 1);
        safe->refresh();
    });
}

void PresetBar::save()
{
    saveWindow = std::make_unique<juce::AlertWindow> ("Save preset", "Give your preset a name.", juce::MessageBoxIconType::NoIcon, this);
    saveWindow->addTextEditor ("name", proc.getPresetName().startsWith ("ROLL from ") ? juce::String() : proc.getPresetName());
    saveWindow->addButton ("SAVE", 1, juce::KeyPress (juce::KeyPress::returnKey));
    saveWindow->addButton ("CANCEL", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<PresetBar> safe (this);
    saveWindow->enterModalState (true, juce::ModalCallbackFunction::create ([safe] (int r)
    {
        if (safe == nullptr) return;
        if (r == 1 && safe->saveWindow != nullptr)
        {
            const auto n = safe->saveWindow->getTextEditorContents ("name").trim();
            if (n.isNotEmpty())
            {
                const auto err = safe->proc.saveUserPreset (n);
                if (err.isNotEmpty())
                    juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Could not save", err);
            }
        }
        safe->saveWindow.reset();
        safe->refresh();
    }), false);
}

void PresetBar::copyMenu()
{
    const int a = proc.getActiveSnapshot();
    const char* letters[] = { "A", "B", "C", "D" };
    juce::PopupMenu m;
    m.addSectionHeader ("Copy snapshot " + juce::String (letters[a]) + " to");
    for (int i = 0; i < 4; ++i) if (i != a) m.addItem (i + 1, letters[i]);
    juce::Component::SafePointer<PresetBar> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&copy), [safe] (int r)
    {
        if (safe != nullptr && r > 0) { safe->proc.copySnapshotTo (r - 1); safe->refresh(); }
    });
}
} // namespace ckt::ui
