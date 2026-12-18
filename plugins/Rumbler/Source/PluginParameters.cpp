#include "PluginParameters.h"

#include "dsp/Lfo.h"

namespace rumbler
{
namespace
{
constexpr int parameterVersion = 1;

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
    return juce::String (juce::roundToInt (hz)) + " Hz";
}

float textToHz (const juce::String& text)
{
    const float value = text.getFloatValue();
    return text.containsIgnoreCase ("k") ? value * 1000.0f : value;
}

juce::String msToText (float ms, int)
{
    if (ms >= 1000.0f)
        return juce::String (ms / 1000.0f, 2) + " s";
    return juce::String (ms, ms < 10.0f ? 1 : 0) + " ms";
}

float textToMs (const juce::String& text)
{
    // "250", "250 ms" and "0.25 s" are all 250 ms.
    const float value = text.getFloatValue();
    const bool seconds = text.containsIgnoreCase ("s") && ! text.containsIgnoreCase ("ms");
    return seconds ? value * 1000.0f : value;
}

juce::String semitonesToText (float st, int)
{
    const int value = juce::roundToInt (st);
    return (value > 0 ? "+" : "") + juce::String (value) + " st";
}

juce::String centsToText (float ct, int) { return (ct > 0.05f ? "+" : "") + juce::String (ct, 1) + " ct"; }
juce::String percentToText (float pct, int) { return juce::String (juce::roundToInt (pct)) + " %"; }
juce::String signedPercentToText (float pct, int)
{
    const int value = juce::roundToInt (pct);
    return (value > 0 ? "+" : "") + juce::String (value) + " %";
}

juce::String levelToText (float db, int)
{
    if (db <= minLevelDb)
        return "-inf dB";
    return juce::String (db, 1) + " dB";
}

float textToLevel (const juce::String& text)
{
    return text.containsIgnoreCase ("inf") ? minLevelDb : text.getFloatValue();
}

juce::String lfoHzToText (float hz, int) { return juce::String (hz, hz < 1.0f ? 2 : 1) + " Hz"; }

juce::String dbToText (float db, int) { return juce::String (db, 1) + " dB"; }
juce::String integerToText (float value, int) { return juce::String (juce::roundToInt (value)); }
juce::String bendToText (float st, int) { return juce::String::fromUTF8 ("\xc2\xb1") + juce::String (juce::roundToInt (st)) + " st"; }

float textToFloat (const juce::String& text) { return text.getFloatValue(); }

std::unique_ptr<juce::AudioParameterFloat> makeFloat (const char* id,
                                                      const char* name,
                                                      juce::NormalisableRange<float> range,
                                                      float defaultValue,
                                                      const char* label,
                                                      juce::String (*toText) (float, int),
                                                      float (*fromText) (const juce::String&) = textToFloat)
{
    return std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { id, parameterVersion },
                                                        name,
                                                        range,
                                                        defaultValue,
                                                        juce::AudioParameterFloatAttributes()
                                                            .withLabel (label)
                                                            .withStringFromValueFunction (toText)
                                                            .withValueFromStringFunction (fromText));
}

std::unique_ptr<juce::AudioParameterChoice> makeChoice (const char* id, const char* name, const juce::StringArray& choices, int defaultIndex)
{
    return std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { id, parameterVersion }, name, choices, defaultIndex);
}

std::unique_ptr<juce::AudioParameterBool> makeBool (const char* id, const char* name, bool defaultValue)
{
    return std::make_unique<juce::AudioParameterBool> (juce::ParameterID { id, parameterVersion }, name, defaultValue);
}

std::unique_ptr<juce::AudioParameterFloat> makeLevel (const char* id, const char* name, float defaultDb)
{
    return makeFloat (id, name, skewedRange (minLevelDb, 6.0f, -12.0f, 0.1f), defaultDb, "dB", levelToText, textToLevel);
}

