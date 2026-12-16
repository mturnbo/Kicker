#include "PluginEditor.h"
#include "PluginProcessor.h"

namespace
{
namespace ids = kicker::paramIds;
namespace colours = kicker::ui::colours;

// Layout, in plug-in pixels. Both knob rows end at the display's right edge (x 744).
constexpr int headerHeight = 52;
// The display panel holds the waveform on the left and the spectrum on the right; the divider lines up
// with the gap before the Output panel.
const juce::Rectangle<int> displayBounds { 16, 68, 728, 144 };
constexpr int displayDividerX = 475;
const juce::Rectangle<int> presetBoxBounds { 256, 12, 200, 28 };
constexpr int rowHeight = 124;
constexpr int row1 = 228;
constexpr int row2 = 368;
constexpr int knobTop = 28;
// The Play pad is a full-width bar under the knobs, with the hints below it.
const juce::Rectangle<int> playPadBounds { 16, row2 + rowHeight + 12, 728, 44 };
}

KickerAudioProcessorEditor::KickerAudioProcessorEditor (KickerAudioProcessor& p)
    : AudioProcessorEditor (&p),
      kickerProcessor (p),
      waveform ([&p] { return p.currentParams(); })
{
    setLookAndFeel (&lookAndFeel);

    // Only the value fields take keyboard focus, and only while typing; everything else leaves keys to the host.
    setWantsKeyboardFocus (false);
    previousButton.setWantsKeyboardFocus (false);
    nextButton.setWantsKeyboardFocus (false);

    previousButton.setTooltip ("Previous preset");
    nextButton.setTooltip ("Next preset");
    previousButton.onClick = [this] { kickerProcessor.previousPreset(); syncPresetBox(); };
    nextButton.onClick = [this] { kickerProcessor.nextPreset(); syncPresetBox(); };
    addAndMakeVisible (previousButton);
    addAndMakeVisible (nextButton);

    presetSelector.onClick = [this]
    {
        buildPresetMenu().showMenuAsync (juce::PopupMenu::Options().withTargetComponent (presetSelector),
                                         [safeThis = juce::Component::SafePointer (this)] (int result)
                                         {
                                             if (safeThis != nullptr)
                                                 safeThis->handlePresetMenuResult (result);
                                         });
    };
    addAndMakeVisible (presetSelector);
    syncPresetBox();

    addAndMakeVisible (waveform);
    waveform.onRendered = [this] (const std::vector<float>& signal, double sampleRate, const kicker::KickParams& params)
    {
        spectrum.setSignal (signal, sampleRate, params);
    };
    spectrum.setSignal (waveform.getWaveform(), kicker::ui::WaveformDisplay::renderSampleRate, p.currentParams());
    addAndMakeVisible (spectrum);

    // Two rows of eight 87 px knob columns, with 16 px between sections.
    sections.push_back ({ "Body", { 16, row1, 174, rowHeight },
                          { addKnob (ids::tune, "Tune"), addKnob (ids::shape, "Shape") } });
    sections.push_back ({ "Pitch sweep", { 206, row1, 174, rowHeight },
                          { addKnob (ids::sweep, "Sweep"), addKnob (ids::sweepTime, "Time") } });
    sections.push_back ({ "Amp envelope", { 396, row1, 348, rowHeight },
                          { addKnob (ids::hold, "Hold"), addKnob (ids::decay, "Decay"),
                            addKnob (ids::tailLevel, "Tail"), addKnob (ids::tailDecay, "Tail Decay") } });
    sections.push_back ({ "Click", { 16, row2, 261, rowHeight },
                          { addKnob (ids::clickLevel, "Level"), addKnob (ids::clickTone, "Tone"), addKnob (ids::clickLength, "Length") } });
    sections.push_back ({ "Drive", { 293, row2, 174, rowHeight },
                          { addKnob (ids::drive, "Drive"), addKnob (ids::driveMode, "Mode") } });
    sections.push_back ({ "Output", { 483, row2, 261, rowHeight },
                          { addKnob (ids::tone, "Tone"), addKnob (ids::level, "Level"), addKnob (ids::velSens, "Vel Sens") } });

    playPad.onPlay = [this] { kickerProcessor.requestAudition(); };
    addAndMakeVisible (playPad);

    lastHitCount = kickerProcessor.getHitCount();
    setSize (width, height);
    startTimerHz (30);
}

