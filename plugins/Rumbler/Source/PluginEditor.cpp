#include "PluginEditor.h"
#include "PluginProcessor.h"

#include "BinaryData.h"

namespace
{
namespace ids = rumbler::paramIds;

// Layout, in plug-in pixels, as in the screen draft.
const juce::Rectangle<int> headerBounds { 16, 11, 878, 30 };
const juce::Rectangle<int> displayBounds { 16, 56, 878, 80 };
constexpr int columnsTop = 152;
constexpr int laneX = 16;
constexpr int laneWidth = 728;
constexpr int cardX = laneX + laneWidth + suite::sizes::glyphGap;
constexpr int stackGap = 12;
constexpr int squelchHeight = 176;
constexpr int bodyHeight = 238;
constexpr int subHeight = 176;
constexpr int glyphHeight = 10;
const juce::Rectangle<int> hintBounds { 16, 774, 878, 24 };
constexpr int muteWidth = 22;

const juce::Colour squelchColour = suite::palette::yellow;
const juce::Colour bodyColour = suite::palette::blue;
const juce::Colour subColour = suite::palette::violet;
const juce::Colour driveColour = suite::palette::rose;
const juce::Colour outputColour = suite::palette::teal;

// Racing Sans One (SIL OFL 1.1, embedded from Resources/Fonts), used only for the RUMBLER wordmark.
juce::Font wordmarkFont()
{
    static const auto typeface = juce::Typeface::createSystemTypefaceFor (BinaryData::RacingSansOneRegular_ttf,
                                                                          BinaryData::RacingSansOneRegular_ttfSize);
    return juce::Font (juce::FontOptions (typeface).withHeight (26.0f));
}

// The contents of a settings call-out: a title, then a column of segmented controls and knobs on the 62 px grid.
class SettingsPanel : public juce::Component
{
public:
    static constexpr int panelWidth = 264;
    static constexpr int padding = 14;
    static constexpr int firstRow = 40;

    SettingsPanel (juce::AudioProcessorValueTreeState& panelState, const juce::String& panelTitle, juce::Colour panelAccent)
        : state (panelState), title (panelTitle), accent (panelAccent)
    {
        setTitle (panelTitle);
    }

    void addSegments (const char* parameterId, const char* caption)
    {
        segments.push_back (std::make_unique<suite::SegmentedControl> (state, parameterId, caption, accent));
        place (*segments.back(), suite::SegmentedControl::height);
    }

    void addKnob (const char* parameterId, const char* name)
    {
        knobs.push_back (std::make_unique<suite::KnobRow> (state, parameterId, name, accent));
        place (*knobs.back(), suite::KnobRow::height);
    }

    void finish()
    {
        setSize (panelWidth, firstRow + (static_cast<int> (rows.size()) - 1) * suite::sizes::rowPitch + suite::sizes::knobDiameter + padding);
    }

    const std::vector<std::unique_ptr<suite::SegmentedControl>>& getSegments() const { return segments; }
    const std::vector<std::unique_ptr<suite::KnobRow>>& getKnobs() const { return knobs; }

    void resized() override
    {
        for (size_t i = 0; i < rows.size(); ++i)
        {
            const int rowTop = firstRow + static_cast<int> (i) * suite::sizes::rowPitch;
            rows[i].first->setBounds (padding, rowTop + (suite::sizes::knobDiameter - rows[i].second) / 2, getWidth() - 2 * padding,
                                      rows[i].second);
        }
    }

    void paint (juce::Graphics& g) override
    {
        g.setColour (accent);
        g.setFont (suite::fonts::withTracking (suite::fonts::ui (11.0f, suite::fonts::Weight::bold), 1.1f));
        g.drawText (title.toUpperCase(), padding, 10, getWidth() - 2 * padding, 16, juce::Justification::centredLeft);
    }

private:
    void place (juce::Component& control, int controlHeight)
    {
        rows.emplace_back (&control, controlHeight);
        addAndMakeVisible (control);
    }

    juce::AudioProcessorValueTreeState& state;
    juce::String title;
    juce::Colour accent;
    std::vector<std::unique_ptr<suite::SegmentedControl>> segments;
    std::vector<std::unique_ptr<suite::KnobRow>> knobs;
    std::vector<std::pair<juce::Component*, int>> rows;
};
}

