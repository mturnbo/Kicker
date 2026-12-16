#include "PluginEditor.h"
#include "PluginProcessor.h"

namespace
{
namespace ids = kicker::paramIds;
namespace module = kicker::ui::moduleColours;

// Layout, in plug-in pixels.
const juce::Rectangle<int> headerBounds { 16, 11, 878, 30 };
// The display card holds the waveform on the left and the spectrum on the right of a divider.
const juce::Rectangle<int> displayBounds { 16, 56, 878, 178 };
constexpr int spectrumWidth = 210;
constexpr int cardsTop = 250;
constexpr int cardRows = 4; // the tallest card, Amp Env
const juce::Rectangle<int> playBarBounds { 16, cardsTop + suite::ModuleCard::heightFor (cardRows) + 16, 878, suite::sizes::playBarHeight };
}

KickerAudioProcessorEditor::KickerAudioProcessorEditor (KickerAudioProcessor& p)
    : AudioProcessorEditor (&p),
      kickerProcessor (p),
      header ("KICKER", kicker::ui::wordmarkFont(), "v" JucePlugin_VersionString),
      waveform ([&p] { return p.currentParams(); }),
      playBar ("Play", "click to audition, or send any MIDI note (every note plays the same kick)"),
      driveMode (p.state, ids::driveMode, "Mode", module::drive)
{
    setLookAndFeel (&lookAndFeel);

    // Only the value fields take keyboard focus, and only while typing; everything else leaves keys to the host.
    setWantsKeyboardFocus (false);

    auto& pill = header.getPresetPill();
    pill.onPrevious = [this] { kickerProcessor.previousPreset(); syncPresetBox(); };
    pill.onNext = [this] { kickerProcessor.nextPreset(); syncPresetBox(); };
    pill.onNameClicked = [this] { showPresetMenu(); };
    addAndMakeVisible (header);
    syncPresetBox();

    addAndMakeVisible (waveform);
    waveform.onRendered = [this] (const std::vector<float>& signal, double sampleRate, const kicker::KickParams& params)
    {
        spectrum.setSignal (signal, sampleRate, params);
    };
    spectrum.setSignal (waveform.getWaveform(), kicker::ui::WaveformDisplay::renderSampleRate, p.currentParams());
    addAndMakeVisible (spectrum);

    // Signal order: the pitch sweep drives the body oscillator, the amp envelope shapes the body only,
    // then the click is added and the sum goes through the drive and the output stage.
    auto& pitch = addCard ("Pitch", module::pitch);
    addKnob (pitch, ids::sweep, "Sweep");
    addKnob (pitch, ids::sweepTime, "Time");

    auto& body = addCard ("Body", module::body);
    addKnob (body, ids::tune, "Tune");
    addKnob (body, ids::shape, "Shape");

    auto& env = addCard ("Amp Env", module::ampEnv);
    addKnob (env, ids::hold, "Hold");
    addKnob (env, ids::decay, "Decay");
    addKnob (env, ids::tailLevel, "Tail");
    addKnob (env, ids::tailDecay, "Tail Decay");

    auto& click = addCard ("Click", module::click);
    addKnob (click, ids::clickLevel, "Level");
    addKnob (click, ids::clickTone, "Tone");
    addKnob (click, ids::clickLength, "Length");

    auto& drive = addCard ("Drive", module::drive);
    addKnob (drive, ids::drive, "Drive");
    drive.addRow (driveMode, suite::SegmentedControl::height);

    auto& output = addCard ("Output", module::output);
    addKnob (output, ids::tone, "Tone");
    addKnob (output, ids::level, "Level");
    addKnob (output, ids::velSens, "Vel Sens");

    for (size_t i = 1; i < cards.size(); ++i)
    {
        const bool summed = cards[i].get() == &click;
        glyphs.push_back (std::make_unique<suite::FlowGlyph> (summed ? suite::FlowGlyph::Kind::plus : suite::FlowGlyph::Kind::chevron));
        addAndMakeVisible (*glyphs.back());
    }

    playBar.setStripeColours ({ module::pitch, module::body, module::ampEnv, module::click, module::drive, module::output });
    playBar.setDotColour (module::body);
    playBar.onPlay = [this] { kickerProcessor.requestAudition(); };
    addAndMakeVisible (playBar);

    lastHitCount = kickerProcessor.getHitCount();
    lastMidiNoteCount = kickerProcessor.getMidiNoteCount();
    setSize (width, height);
    startTimerHz (30);
}