KickerAudioProcessorEditor::~KickerAudioProcessorEditor()
{
    setLookAndFeel (nullptr);
}

kicker::ui::Knob* KickerAudioProcessorEditor::addKnob (const char* parameterId, const char* name)
{
    knobs.push_back (std::make_unique<kicker::ui::Knob> (kickerProcessor.state, parameterId, name));
    addAndMakeVisible (*knobs.back());
    return knobs.back().get();
}

void KickerAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (colours::background);

    // Header
    g.setColour (colours::text);
    g.setFont (kicker::ui::wordmarkFont());
    g.drawText ("KICKER", juce::Rectangle<int> (16, 0, 200, headerHeight), juce::Justification::centredLeft);
    g.setColour (colours::muted);
    g.setFont (kicker::ui::font (12.0f));
    const juce::String version ("v" JucePlugin_VersionString);
    const int versionWidth = juce::roundToInt (juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), version)) + 2;
    g.drawText ("Kick Drum Synth", juce::Rectangle<int> (444, 0, 300 - versionWidth - 10, headerHeight), juce::Justification::centredRight);
    g.setColour (colours::muted.withAlpha (0.6f));
    g.drawText (version, juce::Rectangle<int> (744 - versionWidth, 0, versionWidth, headerHeight), juce::Justification::centredRight);
    g.setColour (colours::divider);
    g.fillRect (0, headerHeight, getWidth(), 1);

    // Display panel, shared by the waveform and the spectrum.
    const auto display = displayBounds.toFloat();
    g.setColour (colours::panel.interpolatedWith (colours::accent, 0.04f));
    g.fillRoundedRectangle (display, kicker::ui::sizes::panelCorner);
    g.setColour (colours::panelBorder);
    g.drawRoundedRectangle (display.reduced (0.5f), kicker::ui::sizes::panelCorner, 1.0f);
    g.setColour (colours::divider);
    g.fillRect (displayDividerX, displayBounds.getY() + 10, 1, displayBounds.getHeight() - 20);

    for (const auto& section : sections)
        kicker::ui::drawPanel (g, section.bounds.toFloat(), section.title);

    // Footer hints
    const juce::Rectangle<int> footer (16, playPadBounds.getBottom(), 728, height - playPadBounds.getBottom());
    g.setColour (colours::muted);
    g.setFont (kicker::ui::font (kicker::ui::sizes::valueFont));
    g.drawText ("Every MIDI note plays the same kick", footer, juce::Justification::centredLeft);
    g.drawText (juce::String::fromUTF8 ("Double-click a knob to reset  \xc2\xb7  Shift-drag for fine control  \xc2\xb7  "
                                        "Double-click a value to type it"),
                footer, juce::Justification::centredRight);
}

void KickerAudioProcessorEditor::resized()
{
    presetSelector.setBounds (presetBoxBounds);
    previousButton.setBounds (presetBoxBounds.getX() - 36, presetBoxBounds.getY(), 28, presetBoxBounds.getHeight());
    nextButton.setBounds (presetBoxBounds.getRight() + 8, presetBoxBounds.getY(), 28, presetBoxBounds.getHeight());
    waveform.setBounds (displayBounds.withRight (displayDividerX));
    spectrum.setBounds (displayBounds.withLeft (displayDividerX + 1));

    for (const auto& section : sections)
    {
        const int columnWidth = section.bounds.getWidth() / static_cast<int> (section.knobs.size());
        for (size_t i = 0; i < section.knobs.size(); ++i)
            section.knobs[i]->setBounds (section.bounds.getX() + static_cast<int> (i) * columnWidth,
                                         section.bounds.getY() + knobTop,
                                         columnWidth,
                                         rowHeight - knobTop - 12);
    }

    playPad.setBounds (playPadBounds);
}

