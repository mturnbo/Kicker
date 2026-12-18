#include "PluginEditor.h"
#include "PluginProcessor.h"

#include "BinaryData.h"

namespace
{
namespace ids = rumbler::paramIds;

// Layout, in plug-in pixels.
const juce::Rectangle<int> headerBounds { 16, 11, 878, 30 };
constexpr int lanesTop = 56;
constexpr int laneGap = 8;
constexpr int muteWidth = 22;

// Layer colours, as in the screen draft.
const juce::Colour squelchColour = suite::palette::yellow;
const juce::Colour bodyColour = suite::palette::blue;
const juce::Colour subColour = suite::palette::violet;
const juce::Colour voiceColour = suite::palette::teal;

// Racing Sans One (SIL OFL 1.1, embedded from Resources/Fonts), used only for the RUMBLER wordmark.
juce::Font wordmarkFont()
{
    static const auto typeface = juce::Typeface::createSystemTypefaceFor (BinaryData::RacingSansOneRegular_ttf,
                                                                          BinaryData::RacingSansOneRegular_ttfSize);
    return juce::Font (juce::FontOptions (typeface).withHeight (26.0f));
}
}

RumblerAudioProcessorEditor::RumblerAudioProcessorEditor (RumblerAudioProcessor& p)
    : AudioProcessorEditor (&p),
      rumblerProcessor (p),
      header ("RUMBLER", wordmarkFont(), "v" JucePlugin_VersionString)
{
    setLookAndFeel (&lookAndFeel);

    // Only the value fields take keyboard focus, and only while typing; everything else leaves keys to the host.
    setWantsKeyboardFocus (false);

    // Presets arrive with the full screen (MTU-89).
    header.getPresetPill().setVisible (false);
    addAndMakeVisible (header);

    auto& squelch = addLane ("Squelch", "single osc  \xc2\xb7  24 dB ladder  \xc2\xb7  accent", squelchColour, 2);
    addSegments (squelch, ids::sqWave, "Wave", 0, 0);
    addKnob (squelch, ids::sqTune, "Tune", 1, 0);
    addKnob (squelch, ids::sqCutoff, "Cutoff", 2, 0);
    addKnob (squelch, ids::sqResonance, "Resonance", 3, 0);
    addKnob (squelch, ids::sqEnvMod, "Env Mod", 4, 0);
    addKnob (squelch, ids::sqDecay, "Decay", 5, 0);
    addKnob (squelch, ids::sqAccent, "Accent", 6, 0);
    addKnob (squelch, ids::sqAmpDecay, "Amp Decay", 0, 1);
    addKnob (squelch, ids::sqLevel, "Level", 6, 1);
    addMute (squelch, ids::sqMute);

    auto& body = addLane ("Body", "two oscs  \xc2\xb7  multimode filter", bodyColour, 4);
    addSegments (body, ids::bdOsc1Wave, "Osc 1", 0, 0, 2);
    addSegments (body, ids::bdOsc2Wave, "Osc 2", 2, 0, 2);
    addKnob (body, ids::bdOsc2Semi, "Osc 2 Semi", 4, 0);
    addKnob (body, ids::bdOsc2Fine, "Osc 2 Fine", 5, 0);
    addKnob (body, ids::bdOscMix, "Osc Mix", 6, 0);
    addSegments (body, ids::bdFilterType, "Filter", 0, 1, 2);
    addKnob (body, ids::bdCutoff, "Cutoff", 2, 1);
    addKnob (body, ids::bdResonance, "Resonance", 3, 1);
    addKnob (body, ids::bdEnvAmount, "Env Amt", 4, 1);
    addKnob (body, ids::bdPulseWidth, "Pulse Width", 5, 1);
    addKnob (body, ids::bdLevel, "Level", 6, 1);
    addKnob (body, ids::bdFilterAttack, "Filter A", 0, 2);
    addKnob (body, ids::bdFilterDecay, "Filter D", 1, 2);
    addKnob (body, ids::bdFilterSustain, "Filter S", 2, 2);
    addKnob (body, ids::bdFilterRelease, "Filter R", 3, 2);
    addKnob (body, ids::bdAmpAttack, "Amp A", 0, 3);
    addKnob (body, ids::bdAmpDecay, "Amp D", 1, 3);
    addKnob (body, ids::bdAmpSustain, "Amp S", 2, 3);
    addKnob (body, ids::bdAmpRelease, "Amp R", 3, 3);
    addMute (body, ids::bdMute);

    auto& sub = addLane ("Sub", "clean  \xc2\xb7  mono  \xc2\xb7  joins after drive", subColour, 2);
    addSegments (sub, ids::subWave, "Wave", 0, 0);
    addSegments (sub, ids::subOctave, "Octave", 1, 0);
    addKnob (sub, ids::subDrive, "Drive", 2, 0);
    addSegments (sub, ids::subLowCut, "Low Cut", 3, 0, 2);
    addKnob (sub, ids::subLevel, "Level", 6, 0);
    addKnob (sub, ids::subAttack, "Attack", 0, 1);
    addKnob (sub, ids::subDecay, "Decay", 1, 1);
    addKnob (sub, ids::subSustain, "Sustain", 2, 1);
    addKnob (sub, ids::subRelease, "Release", 3, 1);
    addMute (sub, ids::subMute);

    auto& voice = addLane ("Voice", "mono  \xc2\xb7  last note wins  \xc2\xb7  overlapping notes slide", voiceColour, 1);
    addKnob (voice, ids::glide, "Glide", 0, 0);
    addSegments (voice, ids::glideMode, "Glide Mode", 1, 0);
    addKnob (voice, ids::accentThreshold, "Accent At", 2, 0);
    addKnob (voice, ids::velocity, "Velocity", 3, 0);
    addKnob (voice, ids::bendRange, "Bend", 4, 0);
    addKnob (voice, ids::outputLevel, "Output", 6, 0);

    setSize (width, height);
}

