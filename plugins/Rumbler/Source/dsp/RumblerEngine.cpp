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
    drive.prepare (sampleRate);
    lfo.prepare (sampleRate);

    for (auto* smoother : { &squelchGain, &bodyGain, &subGain, &outputGain, &lfoDepth, &wheel })
        smoother->reset (sampleRate, mixerSmoothingSeconds);
    lfoDepth.setCurrentAndTargetValue (params.lfo.depth);
    wheel.setCurrentAndTargetValue (wheel.getTargetValue());
    velocityGain.reset (sampleRate, velocitySmoothingSeconds);
    bendSemitones.reset (sampleRate, bendSmoothingSeconds);

    velocityGain.setCurrentAndTargetValue (1.0f);
    bendSemitones.setCurrentAndTargetValue (bendPosition * params.voice.bendRangeSemitones);
    hasPlayed = false;
    sliding = false;
    lastNote = -1;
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
    drive.setParams (params.drive);
    lfo.setWave (params.lfo.wave);
    lfo.setRateHz (params.lfo.sync ? syncedRateHz (params.lfo.division, tempoBpm) : static_cast<double> (params.lfo.rateHz));
    lfoDepth.setTargetValue (params.lfo.depth);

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

void RumblerEngine::modWheel (int value)
{
    wheel.setTargetValue (std::clamp (value, 0, 127) / 127.0f);
}

void RumblerEngine::setTempo (double bpm)
{
    if (bpm > 0.0)
        tempoBpm = bpm;
    if (params.lfo.sync)
        lfo.setRateHz (syncedRateHz (params.lfo.division, tempoBpm));
}

void RumblerEngine::allNotesOff()
{
    tracker.reset();
    sliding = false;
    squelch.noteRelease();
    body.noteRelease();
    sub.noteRelease();
}

void RumblerEngine::allSoundOff()
{
    tracker.reset();
    sliding = false;
    drive.reset();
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
            if (params.lfo.retrigger)
                lfo.retrigger();
            hasPlayed = true;
            lastNote = decision.note;
            sliding = false;
            break;

        case NoteDecision::Action::slide:
            moveTo (decision.note, true);
            setVelocity (decision.velocity, decision.accent);
            squelch.noteSlide (decision.accent);
            lastNote = decision.note;
            sliding = true;
            break;

        case NoteDecision::Action::release:
            sliding = false;
            squelch.noteRelease();
            body.noteRelease();
            sub.noteRelease();
            break;
    }
}

void RumblerEngine::render (float* output, int numSamples)
{
    render (output, numSamples, LayerOutputs {});
}

void RumblerEngine::render (float* output, int numSamples, const LayerOutputs& layers)
{
    for (int i = 0; i < numSamples; ++i)
    {
        lfoValue = lfo.next();
        const float wheelAmount = wheel.getNextValue();
        float depth = lfoDepth.getNextValue();
        if (params.voice.modWheelTarget == ModWheelTarget::lfoDepth)
            depth += wheelAmount * (1.0f - depth);
        const float lfoAmount = lfoValue * depth;
        const float wheelOctaves = params.voice.modWheelTarget == ModWheelTarget::cutoff ? wheelAmount * wheelCutoffOctaves : 0.0f;

        const auto target = params.lfo.target;
        const float squelchOctaves = wheelOctaves + (target == LfoTarget::squelchCutoff ? lfoAmount * lfoCutoffOctaves : 0.0f);
        const float bodyOctaves = wheelOctaves + (target == LfoTarget::bodyCutoff ? lfoAmount * lfoCutoffOctaves : 0.0f);
        const float pulseWidthOffset = target == LfoTarget::pulseWidth ? lfoAmount * lfoPulseWidth : 0.0f;
        const double pitchOffset = target == LfoTarget::pitch ? static_cast<double> (lfoAmount * lfoPitchSemitones) : 0.0;

        const double pitch = glide.next() + bendSemitones.getNextValue() + pitchOffset;
        const float velocity = velocityGain.getNextValue();

        const float squelchOut = squelch.render (pitch, squelchOctaves) * squelchGain.getNextValue();
        const float bodyOut = body.render (pitch, bodyOctaves, pulseWidthOffset) * bodyGain.getNextValue();
        const float subOut = sub.render (pitch) * subGain.getNextValue();

        const float mixed = params.drive.subThru ? drive.process (squelchOut + bodyOut + subOut)
                                                 : drive.process (squelchOut + bodyOut) + subOut;
        const float gain = velocity * outputGain.getNextValue() * outputTrim;
        output[i] = mixed * gain;

        if (layers.squelch != nullptr)
            layers.squelch[i] = squelchOut * gain;
        if (layers.body != nullptr)
            layers.body[i] = bodyOut * gain;
        if (layers.sub != nullptr)
            layers.sub[i] = subOut * gain;
    }
}
}