RumblerAudioProcessorEditor::RumblerAudioProcessorEditor (RumblerAudioProcessor& p)
    : AudioProcessorEditor (&p),
      rumblerProcessor (p),
      header ("RUMBLER", wordmarkFont(), "v" JucePlugin_VersionString),
      display (p)
{
    setLookAndFeel (&lookAndFeel);

    // Only the value fields take keyboard focus, and only while typing; everything else leaves keys to the host.
    setWantsKeyboardFocus (false);

    auto& pill = header.getPresetPill();
    pill.onPrevious = [this]
    {
        rumblerProcessor.previousPreset();
        syncPresetPill();
    };
    pill.onNext = [this]
    {
        rumblerProcessor.nextPreset();
        syncPresetPill();
    };
    pill.onNameClicked = [this] { showPresetMenu(); };
    addAndMakeVisible (header);
    addAndMakeVisible (display);

    auto& squelch = addLane ("Squelch", "single osc  \xc2\xb7  24 dB ladder", squelchColour, 2);
    addSegments (squelch, ids::sqWave, "Wave", 0, 0);
    addKnob (squelch, ids::sqTune, "Tune", 1, 0);
    addKnob (squelch, ids::sqCutoff, "Cutoff", 2, 0);
    addKnob (squelch, ids::sqResonance, "Resonance", 3, 0);
    addKnob (squelch, ids::sqEnvMod, "Env Mod", 4, 0);
    addKnob (squelch, ids::sqDecay, "Decay", 5, 0);
    addKnob (squelch, ids::sqAccent, "Accent", 0, 1);
    addKnob (squelch, ids::sqAmpDecay, "Amp Decay", 1, 1);
    activity = std::make_unique<rumbler::ui::ActivityBox> (p);
    squelch.addControl (*activity, 2, 1, 3, suite::sizes::knobDiameter);
    addLevelAndMute (squelch, ids::sqLevel, ids::sqMute);

    auto& body = addLane ("Body", "two oscs  \xc2\xb7  multimode filter  \xc2\xb7  LFO", bodyColour, 3);
    addSegments (body, ids::bdOsc1Wave, "Osc 1", 0, 0, 2);
    addSegments (body, ids::bdOsc2Wave, "Osc 2", 2, 0, 2);
    addKnob (body, ids::bdOsc2Semi, "Osc 2 Tune", 4, 0);
    addKnob (body, ids::bdOscMix, "Osc Mix", 5, 0);
    addSegments (body, ids::bdFilterType, "Filter", 0, 1, 2);
    addKnob (body, ids::bdCutoff, "Cutoff", 2, 1);
    addKnob (body, ids::bdResonance, "Resonance", 3, 1);
    addKnob (body, ids::bdEnvAmount, "Env Amt", 4, 1);
    addKnob (body, ids::bdPulseWidth, "Pulse Width", 5, 1);
    addEnvelope (body, "Filter Env", { ids::bdFilterAttack, ids::bdFilterDecay, ids::bdFilterSustain, ids::bdFilterRelease }, 0, 2);
    addEnvelope (body, "Amp Env", { ids::bdAmpAttack, ids::bdAmpDecay, ids::bdAmpSustain, ids::bdAmpRelease }, 2, 2);
    // Free rate and synced division share a place; LFO Sync picks which one shows.
    lfoRate = &addKnob (body, ids::lfoRate, "LFO Rate", 4, 2);
    lfoDivision = &addKnob (body, ids::lfoDivision, "LFO Rate", 4, 2);
    addKnob (body, ids::lfoDepth, "LFO Depth", 5, 2);
    addLevelAndMute (body, ids::bdLevel, ids::bdMute);
    moreButton = std::make_unique<rumbler::ui::TitleButton> ("Body Settings", "LFO shape, sync, target and retrigger, and Osc 2 fine tune", bodyColour);
    moreButton->onClick = [this] { showPanel (createMorePanel(), *moreButton); };
    body.addTitleControl (*moreButton, rumbler::ui::TitleButton::width);

    auto& sub = addLane ("Sub", "clean  \xc2\xb7  mono  \xc2\xb7  skips drive", subColour, 2);
    addSegments (sub, ids::subWave, "Wave", 0, 0);
    addSegments (sub, ids::subOctave, "Octave", 1, 0);
    addKnob (sub, ids::subDrive, "Drive", 2, 0);
    addSegments (sub, ids::subLowCut, "Low Cut", 3, 0, 2);
    addEnvelope (sub, "Sub Env", { ids::subAttack, ids::subDecay, ids::subSustain, ids::subRelease }, 0, 1);
    subNote = std::make_unique<rumbler::ui::Note> ("No filter here: the sub stays a pure, mono sine or triangle under the other two layers.");
    sub.addControl (*subNote, 2, 1, 4, suite::sizes::knobDiameter);
    addLevelAndMute (sub, ids::subLevel, ids::subMute);

    auto& drive = addCard ("Drive", driveColour);
    addCardKnob (drive, ids::driveAmount, "Amount");
    addCardKnob (drive, ids::driveTone, "Tone");
    addCardKnob (drive, ids::driveMix, "Mix");
    addCardSegments (drive, ids::driveSubThru, "Sub Thru");
    driveNote = std::make_unique<rumbler::ui::Note> ("Squelch + Body mix. Sub joins after, unless Sub Thru is on.");
    drive.addAndMakeVisible (*driveNote);

    auto& output = addCard ("Output", outputColour);
    addCardKnob (output, ids::glide, "Glide");
    addCardKnob (output, ids::outputLevel, "Level");
    voiceButton = std::make_unique<rumbler::ui::TitleButton> ("Voice Settings", "Glide mode, accent threshold, velocity, bend range and mod wheel", outputColour);
    voiceButton->onClick = [this] { showPanel (createVoicePanel(), *voiceButton); };
    output.addAndMakeVisible (*voiceButton);

    for (int i = 0; i < 3; ++i)
    {
        glyphs.push_back (std::make_unique<suite::FlowGlyph> (suite::FlowGlyph::Kind::chevron));
        addAndMakeVisible (*glyphs.back());
    }

    lfoSyncAttachment = std::make_unique<juce::ParameterAttachment> (*p.state.getParameter (ids::lfoSync),
                                                                     [this] (float value) { updateLfoRateKnob (value >= 0.5f); });
    lfoSyncAttachment->sendInitialUpdate();

    setSize (width, height);
    syncPresetPill();
    startTimerHz (4);
}

