#include "PluginProcessor.h"
#include "PluginEditor.h"

RumblerAudioProcessor::RumblerAudioProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "RumblerState", rumbler::createParameterLayout()),
      parameters (state)
{
}

double RumblerAudioProcessor::getTailLengthSeconds() const
{
    const auto maximum = [this] (const char* id) { return state.getParameter (id)->convertFrom0to1 (1.0f); };
    const float longestRelease = std::max (maximum (rumbler::paramIds::bdAmpRelease), maximum (rumbler::paramIds::subRelease));
    return rumbler::releaseLengthMs (longestRelease) / 1000.0 + 0.05;
}

void RumblerAudioProcessor::prepareToPlay (double sampleRate, int)
{
    engine.setParams (parameters.read());
    engine.prepare (sampleRate);
}

bool RumblerAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainInputChannelSet().isDisabled()
        && layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void RumblerAudioProcessor::handleMidi (const juce::MidiMessage& message)
{
    if (message.isNoteOn())
        engine.noteOn (message.getNoteNumber(), message.getVelocity());
    else if (message.isNoteOff())
        engine.noteOff (message.getNoteNumber());
    else if (message.isPitchWheel())
        engine.pitchWheel (message.getPitchWheelValue());
    else if (message.isAllSoundOff())
        engine.allSoundOff();
    else if (message.isAllNotesOff())
        engine.allNotesOff();
}

void RumblerAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;

    buffer.clear();
    engine.setParams (parameters.read());

    float* left = buffer.getWritePointer (0);
    const int numSamples = buffer.getNumSamples();
    int position = 0;

    // Render up to each event so notes start and end on their exact sample.
    for (const auto metadata : midi)
    {
        const int eventPosition = juce::jlimit (position, numSamples, metadata.samplePosition);
        engine.render (left + position, eventPosition - position);
        position = eventPosition;
        handleMidi (metadata.getMessage());
    }

    engine.render (left + position, numSamples - position);

    for (int channel = 1; channel < buffer.getNumChannels(); ++channel)
        buffer.copyFrom (channel, 0, buffer, 0, 0, numSamples);
}

juce::AudioProcessorEditor* RumblerAudioProcessor::createEditor()
{
    return new RumblerAudioProcessorEditor (*this);
}

void RumblerAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    const auto copy = state.copyState();
    if (const auto xml = copy.createXml())
        copyXmlToBinary (*xml, destData);
}

void RumblerAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    const auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml != nullptr && xml->hasTagName (state.state.getType()))
        state.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new RumblerAudioProcessor();
}