KickerAudioProcessorEditor::~KickerAudioProcessorEditor()
{
    setLookAndFeel (nullptr);
}

suite::ModuleCard& KickerAudioProcessorEditor::addCard (const char* title, juce::Colour accent)
{
    cards.push_back (std::make_unique<suite::ModuleCard> (static_cast<int> (cards.size()) + 1, title, accent));
    addAndMakeVisible (*cards.back());
    return *cards.back();
}

void KickerAudioProcessorEditor::addKnob (suite::ModuleCard& card, const char* parameterId, const char* name)
{
    knobs.push_back (std::make_unique<suite::KnobRow> (kickerProcessor.state, parameterId, name, card.getAccent()));
    card.addRow (*knobs.back(), suite::KnobRow::height);
}

juce::Rectangle<int> KickerAudioProcessorEditor::getDisplayBounds() const
{
    return displayBounds;
}

void KickerAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (suite::colours::background);

    suite::drawCard (g, displayBounds.toFloat());
    g.setColour (suite::colours::border);
    g.fillRect (spectrum.getX() - 1, displayBounds.getY() + 14, 1, displayBounds.getHeight() - 28);

    // Hints under the Play bar
    const auto hints = juce::Rectangle<int> (16, playBarBounds.getBottom(), 878, height - playBarBounds.getBottom());
    g.setColour (suite::colours::muted);
    g.setFont (suite::fonts::ui (11.0f));
    g.drawText (juce::String::fromUTF8 ("Double-click a knob to reset  \xc2\xb7  Shift-drag for fine control  \xc2\xb7  "
                                        "Double-click a value to type it"),
                hints, juce::Justification::centred);
}

void KickerAudioProcessorEditor::resized()
{
    header.setBounds (headerBounds);
    spectrum.setBounds (displayBounds.withLeft (displayBounds.getRight() - spectrumWidth));
    waveform.setBounds (displayBounds.withRight (spectrum.getX() - 1));

    const int cardHeight = suite::ModuleCard::heightFor (cardRows);
    int x = displayBounds.getX();
    for (size_t i = 0; i < cards.size(); ++i)
    {
        cards[i]->setBounds (x, cardsTop, suite::sizes::cardWidth, cardHeight);
        x += suite::sizes::cardWidth;
        if (i < glyphs.size())
        {
            glyphs[i]->setBounds (x, cardsTop, suite::sizes::glyphGap, cardHeight);
            x += suite::sizes::glyphGap;
        }
    }

    playBar.setBounds (playBarBounds);
}

void KickerAudioProcessorEditor::syncPresetBox()
{
    auto& presets = kickerProcessor.presets;
    header.getPresetPill().setPreset (presets.currentName(), presets.isDirty(), ! presets.currentIsUser());
}

void KickerAudioProcessorEditor::showPresetMenu()
{
    buildPresetMenu().showMenuAsync (juce::PopupMenu::Options().withTargetComponent (header.getPresetPill()),
                                     [safeThis = juce::Component::SafePointer (this)] (int result)
                                     {
                                         if (safeThis != nullptr)
                                             safeThis->handlePresetMenuResult (result);
                                     });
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
    syncWithProcessor();
}

void KickerAudioProcessorEditor::syncWithProcessor()
{
    // The host can change programs or reload state behind the editor's back, and any knob move marks the preset modified.
    syncPresetBox();

    const auto hits = kickerProcessor.getHitCount();
    if (hits != lastHitCount)
    {
        lastHitCount = hits;
        playBar.flashPlay();
        waveform.flashPlayhead();
    }

    const auto notes = kickerProcessor.getMidiNoteCount();
    if (notes != lastMidiNoteCount)
    {
        lastMidiNoteCount = notes;
        playBar.flashMidi();
    }
}
