#include "PluginParameters.h"

namespace kicker
{
namespace
{
constexpr int parameterVersion = 1;
// Parameters added after 0.10.0 (Hold, Tail, Tail Decay) get a higher version, so AU hosts treat them as new.
constexpr int addedAfter0100Version = 2;

juce::NormalisableRange<float> skewedRange (float min, float max, float centre, float interval = 0.0f)
{
    juce::NormalisableRange<float> range (min, max, interval);
    range.setSkewForCentre (centre);
    return range;
}

juce::String hzToText (float hz, int)
{
    if (hz >= 1000.0f)
        return juce::String (hz / 1000.0f, hz >= 10000.0f ? 1 : 2) + " kHz";
    return juce::String (hz, 1) + " Hz";
}

float textToHz (const juce::String& text)
{
    const float value = text.getFloatValue();
    return text.containsIgnoreCase ("k") ? value * 1000.0f : value;
}

juce::String msToText (float ms, int) { return juce::String (ms, ms < 10.0f ? 1 : 0) + " ms"; }
juce::String semitonesToText (float st, int) { return juce::String (st, 1) + " st"; }
juce::String percentToText (float pct, int) { return juce::String (juce::roundToInt (pct)) + " %"; }

// Tail: "0 %" exactly when the tail is off (below minTailLevel, tested the same way as ParameterReader
// scales it); an active tail always shows a non-zero plain number that reads back as an active tail.
juce::String tailPercentToText (float pct, int)
{
    if (pct / 100.0f < minTailLevel)
        return "0 %";
    if (pct < 0.1f)
        return juce::String (pct, 4).trimCharactersAtEnd ("0") + " %"; // "0.01" to "0.0999", never scientific
    if (pct < 9.95f) // anything that would round to "10.0"
        return juce::String (pct, 1) + " %";
    return percentToText (pct, 0);
}
juce::String dbToText (float db, int) { return juce::String (db, 1) + " dB"; }

float textToFloat (const juce::String& text) { return text.getFloatValue(); }

std::unique_ptr<juce::AudioParameterFloat> makeFloat (const char* id,
                                                      const char* name,
                                                      juce::NormalisableRange<float> range,
                                                      float defaultValue,
                                                      const char* label,
                                                      juce::String (*toText) (float, int),
                                                      float (*fromText) (const juce::String&) = textToFloat,
                                                      int version = parameterVersion)
{
    return std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { id, version },
                                                        name,
                                                        range,
                                                        defaultValue,
                                                        juce::AudioParameterFloatAttributes()
                                                            .withLabel (label)
                                                            .withStringFromValueFunction (toText)
                                                            .withValueFromStringFunction (fromText));
}

std::atomic<float>* getRaw (juce::AudioProcessorValueTreeState& state, const char* id)
{
    auto* value = state.getRawParameterValue (id);
    jassert (value != nullptr);
    return value;
}
}

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    const KickParams defaults;
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add (makeFloat (paramIds::tune, "Tune", skewedRange (30.0f, 120.0f, 55.0f), defaults.tuneHz, "Hz", hzToText, textToHz));
    layout.add (makeFloat (paramIds::shape, "Shape", { 0.0f, 100.0f }, defaults.shape * 100.0f, "%", percentToText));
    layout.add (makeFloat (paramIds::decay, "Decay", skewedRange (50.0f, 1500.0f, 300.0f), defaults.decayMs, "ms", msToText));
    layout.add (makeFloat (paramIds::sweep, "Sweep", { 0.0f, 48.0f }, defaults.sweepSemitones, "st", semitonesToText));
    layout.add (makeFloat (paramIds::sweepTime, "Sweep Time", skewedRange (5.0f, 300.0f, 40.0f), defaults.sweepTimeMs, "ms", msToText));
    layout.add (makeFloat (paramIds::clickLevel, "Click Level", { 0.0f, 100.0f }, defaults.clickLevel * 100.0f, "%", percentToText));
    layout.add (makeFloat (paramIds::clickTone, "Click Tone", skewedRange (1000.0f, 12000.0f, 4000.0f), defaults.clickToneHz, "Hz", hzToText, textToHz));
    layout.add (makeFloat (paramIds::clickLength, "Click Length", skewedRange (1.0f, 20.0f, 6.0f), defaults.clickLengthMs, "ms", msToText));
    layout.add (makeFloat (paramIds::drive, "Drive", { 0.0f, 100.0f }, defaults.drive * 100.0f, "%", percentToText));
    layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { paramIds::driveMode, parameterVersion },
                                                              "Drive Mode",
                                                              juce::StringArray { "Soft", "Hard", "Fold" },
                                                              static_cast<int> (defaults.driveMode)));
    layout.add (makeFloat (paramIds::tone, "Tone", skewedRange (200.0f, 20000.0f, 2000.0f), defaults.toneHz, "Hz", hzToText, textToHz));
    layout.add (makeFloat (paramIds::level, "Level", { -24.0f, 6.0f, 0.1f }, defaults.levelDb, "dB", dbToText));
    layout.add (makeFloat (paramIds::velSens, "Vel Sens", { 0.0f, 100.0f }, defaults.velocitySensitivity * 100.0f, "%", percentToText));
    layout.add (makeFloat (paramIds::hold, "Hold", skewedRange (0.0f, 200.0f, 40.0f), defaults.holdMs, "ms", msToText, textToFloat, addedAfter0100Version));
    layout.add (makeFloat (paramIds::tailLevel, "Tail", skewedRange (0.0f, 100.0f, 15.0f), defaults.tailLevel * 100.0f, "%", tailPercentToText, textToFloat, addedAfter0100Version));
    layout.add (makeFloat (paramIds::tailDecay, "Tail Decay", skewedRange (50.0f, 3000.0f, 600.0f), defaults.tailDecayMs, "ms", msToText, textToFloat, addedAfter0100Version));

    return layout;
}

