#include "PluginProcessor.h"
#include "PluginEditor.h"

KickerAudioProcessor::KickerAudioProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "KickerState", kicker::createParameterLayout()),
      parameters (state)
{
}

void KickerAudioProcessor::prepareToPlay (double sampleRate, int)
{
    voice.setParams (parameters.read());
    voice.prepare (sampleRate);
}

bool KickerAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainInputChannelSet().isDisabled()
        && layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void KickerAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;

    buffer.clear();
    voice.setParams (parameters.read());

    float* left = buffer.getWritePointer (0);
    const int numSamples = buffer.getNumSamples();
    int position = 0;

    // The editor's Play pad sets this flag; the kick starts at the top of the block.
    if (auditionRequested.exchange (false))
    {
        voice.trigger (127);
        ++hitCount;
    }

    // Render up to each note-on so triggers are sample-accurate. Every note plays the same kick.
    for (const auto metadata : midi)
    {
        const auto message = metadata.getMessage();
        if (! message.isNoteOn())
            continue;

        const int eventPosition = juce::jlimit (position, numSamples, metadata.samplePosition);
        voice.render (left + position, eventPosition - position);
        position = eventPosition;
        voice.trigger (message.getVelocity());
        ++hitCount;
    }

    voice.render (left + position, numSamples - position);

    for (int channel = 1; channel < buffer.getNumChannels(); ++channel)
        buffer.copyFrom (channel, 0, buffer, 0, 0, numSamples);
}

int KickerAudioProcessor::getCurrentProgram()
{
    const int index = presets.currentIndex();
    return juce::isPositiveAndBelow (index, presets.numFactoryPresets()) ? index : 0;
}

void KickerAudioProcessor::setCurrentProgram (int index)
{
    if (juce::isPositiveAndBelow (index, presets.numFactoryPresets()))
        presets.load (index);
}

const juce::String KickerAudioProcessor::getProgramName (int index)
{
    return juce::isPositiveAndBelow (index, presets.numFactoryPresets()) ? presets.names()[index] : juce::String();
}

void KickerAudioProcessor::loadPreset (int index)
{
    presets.load (index);
    updateHostDisplay (ChangeDetails().withProgramChanged (true));
}

void KickerAudioProcessor::nextPreset()
{
    presets.next();
    updateHostDisplay (ChangeDetails().withProgramChanged (true));
}

void KickerAudioProcessor::previousPreset()
{
    presets.previous();
    updateHostDisplay (ChangeDetails().withProgramChanged (true));
}

juce::AudioProcessorEditor* KickerAudioProcessor::createEditor()
{
    return new KickerAudioProcessorEditor (*this);
}

void KickerAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    const auto copy = state.copyState();
    if (const auto xml = copy.createXml())
        copyXmlToBinary (*xml, destData);
}

void KickerAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    const auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml != nullptr && xml->hasTagName (state.state.getType()))
    {
        state.replaceState (juce::ValueTree::fromXml (*xml));
        presets.restoreFromState();
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new KickerAudioProcessor();
}