void addAdsr (juce::AudioProcessorValueTreeState::ParameterLayout& layout,
              const char* attackId, const char* decayId, const char* sustainId, const char* releaseId,
              const juce::String& prefix, const AdsrParams& defaults)
{
    const auto name = [&prefix] (const char* stage) { return (prefix + " " + stage).toStdString(); };
    layout.add (makeFloat (attackId, name ("Attack").c_str(), skewedRange (0.5f, 3000.0f, 50.0f), defaults.attackMs, "ms", msToText, textToMs));
    layout.add (makeFloat (decayId, name ("Decay").c_str(), skewedRange (5.0f, 5000.0f, 400.0f), defaults.decayMs, "ms", msToText, textToMs));
    layout.add (makeFloat (sustainId, name ("Sustain").c_str(), { 0.0f, 100.0f }, defaults.sustain * 100.0f, "%", percentToText));
    layout.add (makeFloat (releaseId, name ("Release").c_str(), skewedRange (5.0f, 5000.0f, 300.0f), defaults.releaseMs, "ms", msToText, textToMs));
}

std::atomic<float>* getRaw (juce::AudioProcessorValueTreeState& state, const char* id)
{
    auto* value = state.getRawParameterValue (id);
    jassert (value != nullptr);
    return value;
}

int choiceIndex (const std::atomic<float>* value, int numChoices)
{
    return juce::jlimit (0, numChoices - 1, juce::roundToInt (value->load()));
}
}