RumblerAudioProcessorEditor::~RumblerAudioProcessorEditor()
{
    setLookAndFeel (nullptr);
}

void RumblerAudioProcessorEditor::timerCallback()
{
    // The modified mark follows knob moves and host automation.
    syncPresetPill();
}

void RumblerAudioProcessorEditor::updateLfoRateKnob (bool synced)
{
    lfoRate->setVisible (! synced);
    lfoDivision->setVisible (synced);
}

rumbler::ui::Lane& RumblerAudioProcessorEditor::addLane (const char* title, const char* description, juce::Colour accent, int)
{
    lanes.push_back (std::make_unique<rumbler::ui::Lane> (static_cast<int> (lanes.size()) + 1, title,
                                                          juce::String::fromUTF8 (description), accent));
    addAndMakeVisible (*lanes.back());
    return *lanes.back();
}

suite::KnobRow& RumblerAudioProcessorEditor::addKnob (rumbler::ui::Lane& lane, const char* parameterId, const char* name, int column, int row)
{
    knobs.push_back (std::make_unique<suite::KnobRow> (rumblerProcessor.state, parameterId, name, lane.getAccent()));
    lane.addControl (*knobs.back(), column, row, 1, suite::KnobRow::height, 0);
    return *knobs.back();
}

void RumblerAudioProcessorEditor::addSegments (rumbler::ui::Lane& lane, const char* parameterId, const char* caption, int column, int row, int span)
{
    segments.push_back (std::make_unique<suite::SegmentedControl> (rumblerProcessor.state, parameterId, caption, lane.getAccent()));
    lane.addControl (*segments.back(), column, row, span, suite::SegmentedControl::height);
}

void RumblerAudioProcessorEditor::addEnvelope (rumbler::ui::Lane& lane, const char* name, const std::array<const char*, 4>& parameterIds,
                                               int column, int row)
{
    envelopes.push_back (std::make_unique<rumbler::ui::EnvelopeGroup> (rumblerProcessor.state, name, parameterIds, lane.getAccent()));
    lane.addControl (*envelopes.back(), column, row, 2, rumbler::ui::EnvelopeGroup::height);
}

