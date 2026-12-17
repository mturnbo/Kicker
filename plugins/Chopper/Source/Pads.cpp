#include "Pads.h"

namespace chopper
{
namespace
{
constexpr int parameterVersion = 1;

// A skewed range that snaps to steps of 1 / stepsPerUnit. JUCE's own interval snapping adds float error
// (-60 + 0.1 * 600 isn't 0), so this rounds in a way that keeps defaults and typed values such as 0 dB exact.
juce::NormalisableRange<float> skewedRange (float min, float max, float centre, float stepsPerUnit)
{
    juce::NormalisableRange<float> shape (min, max);
    shape.setSkewForCentre (centre);
    const float skew = shape.skew;
    return { min, max,
             [skew] (float start, float end, float proportion) { return start + (end - start) * std::pow (proportion, 1.0f / skew); },
             [skew] (float start, float end, float value) { return std::pow ((value - start) / (end - start), skew); },
             [stepsPerUnit] (float start, float end, float value)
             { return juce::jlimit (start, end, std::round (value * stepsPerUnit) / stepsPerUnit); } };
}

juce::String signedText (float value, const char* unit)
{
    const int rounded = juce::roundToInt (value);
    return (rounded > 0 ? "+" : "") + juce::String (rounded) + " " + unit;
}

juce::String semitonesToText (float st, int) { return signedText (st, "st"); }
juce::String centsToText (float ct, int) { return signedText (ct, "ct"); }
juce::String percentToText (float pct, int) { return juce::String (juce::roundToInt (pct)) + " %"; }
// Whole milliseconds as "2 ms", fractions under 10 ms as "2.5 ms".
juce::String msToText (float ms, int)
{
    const bool whole = juce::exactlyEqual (ms, std::round (ms));
    return juce::String (ms, whole || ms >= 10.0f ? 0 : 1) + " ms";
}

juce::String volumeToText (float db, int)
{
    if (db <= minVolumeDb)
        return "-inf dB";
    return juce::String (db, 1) + " dB";
}

float textToVolume (const juce::String& text)
{
    if (text.containsIgnoreCase ("inf"))
        return minVolumeDb;
    return text.getFloatValue();
}

juce::String panToText (float pan, int)
{
    const int rounded = juce::roundToInt (pan);
    if (rounded == 0)
        return "C";
    return (rounded < 0 ? "L" : "R") + juce::String (std::abs (rounded));
}

float textToPan (const juce::String& text)
{
    const auto trimmed = text.trim();
    if (trimmed.startsWithIgnoreCase ("C"))
        return 0.0f;
    const float amount = std::abs (trimmed.retainCharacters ("0123456789.").getFloatValue());
    if (trimmed.startsWithIgnoreCase ("L"))
        return -amount;
    if (trimmed.startsWithIgnoreCase ("R"))
        return amount;
    return trimmed.getFloatValue();
}

juce::String hzToText (float hz, int)
{
    if (hz >= 1000.0f)
        return juce::String (hz / 1000.0f, 1) + " kHz";
    return juce::String (juce::roundToInt (hz)) + " Hz";
}

float textToHz (const juce::String& text)
{
    const float value = text.getFloatValue();
    return text.containsIgnoreCase ("k") ? value * 1000.0f : value;
}

float textToFloat (const juce::String& text) { return text.getFloatValue(); }

juce::String parameterName (int pad, const char* name)
{
    return "Pad " + juce::String (pad + 1) + " " + name;
}

std::unique_ptr<juce::AudioParameterFloat> makeFloat (int pad, const char* id, const char* name,
                                                      juce::NormalisableRange<float> range, float defaultValue,
                                                      const char* label, juce::String (*toText) (float, int),
                                                      float (*fromText) (const juce::String&) = textToFloat)
{
    return std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { padParameterId (pad, id), parameterVersion },
                                                        parameterName (pad, name), range, defaultValue,
                                                        juce::AudioParameterFloatAttributes()
                                                            .withLabel (label)
                                                            .withStringFromValueFunction (toText)
                                                            .withValueFromStringFunction (fromText));
}

std::unique_ptr<juce::AudioParameterChoice> makeChoice (int pad, const char* id, const char* name,
                                                        const juce::StringArray& choices)
{
    return std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { padParameterId (pad, id), parameterVersion },
                                                         parameterName (pad, name), choices, 0);
}

