#include "dsp/RumblerEngine.h"

#include <algorithm>

namespace rumbler
{
namespace
{
constexpr double mixerSmoothingSeconds = 0.02;
constexpr double velocitySmoothingSeconds = 0.005;
constexpr double bendSmoothingSeconds = 0.01;
}

void RumblerEngine::prepare (double sampleRate)
{
    tracker.reset();
    glide.prepare (sampleRate);
    squelch.prepare (sampleRate);
    body.prepare (sampleRate);
    sub.prepare (sampleRate);

    for (auto* smoother : { &squelchGain, &bodyGain, &subGain, &outputGain })
        smoother->reset (sampleRate, mixerSmoothingSeconds);
    velocityGain.reset (sampleRate, velocitySmoothingSeconds);
    bendSemitones.reset (sampleRate, bendSmoothingSeconds);

    velocityGain.setCurrentAndTargetValue (1.0f);
    bendSemitones.setCurrentAndTargetValue (bendPosition * params.voice.bendRangeSemitones);
    hasPlayed = false;
    snapMixer();
}

void RumblerEngine::snapMixer()
{
    squelchGain.setCurrentAndTargetValue (levelDbToGain (params.squelch.levelDb, params.squelch.mute));
    bodyGain.setCurrentAndTargetValue (levelDbToGain (params.body.levelDb, params.body.mute));
    subGain.setCurrentAndTargetValue (levelDbToGain (params.sub.levelDb, params.sub.mute));
    outputGain.setCurrentAndTargetValue (levelDbToGain (params.outputLevelDb, false));
}

void RumblerEngine::setParams (const RumblerParams& newParams)
{
    params = newParams;
    squelch.setParams (params.squelch);
    body.setParams (params.body);
    sub.setParams (params.sub);

    squelchGain.setTargetValue (levelDbToGain (params.squelch.levelDb, params.squelch.mute));
    bodyGain.setTargetValue (levelDbToGain (params.body.levelDb, params.body.mute));
    subGain.setTargetValue (levelDbToGain (params.sub.levelDb, params.sub.mute));
    outputGain.setTargetValue (levelDbToGain (params.outputLevelDb, false));
    bendSemitones.setTargetValue (bendPosition * params.voice.bendRangeSemitones);
}

void RumblerEngine::noteOn (int note, int velocity)
{
    apply (tracker.noteOn (note, velocity, params.voice.accentThreshold));
}

void RumblerEngine::noteOff (int note)
{
    apply (tracker.noteOff (note));
}

void RumblerEngine::pitchWheel (int value)
{
    bendPosition = std::clamp ((static_cast<float> (value) - 8192.0f) / 8192.0f, -1.0f, 1.0f);
    bendSemitones.setTargetValue (bendPosition * params.voice.bendRangeSemitones);
}

void RumblerEngine::allNotesOff()
{
    tracker.reset();
    squelch.noteRelease();
    body.noteRelease();
    sub.noteRelease();
}

void RumblerEngine::allSoundOff()
{
    tracker.reset();
    squelch.stop();
    body.stop();
    sub.stop();
}

void RumblerEngine::moveTo (int note, bool withGlide)
{
    if (withGlide)
        glide.glideTo (note, params.voice.glideMs);
    else
        glide.jumpTo (note);
}

void RumblerEngine::setVelocity (int velocity, bool accent)
{
    // Accented notes play at full level (the accent adds its own); below the threshold velocity sets the level.
    const float scaled = std::clamp (velocity, 0, 127) / 127.0f;
    velocityGain.setTargetValue (accent ? 1.0f : 1.0f - params.voice.velocityAmount * (1.0f - scaled));
}

void RumblerEngine::apply (const NoteDecision& decision)
{
    switch (decision.action)
    {
        case NoteDecision::Action::none:
            break;

        case NoteDecision::Action::start:
            moveTo (decision.note, params.voice.glideMode == GlideMode::always && hasPlayed);
            // A new note takes its velocity at once; only slides move smoothly to theirs.
            setVelocity (decision.velocity, decision.accent);
            velocityGain.setCurrentAndTargetValue (velocityGain.getTargetValue());
            squelch.noteStart (decision.accent);
            body.noteStart();
            sub.noteStart();
            hasPlayed = true;
            break;

        case NoteDecision::Action::slide:
            moveTo (decision.note, true);
            setVelocity (decision.velocity, decision.accent);
            squelch.noteSlide (decision.accent);
            break;

        case NoteDecision::Action::release:
            squelch.noteRelease();
            body.noteRelease();
            sub.noteRelease();
            break;
    }
}

void RumblerEngine::render (float* output, int numSamples)
{
    for (int i = 0; i < numSamples; ++i)
    {
        const double pitch = glide.next() + bendSemitones.getNextValue();
        const float velocity = velocityGain.getNextValue();

        const float layers = squelch.render (pitch) * squelchGain.getNextValue()
                           + body.render (pitch) * bodyGain.getNextValue();

        // Drive (MTU-89) goes here, on the Squelch + Body mix only.
        const float driven = layers;

        const float mixed = driven + sub.render (pitch) * subGain.getNextValue();
        output[i] = mixed * velocity * outputGain.getNextValue() * outputTrim;
    }
}
}