void RumblerAudioProcessorEditor::addLevelAndMute (rumbler::ui::Lane& lane, const char* levelId, const char* muteId)
{
    auto button = std::make_unique<juce::TextButton> ("M");
    button->setClickingTogglesState (true);
    button->setTitle (lane.getTitle() + " Mute");
    button->setTooltip ("Mute this layer");
    button->setWantsKeyboardFocus (false);
    button->setColour (juce::TextButton::buttonColourId, suite::colours::segmentFill);
    button->setColour (juce::TextButton::buttonOnColourId, lane.getAccent().withAlpha (0.25f));
    button->setColour (juce::TextButton::textColourOffId, suite::colours::muted);
    button->setColour (juce::TextButton::textColourOnId, lane.getAccent());
    muteAttachments.push_back (std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (rumblerProcessor.state, muteId, *button));
    lane.addTitleControl (*button, muteWidth);
    muteButtons.push_back (std::move (button));

    levels.push_back (std::make_unique<rumbler::ui::LevelControl> (rumblerProcessor.state, levelId, lane.getAccent()));
    levels.back()->setTitle (lane.getTitle() + " Level");
    lane.addTitleControl (*levels.back(), rumbler::ui::LevelControl::width);
}

suite::ModuleCard& RumblerAudioProcessorEditor::addCard (const char* title, juce::Colour accent)
{
    cards.push_back (std::make_unique<suite::ModuleCard> (static_cast<int> (lanes.size() + cards.size()) + 1, title, accent));
    addAndMakeVisible (*cards.back());
    return *cards.back();
}

void RumblerAudioProcessorEditor::addCardKnob (suite::ModuleCard& card, const char* parameterId, const char* name)
{
    knobs.push_back (std::make_unique<suite::KnobRow> (rumblerProcessor.state, parameterId, name, card.getAccent()));
    card.addRow (*knobs.back(), suite::KnobRow::height);
}

void RumblerAudioProcessorEditor::addCardSegments (suite::ModuleCard& card, const char* parameterId, const char* caption)
{
    segments.push_back (std::make_unique<suite::SegmentedControl> (rumblerProcessor.state, parameterId, caption, card.getAccent()));
    card.addRow (*segments.back(), suite::SegmentedControl::height);
}

std::unique_ptr<juce::Component> RumblerAudioProcessorEditor::createMorePanel()
{
    auto panel = std::make_unique<SettingsPanel> (rumblerProcessor.state, "LFO and Osc 2", bodyColour);
    panel->addSegments (ids::lfoWave, "LFO Wave");
    panel->addSegments (ids::lfoTarget, "LFO Target");
    panel->addSegments (ids::lfoSync, "LFO Rate");
    panel->addSegments (ids::lfoRetrigger, "Restart on Each Note");
    panel->addKnob (ids::bdOsc2Fine, "Osc 2 Fine");
    panel->finish();
    return panel;
}

std::unique_ptr<juce::Component> RumblerAudioProcessorEditor::createVoicePanel()
{
    auto panel = std::make_unique<SettingsPanel> (rumblerProcessor.state, "Voice", outputColour);
    panel->addSegments (ids::glideMode, "Glide");
    panel->addSegments (ids::modWheelTarget, "Mod Wheel");
    panel->addKnob (ids::accentThreshold, "Accent At");
    panel->addKnob (ids::velocity, "Velocity");
    panel->addKnob (ids::bendRange, "Bend Range");
    panel->finish();
    return panel;
}

void RumblerAudioProcessorEditor::showPanel (std::unique_ptr<juce::Component> content, juce::Component& anchor)
{
    // Inside the editor, so it stays with the plug-in window in the host.
    juce::CallOutBox::launchAsynchronously (std::move (content), getLocalArea (&anchor, anchor.getLocalBounds()), this);
}

void RumblerAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (suite::colours::background);

    g.setColour (suite::colours::muted);
    g.setFont (suite::fonts::ui (11.0f));
    g.drawText (juce::String::fromUTF8 ("Play from any MIDI clip  \xc2\xb7  velocity 100+ accents  \xc2\xb7  overlapping notes slide  \xc2\xb7  "
                                        "double-click a knob to reset"),
                hintBounds, juce::Justification::centred);
}