ParameterReader::ParameterReader (juce::AudioProcessorValueTreeState& state)
    : tune (getRaw (state, paramIds::tune)),
      shape (getRaw (state, paramIds::shape)),
      decay (getRaw (state, paramIds::decay)),
      sweep (getRaw (state, paramIds::sweep)),
      sweepTime (getRaw (state, paramIds::sweepTime)),
      clickLevel (getRaw (state, paramIds::clickLevel)),
      clickTone (getRaw (state, paramIds::clickTone)),
      clickLength (getRaw (state, paramIds::clickLength)),
      drive (getRaw (state, paramIds::drive)),
      driveMode (getRaw (state, paramIds::driveMode)),
      tone (getRaw (state, paramIds::tone)),
      level (getRaw (state, paramIds::level)),
      velSens (getRaw (state, paramIds::velSens)),
      hold (getRaw (state, paramIds::hold)),
      tailLevel (getRaw (state, paramIds::tailLevel)),
      tailDecay (getRaw (state, paramIds::tailDecay))
{
}

KickParams ParameterReader::read() const
{
    KickParams p;
    p.tuneHz = tune->load();
    p.shape = shape->load() / 100.0f;
    p.holdMs = hold->load();
    p.decayMs = decay->load();
    p.tailLevel = tailLevel->load() / 100.0f;
    p.tailDecayMs = tailDecay->load();
    p.sweepSemitones = sweep->load();
    p.sweepTimeMs = sweepTime->load();
    p.clickLevel = clickLevel->load() / 100.0f;
    p.clickToneHz = clickTone->load();
    p.clickLengthMs = clickLength->load();
    p.drive = drive->load() / 100.0f;
    p.driveMode = static_cast<DriveMode> (juce::jlimit (0, 2, juce::roundToInt (driveMode->load())));
    p.toneHz = tone->load();
    p.levelDb = level->load();
    p.velocitySensitivity = velSens->load() / 100.0f;
    return p;
}
}