std::atomic<float>* getRaw (juce::AudioProcessorValueTreeState& state, int pad, const char* id)
{
    auto* value = state.getRawParameterValue (padParameterId (pad, id));
    jassert (value != nullptr);
    return value;
}
}

int padForNote (int midiNote)
{
    const int pad = midiNote - firstPadNote;
    return juce::isPositiveAndBelow (pad, numPads) ? pad : -1;
}

juce::String noteNameForPad (int pad)
{
    // Live calls note 36 C1, so middle C (60) is C3.
    return juce::MidiMessage::getMidiNoteName (firstPadNote + pad, true, true, 3);
}

Slice nextDefaultSlice (int pad, const Slices& slices, const std::vector<double>& onsets, double sampleLengthSeconds)
{
    double start = 0.0;
    for (int lower = pad - 1; lower >= 0; --lower)
        if (const auto& slice = slices[static_cast<size_t> (lower)]; ! slice.isEmpty())
        {
            start = slice.end;
            break;
        }
    // A sample shorter than the minimum slice can still be one slice, all of it.
    const double minLength = juce::jmin (minSliceSeconds, sampleLengthSeconds);
    if (sampleLengthSeconds <= 0.0 || start > sampleLengthSeconds - minLength)
        return {};

    double end = start + fallbackSliceSeconds;
    const auto next = std::find_if (onsets.begin(), onsets.end(), [start, minLength] (double onset) { return onset >= start + minLength; });
    if (next != onsets.end())
        end = *next;
    return { start, juce::jmin (end, sampleLengthSeconds) };
}

Slices firstSlices (const std::vector<double>& onsets, double sampleLengthSeconds)
{
    Slices slices {};
    if (sampleLengthSeconds > 0.0)
        slices[0] = nextDefaultSlice (0, slices, onsets, sampleLengthSeconds);
    return slices;
}

std::optional<double> nearestTarget (double time, const std::vector<double>& targets, double radius)
{
    // Targets are in order, so on a tie the earlier one wins.
    std::optional<double> best;
    for (const auto target : targets)
        if (const double distance = std::abs (target - time); distance <= radius && (! best.has_value() || distance < std::abs (*best - time)))
            best = target;
    return best;
}

double snapToNearest (double time, const std::vector<double>& targets, double radius)
{
    return nearestTarget (time, targets, radius).value_or (time);
}

Slice dragSlice (Slice original, SliceHandle handle, double delta, double sampleLength,
                 const std::vector<double>& snapTargets, double snapRadius)
{
    const double minLength = juce::jmin (minSliceSeconds, sampleLength);
    switch (handle)
    {
        case SliceHandle::start:
        {
            const double start = snapToNearest (original.start + delta, snapTargets, snapRadius);
            return { juce::jlimit (0.0, original.end - minLength, start), original.end };
        }
        case SliceHandle::end:
        {
            const double end = snapToNearest (original.end + delta, snapTargets, snapRadius);
            return { original.start, juce::jlimit (original.start + minLength, sampleLength, end) };
        }
        case SliceHandle::body:
        {
            // Whichever edge has a target nearer to it snaps; on a tie, the start.
            const double length = original.end - original.start;
            double start = original.start + delta;
            const auto startTarget = nearestTarget (start, snapTargets, snapRadius);
            const auto endTarget = nearestTarget (start + length, snapTargets, snapRadius);
            const bool useStart = startTarget.has_value()
                               && (! endTarget.has_value() || std::abs (*startTarget - start) <= std::abs (*endTarget - (start + length)));
            if (useStart)
                start = *startTarget;
            else if (endTarget.has_value())
                start = *endTarget - length;
            start = juce::jlimit (0.0, juce::jmax (0.0, sampleLength - length), start);
            return { start, start + length };
        }
    }
    return original;
}