juce::StringArray lfoDivisionNames()
{
    return { "1/32", "1/16", "1/8", "1/4", "1/2", "1 bar", "2 bars", "4 bars" };
}

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    namespace ids = paramIds;
    const RumblerParams defaults;
    const auto& sq = defaults.squelch;
    const auto& bd = defaults.body;
    const auto& sub = defaults.sub;
    const auto& voice = defaults.voice;
    const juce::StringArray waves { "Saw", "Square", "Pulse", "Triangle" };

    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add (makeChoice (ids::sqWave, "Squelch Wave", { "Saw", "Square" }, static_cast<int> (sq.wave)));
    layout.add (makeFloat (ids::sqTune, "Squelch Tune", { -12.0f, 12.0f, 1.0f }, sq.tuneSemitones, "st", semitonesToText));
    layout.add (makeFloat (ids::sqCutoff, "Squelch Cutoff", skewedRange (20.0f, 12000.0f, 500.0f), sq.cutoffHz, "Hz", hzToText, textToHz));
    layout.add (makeFloat (ids::sqResonance, "Squelch Resonance", { 0.0f, 100.0f }, sq.resonance * 100.0f, "%", percentToText));
    layout.add (makeFloat (ids::sqEnvMod, "Squelch Env Mod", { 0.0f, 100.0f }, sq.envMod * 100.0f, "%", percentToText));
    layout.add (makeFloat (ids::sqDecay, "Squelch Decay", skewedRange (30.0f, 2500.0f, 300.0f), sq.decayMs, "ms", msToText, textToMs));
    layout.add (makeFloat (ids::sqAccent, "Squelch Accent", { 0.0f, 100.0f }, sq.accent * 100.0f, "%", percentToText));
    layout.add (makeFloat (ids::sqAmpDecay, "Squelch Amp Decay", skewedRange (30.0f, 3000.0f, 500.0f), sq.ampDecayMs, "ms", msToText, textToMs));
    layout.add (makeLevel (ids::sqLevel, "Squelch Level", sq.levelDb));
    layout.add (makeBool (ids::sqMute, "Squelch Mute", sq.mute));

    layout.add (makeChoice (ids::bdOsc1Wave, "Body Osc 1 Wave", waves, static_cast<int> (bd.osc1)));
    layout.add (makeChoice (ids::bdOsc2Wave, "Body Osc 2 Wave", waves, static_cast<int> (bd.osc2)));
    layout.add (makeFloat (ids::bdOsc2Semi, "Body Osc 2 Semi", { -24.0f, 24.0f, 1.0f }, bd.osc2Semitones, "st", semitonesToText));
    layout.add (makeFloat (ids::bdOsc2Fine, "Body Osc 2 Fine", { -50.0f, 50.0f }, bd.osc2Cents, "ct", centsToText));
    layout.add (makeFloat (ids::bdOscMix, "Body Osc Mix", { 0.0f, 100.0f }, bd.oscMix * 100.0f, "%", percentToText));
    layout.add (makeFloat (ids::bdPulseWidth, "Body Pulse Width", { 5.0f, 95.0f }, bd.pulseWidth * 100.0f, "%", percentToText));
    layout.add (makeChoice (ids::bdFilterType, "Body Filter Type", { "LP 12", "LP 24", "BP", "HP" }, static_cast<int> (bd.filterMode)));
    layout.add (makeFloat (ids::bdCutoff, "Body Cutoff", skewedRange (20.0f, 18000.0f, 1000.0f), bd.cutoffHz, "Hz", hzToText, textToHz));
    layout.add (makeFloat (ids::bdResonance, "Body Resonance", { 0.0f, 100.0f }, bd.resonance * 100.0f, "%", percentToText));
    layout.add (makeFloat (ids::bdEnvAmount, "Body Env Amount", { -100.0f, 100.0f }, bd.envAmount * 100.0f, "%", signedPercentToText));
    addAdsr (layout, ids::bdFilterAttack, ids::bdFilterDecay, ids::bdFilterSustain, ids::bdFilterRelease, "Body Filter", bd.filterEnv);
    addAdsr (layout, ids::bdAmpAttack, ids::bdAmpDecay, ids::bdAmpSustain, ids::bdAmpRelease, "Body Amp", bd.ampEnv);
    layout.add (makeLevel (ids::bdLevel, "Body Level", bd.levelDb));
    layout.add (makeBool (ids::bdMute, "Body Mute", bd.mute));

    layout.add (makeChoice (ids::subWave, "Sub Wave", { "Sine", "Triangle" }, static_cast<int> (sub.wave)));
    layout.add (makeChoice (ids::subOctave, "Sub Octave", { "0", "-1" }, sub.octave < 0 ? 1 : 0));
    addAdsr (layout, ids::subAttack, ids::subDecay, ids::subSustain, ids::subRelease, "Sub", sub.env);
    layout.add (makeFloat (ids::subDrive, "Sub Drive", { 0.0f, 100.0f }, sub.drive * 100.0f, "%", percentToText));
    layout.add (makeChoice (ids::subLowCut, "Sub Low Cut", { "Off", "20 Hz", "30 Hz" }, static_cast<int> (sub.lowCut)));
    layout.add (makeLevel (ids::subLevel, "Sub Level", sub.levelDb));
    layout.add (makeBool (ids::subMute, "Sub Mute", sub.mute));

    layout.add (makeFloat (ids::glide, "Glide", skewedRange (0.0f, 500.0f, 80.0f), voice.glideMs, "ms", msToText, textToMs));
    layout.add (makeChoice (ids::glideMode, "Glide Mode", { "Legato", "Always" }, static_cast<int> (voice.glideMode)));
    layout.add (makeFloat (ids::accentThreshold, "Accent Threshold", { 1.0f, 127.0f, 1.0f }, static_cast<float> (voice.accentThreshold), "", integerToText));
    layout.add (makeFloat (ids::bendRange, "Bend Range", { 1.0f, 12.0f, 1.0f }, voice.bendRangeSemitones, "st", bendToText));
    layout.add (makeFloat (ids::velocity, "Velocity", { 0.0f, 100.0f }, voice.velocityAmount * 100.0f, "%", percentToText));
    layout.add (makeFloat (ids::outputLevel, "Output Level", { -24.0f, 6.0f, 0.1f }, defaults.outputLevelDb, "dB", dbToText));
    layout.add (makeChoice (ids::modWheelTarget, "Mod Wheel", { "Off", "Cutoff", "LFO Depth" }, static_cast<int> (voice.modWheelTarget)));

    const auto& drive = defaults.drive;
    layout.add (makeFloat (ids::driveAmount, "Drive Amount", { 0.0f, 100.0f }, drive.amount * 100.0f, "%", percentToText));
    layout.add (makeFloat (ids::driveTone, "Drive Tone", skewedRange (500.0f, 18000.0f, 4000.0f), drive.toneHz, "Hz", hzToText, textToHz));
    layout.add (makeFloat (ids::driveMix, "Drive Mix", { 0.0f, 100.0f }, drive.mix * 100.0f, "%", percentToText));
    layout.add (makeChoice (ids::driveSubThru, "Drive Sub Thru", { "Off", "On" }, drive.subThru ? 1 : 0));

    const auto& lfo = defaults.lfo;
    layout.add (makeChoice (ids::lfoWave, "LFO Wave", { "Sine", "Triangle", "Saw", "Square", "S&H" }, static_cast<int> (lfo.wave)));
    layout.add (makeFloat (ids::lfoRate, "LFO Rate", skewedRange (Lfo::minRateHz, Lfo::maxRateHz, 2.0f), lfo.rateHz, "Hz", lfoHzToText, textToHz));
    layout.add (makeChoice (ids::lfoSync, "LFO Sync", { "Free", "Sync" }, lfo.sync ? 1 : 0));
    layout.add (makeChoice (ids::lfoDivision, "LFO Division", lfoDivisionNames(), lfo.division));
    layout.add (makeChoice (ids::lfoRetrigger, "LFO Retrigger", { "Off", "On" }, lfo.retrigger ? 1 : 0));
    layout.add (makeFloat (ids::lfoDepth, "LFO Depth", { 0.0f, 100.0f }, lfo.depth * 100.0f, "%", percentToText));
    layout.add (makeChoice (ids::lfoTarget, "LFO Target", { "Body Cutoff", "Squelch Cutoff", "Pitch", "Pulse Width" }, static_cast<int> (lfo.target)));

    return layout;
}