void KickerAudioProcessorEditor::syncPresetBox()
{
    presetSelector.setPresetName (kickerProcessor.presets.currentName(), kickerProcessor.presets.isDirty());
}

juce::PopupMenu KickerAudioProcessorEditor::buildPresetMenu()
{
    auto& presets = kickerProcessor.presets;
    presets.rescan(); // pick up files added or removed in the Finder

    const auto names = presets.names();
    const int current = presets.currentIndex();
    juce::PopupMenu menu;

    menu.addSectionHeader ("Factory");
    for (int i = 0; i < presets.numFactoryPresets(); ++i)
        menu.addItem (i + 1, names[i], true, i == current);

    menu.addSectionHeader ("User");
    if (presets.numPresets() == presets.numFactoryPresets())
        menu.addItem (-1, "No user presets yet", false);
    for (int i = presets.numFactoryPresets(); i < presets.numPresets(); ++i)
        menu.addItem (i + 1, names[i], true, i == current);

    const bool userPresetLoaded = presets.isUserPreset (current);
    menu.addSeparator();
    menu.addItem (saveAsItem, juce::String::fromUTF8 ("Save As\xe2\x80\xa6"));
    menu.addItem (renameItem, juce::String::fromUTF8 ("Rename\xe2\x80\xa6"), userPresetLoaded);
    menu.addItem (deleteItem, juce::String::fromUTF8 ("Delete\xe2\x80\xa6"), userPresetLoaded);
    return menu;
}

void KickerAudioProcessorEditor::handlePresetMenuResult (int result)
{
    if (result == saveAsItem)
        beginSaveAs();
    else if (result == renameItem)
        beginRename();
    else if (result == deleteItem)
        beginDelete();
    else if (result >= 1 && result <= kickerProcessor.presets.numPresets())
        kickerProcessor.loadPreset (result - 1);

    syncPresetBox();
}

void KickerAudioProcessorEditor::showDialog (std::unique_ptr<juce::AlertWindow> dialog, std::function<void (int)> onResult)
{
    if (activeDialog != nullptr)
        activeDialog->exitModalState (0);

    // Shown inside the editor rather than as a separate window, so it stays with the plug-in in the host.
    addAndMakeVisible (*dialog);
    dialog->setCentrePosition (getLocalBounds().getCentre());
    activeDialog = dialog.get();
    dialog.release()->enterModalState (true, juce::ModalCallbackFunction::create (std::move (onResult)), true);
}

void KickerAudioProcessorEditor::beginSaveAs (const juce::String& proposedName, const juce::String& error)
{
    auto& presets = kickerProcessor.presets;
    juce::String name = proposedName;
    if (name.isEmpty() && presets.currentIsUser())
        name = presets.currentName();

    auto dialog = std::make_unique<juce::AlertWindow> ("Save Preset",
                                                       error.isNotEmpty() ? error : "Save the current sound as a user preset.",
                                                       juce::MessageBoxIconType::NoIcon, this);
    dialog->addTextEditor ("name", name, "Name");
    dialog->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
    dialog->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    auto* window = dialog.get();
    showDialog (std::move (dialog), [safeThis = juce::Component::SafePointer (this), window] (int result)
    {
        if (safeThis != nullptr && result == 1)
            safeThis->finishSaveAs (window->getTextEditorContents ("name"));
    });
}