RumblerAudioProcessorEditor::~RumblerAudioProcessorEditor()
{
    setLookAndFeel (nullptr);
}

rumbler::ui::Lane& RumblerAudioProcessorEditor::addLane (const char* title, const char* description, juce::Colour accent, int rows)
{
    lanes.push_back (std::make_unique<rumbler::ui::Lane> (static_cast<int> (lanes.size()) + 1, title,
                                                          juce::String::fromUTF8 (description), accent));
    laneRows.push_back (rows);
    addAndMakeVisible (*lanes.back());
    return *lanes.back();
}

void RumblerAudioProcessorEditor::addKnob (rumbler::ui::Lane& lane, const char* parameterId, const char* name, int column, int row)
{
    knobs.push_back (std::make_unique<suite::KnobRow> (rumblerProcessor.state, parameterId, name, lane.getAccent()));
    lane.addControl (*knobs.back(), column, row, 1, suite::KnobRow::height);
}

void RumblerAudioProcessorEditor::addSegments (rumbler::ui::Lane& lane, const char* parameterId, const char* caption, int column, int row, int span)
{
    segments.push_back (std::make_unique<suite::SegmentedControl> (rumblerProcessor.state, parameterId, caption, lane.getAccent()));
    lane.addControl (*segments.back(), column, row, span, suite::SegmentedControl::height);
}

void RumblerAudioProcessorEditor::addMute (rumbler::ui::Lane& lane, const char* parameterId)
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
    muteAttachments.push_back (std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (rumblerProcessor.state, parameterId, *button));
    lane.setTitleControl (*button, muteWidth);
    muteButtons.push_back (std::move (button));
}

void RumblerAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (suite::colours::background);
}

void RumblerAudioProcessorEditor::resized()
{
    header.setBounds (headerBounds);

    int y = lanesTop;
    for (size_t i = 0; i < lanes.size(); ++i)
    {
        const int laneHeight = rumbler::ui::Lane::heightFor (laneRows[i]);
        lanes[i]->setBounds (headerBounds.getX(), y, headerBounds.getWidth(), laneHeight);
        y += laneHeight + laneGap;
    }
}