AdsrParams ParameterReader::Adsr::read() const
{
    return { attack->load(), decay->load(), sustain->load() / 100.0f, release->load() };
}

ParameterReader::ParameterReader (juce::AudioProcessorValueTreeState& state)
    : sqWave (getRaw (state, paramIds::sqWave)),
      sqTune (getRaw (state, paramIds::sqTune)),
      sqCutoff (getRaw (state, paramIds::sqCutoff)),
      sqResonance (getRaw (state, paramIds::sqResonance)),
      sqEnvMod (getRaw (state, paramIds::sqEnvMod)),
      sqDecay (getRaw (state, paramIds::sqDecay)),
      sqAccent (getRaw (state, paramIds::sqAccent)),
      sqAmpDecay (getRaw (state, paramIds::sqAmpDecay)),
      sqLevel (getRaw (state, paramIds::sqLevel)),
      sqMute (getRaw (state, paramIds::sqMute)),
      bdOsc1Wave (getRaw (state, paramIds::bdOsc1Wave)),
      bdOsc2Wave (getRaw (state, paramIds::bdOsc2Wave)),
      bdOsc2Semi (getRaw (state, paramIds::bdOsc2Semi)),
      bdOsc2Fine (getRaw (state, paramIds::bdOsc2Fine)),
      bdOscMix (getRaw (state, paramIds::bdOscMix)),
      bdPulseWidth (getRaw (state, paramIds::bdPulseWidth)),
      bdFilterType (getRaw (state, paramIds::bdFilterType)),
      bdCutoff (getRaw (state, paramIds::bdCutoff)),
      bdResonance (getRaw (state, paramIds::bdResonance)),
      bdEnvAmount (getRaw (state, paramIds::bdEnvAmount)),
      bdFilterEnv { getRaw (state, paramIds::bdFilterAttack), getRaw (state, paramIds::bdFilterDecay),
                    getRaw (state, paramIds::bdFilterSustain), getRaw (state, paramIds::bdFilterRelease) },
      bdAmpEnv { getRaw (state, paramIds::bdAmpAttack), getRaw (state, paramIds::bdAmpDecay),
                 getRaw (state, paramIds::bdAmpSustain), getRaw (state, paramIds::bdAmpRelease) },
      bdLevel (getRaw (state, paramIds::bdLevel)),
      bdMute (getRaw (state, paramIds::bdMute)),
      subWave (getRaw (state, paramIds::subWave)),
      subOctave (getRaw (state, paramIds::subOctave)),
      subEnv { getRaw (state, paramIds::subAttack), getRaw (state, paramIds::subDecay),
               getRaw (state, paramIds::subSustain), getRaw (state, paramIds::subRelease) },
      subDrive (getRaw (state, paramIds::subDrive)),
      subLowCut (getRaw (state, paramIds::subLowCut)),
      subLevel (getRaw (state, paramIds::subLevel)),
      subMute (getRaw (state, paramIds::subMute)),
      glide (getRaw (state, paramIds::glide)),
      glideMode (getRaw (state, paramIds::glideMode)),
      accentThreshold (getRaw (state, paramIds::accentThreshold)),
      bendRange (getRaw (state, paramIds::bendRange)),
      velocity (getRaw (state, paramIds::velocity)),
      outputLevel (getRaw (state, paramIds::outputLevel)),
      modWheelTarget (getRaw (state, paramIds::modWheelTarget)),
      driveAmount (getRaw (state, paramIds::driveAmount)),
      driveTone (getRaw (state, paramIds::driveTone)),
      driveMix (getRaw (state, paramIds::driveMix)),
      driveSubThru (getRaw (state, paramIds::driveSubThru)),
      lfoWave (getRaw (state, paramIds::lfoWave)),
      lfoRate (getRaw (state, paramIds::lfoRate)),
      lfoSync (getRaw (state, paramIds::lfoSync)),
      lfoDivision (getRaw (state, paramIds::lfoDivision)),
      lfoRetrigger (getRaw (state, paramIds::lfoRetrigger)),
      lfoDepth (getRaw (state, paramIds::lfoDepth)),
      lfoTarget (getRaw (state, paramIds::lfoTarget))
{
}