void KickerAudioProcessorEditor::finishSaveAs (const juce::String& proposedName)
{
    auto& presets = kickerProcessor.presets;
    juce::String name;
    if (const auto valid = kicker::PresetManager::validateName (proposedName, name); valid.failed())
    {
        beginSaveAs (proposedName, valid.getErrorMessage());
        return;
    }

    if (presets.userPresetExists (name))
    {
        // Name the existing preset as it is spelled on disk, which may differ in case from what was typed.
        const auto names = presets.names();
        juce::String existing = name;
        for (int i = presets.numFactoryPresets(); i < names.size(); ++i)
            if (names[i].equalsIgnoreCase (name))
                existing = names[i];

        auto dialog = std::make_unique<juce::AlertWindow> ("Replace Preset",
                                                           "A user preset called \"" + existing + "\" already exists. Replace it with the current sound?",
                                                           juce::MessageBoxIconType::NoIcon, this);
        dialog->addButton ("Replace", 1, juce::KeyPress (juce::KeyPress::returnKey));
        dialog->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
        showDialog (std::move (dialog), [safeThis = juce::Component::SafePointer (this), name] (int result)
        {
            if (safeThis != nullptr && result == 1)
                safeThis->finishOverwrite (name);
        });
        return;
    }

    if (const auto saved = presets.saveAs (name, false); saved.failed())
        beginSaveAs (name, saved.getErrorMessage());
    syncPresetBox();
}

void KickerAudioProcessorEditor::finishOverwrite (const juce::String& name)
{
    if (const auto saved = kickerProcessor.presets.saveAs (name, true); saved.failed())
        beginSaveAs (name, saved.getErrorMessage());
    syncPresetBox();
}

void KickerAudioProcessorEditor::beginRename (const juce::String& proposedName, const juce::String& error)
{
    auto& presets = kickerProcessor.presets;
    if (! presets.isUserPreset (presets.currentIndex()))
        return;

    auto dialog = std::make_unique<juce::AlertWindow> ("Rename Preset",
                                                       error.isNotEmpty() ? error : "Rename \"" + presets.currentName() + "\".",
                                                       juce::MessageBoxIconType::NoIcon, this);
    dialog->addTextEditor ("name", proposedName.isNotEmpty() ? proposedName : presets.currentName(), "Name");
    dialog->addButton ("Rename", 1, juce::KeyPress (juce::KeyPress::returnKey));
    dialog->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    auto* window = dialog.get();
    showDialog (std::move (dialog), [safeThis = juce::Component::SafePointer (this), window] (int result)
    {
        if (safeThis != nullptr && result == 1)
            safeThis->finishRename (window->getTextEditorContents ("name"));
    });
}

void KickerAudioProcessorEditor::finishRename (const juce::String& name)
{
    auto& presets = kickerProcessor.presets;
    if (const auto renamed = presets.rename (presets.currentName(), name); renamed.failed())
        beginRename (name, renamed.getErrorMessage());
    syncPresetBox();
}

void KickerAudioProcessorEditor::beginDelete()
{
    auto& presets = kickerProcessor.presets;
    if (! presets.isUserPreset (presets.currentIndex()))
        return;

    auto dialog = std::make_unique<juce::AlertWindow> ("Delete Preset",
                                                       "Delete the user preset \"" + presets.currentName()
                                                           + "\"? Its file will be removed. The current sound stays as it is.",
                                                       juce::MessageBoxIconType::NoIcon, this);
    dialog->addButton ("Delete", 1);
    dialog->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    showDialog (std::move (dialog), [safeThis = juce::Component::SafePointer (this)] (int result)
    {
        if (safeThis != nullptr && result == 1)
            safeThis->finishDelete();
    });
}

void KickerAudioProcessorEditor::finishDelete()
{
    auto& presets = kickerProcessor.presets;
    if (const auto removed = presets.remove (presets.currentName()); removed.failed())
    {
        auto dialog = std::make_unique<juce::AlertWindow> ("Delete Preset", removed.getErrorMessage(),
                                                           juce::MessageBoxIconType::WarningIcon, this);
        dialog->addButton ("OK", 0, juce::KeyPress (juce::KeyPress::returnKey));
        showDialog (std::move (dialog), [] (int) {});
    }
    syncPresetBox();
}

void KickerAudioProcessorEditor::timerCallback()
{
    // The host can change programs or reload state behind the editor's back, and any knob move marks the preset modified.
    syncPresetBox();

    const auto hits = kickerProcessor.getHitCount();
    if (hits != lastHitCount)
    {
        lastHitCount = hits;
        playPad.flash();
        waveform.flashPlayhead();
    }
}