void RumblerAudioProcessorEditor::resized()
{
    header.setBounds (headerBounds);
    display.setBounds (displayBounds);

    const int heights[] { squelchHeight, bodyHeight, subHeight };
    int y = columnsTop;
    for (size_t i = 0; i < lanes.size(); ++i)
    {
        lanes[i]->setBounds (laneX, y, laneWidth, heights[i]);
        // A chevron level with the middle of each lane's first row, pointing to the cards.
        glyphs[i]->setBounds (laneX + laneWidth, y + 83, suite::sizes::glyphGap, glyphHeight);
        y += heights[i] + stackGap;
    }

    const int driveHeight = squelchHeight + stackGap + bodyHeight;
    cards[0]->setBounds (cardX, columnsTop, suite::sizes::cardWidth, driveHeight);
    cards[1]->setBounds (cardX, columnsTop + driveHeight + stackGap, suite::sizes::cardWidth, subHeight);

    driveNote->setBounds (suite::sizes::cardPadding, driveHeight - 14 - 64, suite::sizes::cardWidth - 2 * suite::sizes::cardPadding, 64);
    voiceButton->setBounds (suite::sizes::cardWidth - suite::sizes::cardPadding - rumbler::ui::TitleButton::width, 12, rumbler::ui::TitleButton::width, 20);
}

// Presets, as in Chopper and Kicker.

void RumblerAudioProcessorEditor::syncPresetPill()
{
    const auto name = rumblerProcessor.getPresetName();
    header.getPresetPill().setPreset (name.isEmpty() ? juce::String (rumbler::PresetLibrary::initName) : name,
                                      rumblerProcessor.isPresetModified(), false);
}

void RumblerAudioProcessorEditor::showPresetMenu()
{
    buildPresetMenu().showMenuAsync (juce::PopupMenu::Options().withTargetComponent (header.getPresetPill()),
                                     [safeThis = juce::Component::SafePointer (this)] (int result)
                                     {
                                         if (safeThis != nullptr)
                                             safeThis->handlePresetMenuResult (result);
                                     });
}

juce::PopupMenu RumblerAudioProcessorEditor::buildPresetMenu()
{
    auto& presets = rumblerProcessor.presets;
    presets.rescan(); // pick up files added or removed in the Finder

    const auto& names = presets.getNames();
    const int current = rumblerProcessor.getCurrentPresetIndex();
    juce::PopupMenu menu;
    menu.addSectionHeader ("User presets");
    if (names.isEmpty())
        menu.addItem (-1, "No presets yet", false);
    for (int i = 0; i < names.size(); ++i)
        menu.addItem (i + 1, names[i], true, i == current);

    const bool presetLoaded = current >= 0;
    menu.addSeparator();
    menu.addItem (saveItem, "Save", presetLoaded);
    menu.addItem (saveAsItem, juce::String::fromUTF8 ("Save As\xe2\x80\xa6"));
    menu.addItem (renameItem, juce::String::fromUTF8 ("Rename\xe2\x80\xa6"), presetLoaded);
    menu.addItem (deleteItem, juce::String::fromUTF8 ("Delete\xe2\x80\xa6"), presetLoaded);
    menu.addSeparator();
    menu.addItem (initItem, "Init");
    menu.addItem (revealItem, "Reveal Presets in Finder");
    return menu;
}

void RumblerAudioProcessorEditor::handlePresetMenuResult (int result)
{
    if (result == saveItem)
    {
        if (const auto saved = rumblerProcessor.savePreset (rumblerProcessor.getPresetName(), true); saved.failed())
            showError ("Save Preset", saved.getErrorMessage());
    }
    else if (result == saveAsItem)
    {
        beginSaveAs();
    }
    else if (result == renameItem)
    {
        beginRename();
    }
    else if (result == deleteItem)
    {
        beginDelete();
    }
    else if (result == initItem)
    {
        rumblerProcessor.initialise();
    }
    else if (result == revealItem)
    {
        const auto folder = rumblerProcessor.presets.getDirectory();
        if (folder.createDirectory().wasOk())
            folder.revealToUser();
    }
    else if (result >= 1 && result <= rumblerProcessor.presets.size())
    {
        if (const auto loaded = rumblerProcessor.loadPreset (result - 1); loaded.failed())
            showError ("Load Preset", loaded.getErrorMessage());
    }
    syncPresetPill();
}