RumblerParams ParameterReader::read() const
{
    RumblerParams p;

    auto& sq = p.squelch;
    sq.wave = static_cast<SquelchWave> (choiceIndex (sqWave, 2));
    sq.tuneSemitones = sqTune->load();
    sq.cutoffHz = sqCutoff->load();
    sq.resonance = sqResonance->load() / 100.0f;
    sq.envMod = sqEnvMod->load() / 100.0f;
    sq.decayMs = sqDecay->load();
    sq.accent = sqAccent->load() / 100.0f;
    sq.ampDecayMs = sqAmpDecay->load();
    sq.levelDb = sqLevel->load();
    sq.mute = sqMute->load() >= 0.5f;

    auto& bd = p.body;
    bd.osc1 = static_cast<Waveform> (choiceIndex (bdOsc1Wave, 4));
    bd.osc2 = static_cast<Waveform> (choiceIndex (bdOsc2Wave, 4));
    bd.osc2Semitones = bdOsc2Semi->load();
    bd.osc2Cents = bdOsc2Fine->load();
    bd.oscMix = bdOscMix->load() / 100.0f;
    bd.pulseWidth = bdPulseWidth->load() / 100.0f;
    bd.filterMode = static_cast<FilterMode> (choiceIndex (bdFilterType, 4));
    bd.cutoffHz = bdCutoff->load();
    bd.resonance = bdResonance->load() / 100.0f;
    bd.envAmount = bdEnvAmount->load() / 100.0f;
    bd.filterEnv = bdFilterEnv.read();
    bd.ampEnv = bdAmpEnv.read();
    bd.levelDb = bdLevel->load();
    bd.mute = bdMute->load() >= 0.5f;

    auto& sub = p.sub;
    sub.wave = static_cast<SubWave> (choiceIndex (subWave, 2));
    sub.octave = choiceIndex (subOctave, 2) == 1 ? -1 : 0;
    sub.env = subEnv.read();
    sub.drive = subDrive->load() / 100.0f;
    sub.lowCut = static_cast<LowCut> (choiceIndex (subLowCut, 3));
    sub.levelDb = subLevel->load();
    sub.mute = subMute->load() >= 0.5f;

    auto& voice = p.voice;
    voice.glideMs = glide->load();
    voice.glideMode = static_cast<GlideMode> (choiceIndex (glideMode, 2));
    voice.accentThreshold = juce::roundToInt (accentThreshold->load());
    voice.bendRangeSemitones = bendRange->load();
    voice.velocityAmount = velocity->load() / 100.0f;
    voice.modWheelTarget = static_cast<ModWheelTarget> (choiceIndex (modWheelTarget, 3));
    p.outputLevelDb = outputLevel->load();

    auto& drive = p.drive;
    drive.amount = driveAmount->load() / 100.0f;
    drive.toneHz = driveTone->load();
    drive.mix = driveMix->load() / 100.0f;
    drive.subThru = driveSubThru->load() >= 0.5f;

    auto& lfo = p.lfo;
    lfo.wave = static_cast<LfoWave> (choiceIndex (lfoWave, 5));
    lfo.rateHz = lfoRate->load();
    lfo.sync = lfoSync->load() >= 0.5f;
    lfo.division = choiceIndex (lfoDivision, numLfoDivisions);
    lfo.retrigger = lfoRetrigger->load() >= 0.5f;
    lfo.depth = lfoDepth->load() / 100.0f;
    lfo.target = static_cast<LfoTarget> (choiceIndex (lfoTarget, 4));

    return p;
}
}