juce::String padParameterId (int pad, const char* name)
{
    return "pad" + juce::String (pad + 1) + "_" + name;
}

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    const PadSettings defaults;
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    for (int pad = 0; pad < numPads; ++pad)
    {
        auto group = std::make_unique<juce::AudioProcessorParameterGroup> ("pad" + juce::String (pad + 1),
                                                                            "Pad " + juce::String (pad + 1), " | ");
        group->addChild (makeFloat (pad, padParam::pitch, "Pitch", { -24.0f, 24.0f, 1.0f }, defaults.pitch, "st", semitonesToText));
        group->addChild (makeFloat (pad, padParam::fine, "Fine", { -100.0f, 100.0f, 1.0f }, defaults.fine, "ct", centsToText));
        group->addChild (makeChoice (pad, padParam::direction, "Direction", { "Fwd", "Rev" }));
        group->addChild (makeFloat (pad, padParam::volume, "Volume", skewedRange (minVolumeDb, 6.0f, -12.0f, 10.0f), defaults.volumeDb,
                                    "dB", volumeToText, textToVolume));
        group->addChild (makeFloat (pad, padParam::pan, "Pan", { -100.0f, 100.0f, 1.0f }, defaults.pan, "", panToText, textToPan));
        group->addChild (makeFloat (pad, padParam::fadeIn, "Fade In", skewedRange (0.0f, 500.0f, 50.0f, 10.0f), defaults.fadeInMs, "ms", msToText));
        group->addChild (makeFloat (pad, padParam::fadeOut, "Fade Out", skewedRange (0.0f, 2000.0f, 200.0f, 10.0f), defaults.fadeOutMs, "ms", msToText));
        group->addChild (makeChoice (pad, padParam::filterType, "Filter Type", { "LP", "HP" }));
        group->addChild (makeFloat (pad, padParam::cutoff, "Cutoff", skewedRange (minCutoff, maxCutoff, 1000.0f, 1.0f), defaults.cutoff,
                                    "Hz", hzToText, textToHz));
        group->addChild (makeFloat (pad, padParam::resonance, "Res", { 0.0f, 100.0f }, defaults.resonance, "%", percentToText));
        group->addChild (makeFloat (pad, padParam::velSens, "Vel Sens", { 0.0f, 100.0f }, defaults.velSens, "%", percentToText));
        group->addChild (makeChoice (pad, padParam::mode, "Mode", { "One-shot", "Gate" }));
        group->addChild (makeChoice (pad, padParam::choke, "Choke Group", { "Off", "A", "B", "C" }));
        layout.add (std::move (group));
    }
    return layout;
}

PadParameterReader::PadParameterReader (juce::AudioProcessorValueTreeState& state)
{
    for (int pad = 0; pad < numPads; ++pad)
        raw[static_cast<size_t> (pad)] = { getRaw (state, pad, padParam::pitch),      getRaw (state, pad, padParam::fine),
                                           getRaw (state, pad, padParam::direction),  getRaw (state, pad, padParam::volume),
                                           getRaw (state, pad, padParam::pan),        getRaw (state, pad, padParam::fadeIn),
                                           getRaw (state, pad, padParam::fadeOut),    getRaw (state, pad, padParam::filterType),
                                           getRaw (state, pad, padParam::cutoff),     getRaw (state, pad, padParam::resonance),
                                           getRaw (state, pad, padParam::velSens),    getRaw (state, pad, padParam::mode),
                                           getRaw (state, pad, padParam::choke) };
}

void PadParameterReader::read (std::array<PadSettings, numPads>& out) const noexcept
{
    for (size_t pad = 0; pad < out.size(); ++pad)
    {
        const auto& r = raw[pad];
        auto& s = out[pad];
        s.pitch = r.pitch->load (std::memory_order_relaxed);
        s.fine = r.fine->load (std::memory_order_relaxed);
        s.reverse = r.direction->load (std::memory_order_relaxed) > 0.5f;
        s.volumeDb = r.volume->load (std::memory_order_relaxed);
        s.pan = r.pan->load (std::memory_order_relaxed);
        s.fadeInMs = r.fadeIn->load (std::memory_order_relaxed);
        s.fadeOutMs = r.fadeOut->load (std::memory_order_relaxed);
        s.highPass = r.filterType->load (std::memory_order_relaxed) > 0.5f;
        s.cutoff = r.cutoff->load (std::memory_order_relaxed);
        s.resonance = r.resonance->load (std::memory_order_relaxed);
        s.velSens = r.velSens->load (std::memory_order_relaxed);
        s.gate = r.mode->load (std::memory_order_relaxed) > 0.5f;
        s.chokeGroup = juce::roundToInt (r.choke->load (std::memory_order_relaxed));
    }
}
}
