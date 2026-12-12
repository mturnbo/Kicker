#include "PluginEditor.h"
#include "PluginProcessor.h"

namespace
{
namespace ids = kicker::paramIds;
namespace colours = kicker::ui::colours;

// Layout, in plug-in pixels. Both knob rows end at the display's right edge (x 744).
constexpr int headerHeight = 52;
// The display panel holds the waveform on the left and the spectrum on the right; the divider lines up
// with the gap before the Click panel and the Play pad.
const juce::Rectangle<int> displayBounds { 16, 68, 728, 144 };
constexpr int displayDividerX = 475;
const juce::Rectangle<int> presetBoxBounds { 256, 12, 200, 28 };
constexpr int rowHeight = 124;
constexpr int row1 = 228;
constexpr int row2 = 368;
constexpr int knobTop = 28;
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
    presetBox.setWantsKeyboardFocus (false);

    previousButton.setTooltip ("Previous preset");
    nextButton.setTooltip ("Next preset");
    previousButton.onClick = [this] { kickerProcessor.previousPreset(); syncPresetBox(); };
    nextButton.onClick = [this] { kickerProcessor.nextPreset(); syncPresetBox(); };
    addAndMakeVisible (previousButton);
    addAndMakeVisible (nextButton);

    presetBox.setTitle ("Preset");
    presetBox.addItemList (kickerProcessor.presets.names(), 1);
    presetBox.onChange = [this]
    {
        const int selected = presetBox.getSelectedItemIndex();
        if (selected >= 0 && selected != kickerProcessor.presets.currentIndex())
            kickerProcessor.loadPreset (selected);
    };
    addAndMakeVisible (presetBox);
    syncPresetBox();

    addAndMakeVisible (waveform);
    waveform.onRendered = [this] (const std::vector<float>& signal, double sampleRate, const kicker::KickParams& params)
    {
        spectrum.setSignal (signal, sampleRate, params);
    };
    spectrum.setSignal (waveform.getWaveform(), kicker::ui::WaveformDisplay::renderSampleRate, p.currentParams());
    addAndMakeVisible (spectrum);

    sections.push_back ({ "Body", { 16, row1, 261, rowHeight },
                          { addKnob (ids::tune, "Tune"), addKnob (ids::shape, "Shape"), addKnob (ids::decay, "Decay") } });
    sections.push_back ({ "Pitch sweep", { 293, row1, 174, rowHeight },
                          { addKnob (ids::sweep, "Sweep"), addKnob (ids::sweepTime, "Time") } });
    sections.push_back ({ "Click", { 483, row1, 261, rowHeight },
                          { addKnob (ids::clickLevel, "Level"), addKnob (ids::clickTone, "Tone"), addKnob (ids::clickLength, "Length") } });
    sections.push_back ({ "Drive", { 16, row2, 174, rowHeight },
                          { addKnob (ids::drive, "Drive"), addKnob (ids::driveMode, "Mode") } });
    sections.push_back ({ "Output", { 206, row2, 261, rowHeight },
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
    const juce::Rectangle<int> footer (16, row2 + rowHeight, 728, height - row2 - rowHeight);
    g.setColour (colours::muted);
    g.setFont (kicker::ui::font (kicker::ui::sizes::valueFont));
    g.drawText ("Every MIDI note plays the same kick", footer, juce::Justification::centredLeft);
    g.drawText (juce::String::fromUTF8 ("Double-click a knob to reset  \xc2\xb7  Shift-drag for fine control  \xc2\xb7  "
                                        "Double-click a value to type it"),
                footer, juce::Justification::centredRight);
}

void KickerAudioProcessorEditor::resized()
{
    presetBox.setBounds (presetBoxBounds);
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

    playPad.setBounds (483, row2, 261, rowHeight);
}

void KickerAudioProcessorEditor::syncPresetBox()
{
    presetBox.setSelectedItemIndex (kickerProcessor.presets.currentIndex(), juce::dontSendNotification);
}

void KickerAudioProcessorEditor::timerCallback()
{
    // The host can change programs or reload state behind the editor's back.
    if (presetBox.getSelectedItemIndex() != kickerProcessor.presets.currentIndex())
        syncPresetBox();

    const auto hits = kickerProcessor.getHitCount();
    if (hits != lastHitCount)
    {
        lastHitCount = hits;
        playPad.flash();
        waveform.flashPlayhead();
    }
}