void RumblerAudioProcessorEditor::showDialog (std::unique_ptr<juce::AlertWindow> dialog, std::function<void (int)> onResult)
{
    if (activeDialog != nullptr)
        activeDialog->exitModalState (0);

    // Shown inside the editor rather than as a separate window, so it stays with the plug-in in the host.
    addAndMakeVisible (*dialog);
    dialog->setCentrePosition (getLocalBounds().getCentre());
    activeDialog = dialog.get();
    dialog.release()->enterModalState (true, juce::ModalCallbackFunction::create (std::move (onResult)), true);
}

void RumblerAudioProcessorEditor::showError (const juce::String& title, const juce::String& message)
{
    auto dialog = std::make_unique<juce::AlertWindow> (title, message, juce::MessageBoxIconType::WarningIcon, this);
    dialog->addButton ("OK", 0, juce::KeyPress (juce::KeyPress::returnKey));
    showDialog (std::move (dialog), [] (int) {});
}

void RumblerAudioProcessorEditor::beginSaveAs (const juce::String& proposedName, const juce::String& error)
{
    juce::String name = proposedName;
    if (name.isEmpty())
        name = rumblerProcessor.getPresetName();

    auto dialog = std::make_unique<juce::AlertWindow> ("Save Preset", error.isNotEmpty() ? error : "Save the current sound as a preset.",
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

void RumblerAudioProcessorEditor::finishSaveAs (const juce::String& proposedName)
{
    auto& presets = rumblerProcessor.presets;
    juce::String name;
    if (const auto valid = rumbler::PresetLibrary::validateName (proposedName, name); valid.failed())
    {
        beginSaveAs (proposedName, valid.getErrorMessage());
        return;
    }

    presets.rescan();
    if (const int existing = presets.indexOf (name); existing >= 0)
    {
        // Name the existing preset as it is spelled on disk, which may differ in case from what was typed.
        auto dialog = std::make_unique<juce::AlertWindow> ("Replace Preset",
                                                           "A preset called \"" + presets.getNames()[existing] + "\" already exists. Replace it?",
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

    if (const auto saved = rumblerProcessor.savePreset (name, false); saved.failed())
        beginSaveAs (name, saved.getErrorMessage());
    syncPresetPill();
}

void RumblerAudioProcessorEditor::finishOverwrite (const juce::String& name)
{
    if (const auto saved = rumblerProcessor.savePreset (name, true); saved.failed())
        beginSaveAs (name, saved.getErrorMessage());
    syncPresetPill();
}

void RumblerAudioProcessorEditor::beginRename (const juce::String& proposedName, const juce::String& error)
{
    if (rumblerProcessor.getCurrentPresetIndex() < 0)
        return;

    const auto current = rumblerProcessor.getPresetName();
    auto dialog = std::make_unique<juce::AlertWindow> ("Rename Preset", error.isNotEmpty() ? error : "Rename \"" + current + "\".",
                                                       juce::MessageBoxIconType::NoIcon, this);
    dialog->addTextEditor ("name", proposedName.isNotEmpty() ? proposedName : current, "Name");
    dialog->addButton ("Rename", 1, juce::KeyPress (juce::KeyPress::returnKey));
    dialog->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    auto* window = dialog.get();
    showDialog (std::move (dialog), [safeThis = juce::Component::SafePointer (this), window] (int result)
    {
        if (safeThis != nullptr && result == 1)
            safeThis->finishRename (window->getTextEditorContents ("name"));
    });
}

void RumblerAudioProcessorEditor::finishRename (const juce::String& name)
{
    if (const auto renamed = rumblerProcessor.renameCurrentPreset (name); renamed.failed())
        beginRename (name, renamed.getErrorMessage());
    syncPresetPill();
}

void RumblerAudioProcessorEditor::beginDelete()
{
    if (rumblerProcessor.getCurrentPresetIndex() < 0)
        return;

    auto dialog = std::make_unique<juce::AlertWindow> ("Delete Preset",
                                                       "Delete the preset \"" + rumblerProcessor.getPresetName()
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

void RumblerAudioProcessorEditor::finishDelete()
{
    if (const auto removed = rumblerProcessor.deleteCurrentPreset(); removed.failed())
        showError ("Delete Preset", removed.getErrorMessage());
    syncPresetPill();
}
