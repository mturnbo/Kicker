#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
const juce::Identifier presetTag { "RumblerPreset" };
constexpr int presetFormatVersion = 1;
const juce::Identifier presetNameProperty { "presetName" };
constexpr int scratchSize = 512;
}

RumblerAudioProcessor::RumblerAudioProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "RumblerState", rumbler::createParameterLayout()),
      parameters (state)
{
    squelchScratch.resize (scratchSize);
    bodyScratch.resize (scratchSize);
    subScratch.resize (scratchSize);
    presetBaseline = currentParameterValues();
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
    scopeSampleRate.store (sampleRate, std::memory_order_relaxed);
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
    else if (message.isControllerOfType (1))
        engine.modWheel (message.getControllerValue());
    else if (message.isAllSoundOff())
        engine.allSoundOff();
    else if (message.isAllNotesOff())
        engine.allNotesOff();
}

void RumblerAudioProcessor::renderChunk (float* output, int numSamples)
{
    // Render in pieces no longer than the scratch buffers, capturing each layer for the scope as it goes.
    int write = scopeWrite.load (std::memory_order_relaxed);
    while (numSamples > 0)
    {
        const int count = std::min (numSamples, scratchSize);
        engine.render (output, count, { squelchScratch.data(), bodyScratch.data(), subScratch.data() });

        for (int i = 0; i < count; ++i)
        {
            const auto index = static_cast<size_t> (write);
            scope[0][index].store (output[i], std::memory_order_relaxed);
            scope[1][index].store (squelchScratch[static_cast<size_t> (i)], std::memory_order_relaxed);
            scope[2][index].store (bodyScratch[static_cast<size_t> (i)], std::memory_order_relaxed);
            scope[3][index].store (subScratch[static_cast<size_t> (i)], std::memory_order_relaxed);
            write = (write + 1) % scopeSize;
        }
        output += count;
        numSamples -= count;
    }
    scopeWrite.store (write, std::memory_order_release);
}

void RumblerAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;

    buffer.clear();
    if (auto* playHead = getPlayHead())
        if (const auto position = playHead->getPosition())
            if (const auto bpm = position->getBpm())
                engine.setTempo (*bpm);
    engine.setParams (parameters.read());

    float* left = buffer.getWritePointer (0);
    const int numSamples = buffer.getNumSamples();
    int position = 0;

    // Render up to each event so notes start and end on their exact sample.
    for (const auto metadata : midi)
    {
        const int eventPosition = juce::jlimit (position, numSamples, metadata.samplePosition);
        renderChunk (left + position, eventPosition - position);
        position = eventPosition;
        handleMidi (metadata.getMessage());
    }

    renderChunk (left + position, numSamples - position);

    for (int channel = 1; channel < buffer.getNumChannels(); ++channel)
        buffer.copyFrom (channel, 0, buffer, 0, 0, numSamples);

    activityNote.store (engine.getLastNote(), std::memory_order_relaxed);
    activitySounding.store (engine.getTracker().getNumHeld() > 0, std::memory_order_relaxed);
    activityAccent.store (engine.getSquelch().isAccented(), std::memory_order_relaxed);
    activitySlide.store (engine.isSliding(), std::memory_order_relaxed);
}

RumblerAudioProcessor::Activity RumblerAudioProcessor::getActivity() const
{
    return { activityNote.load (std::memory_order_relaxed), activitySounding.load (std::memory_order_relaxed),
             activityAccent.load (std::memory_order_relaxed), activitySlide.load (std::memory_order_relaxed) };
}

void RumblerAudioProcessor::copyScope (int channel, float* destination, int numSamples) const
{
    const auto& ring = scope[static_cast<size_t> (juce::jlimit (0, 3, channel))];
    numSamples = juce::jlimit (0, scopeSize, numSamples);
    const int end = scopeWrite.load (std::memory_order_acquire);
    for (int i = 0; i < numSamples; ++i)
    {
        const int index = (end - numSamples + i + scopeSize) % scopeSize;
        destination[i] = ring[static_cast<size_t> (index)].load (std::memory_order_relaxed);
    }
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
    {
        state.replaceState (juce::ValueTree::fromXml (*xml));
        // The Set as it was saved is what the preset compares against.
        presetBaseline = currentParameterValues();
    }
}

std::vector<float> RumblerAudioProcessor::currentParameterValues() const
{
    std::vector<float> values;
    for (auto* parameter : getParameters())
        values.push_back (parameter->getValue());
    return values;
}

juce::String RumblerAudioProcessor::getPresetName() const
{
    return state.state.getProperty (presetNameProperty).toString();
}

void RumblerAudioProcessor::setPresetName (const juce::String& name)
{
    state.state.setProperty (presetNameProperty, name, nullptr);
    presetBaseline = currentParameterValues();
}

int RumblerAudioProcessor::getCurrentPresetIndex() const
{
    const auto name = getPresetName();
    return name.isEmpty() ? -1 : presets.indexOf (name);
}

bool RumblerAudioProcessor::isPresetModified() const
{
    if (getPresetName().isNotEmpty() && getCurrentPresetIndex() < 0)
        return true; // its file has gone

    const auto now = currentParameterValues();
    for (size_t i = 0; i < now.size() && i < presetBaseline.size(); ++i)
        if (std::abs (now[i] - presetBaseline[i]) > 1.0e-4f)
            return true;
    return false;
}

juce::Result RumblerAudioProcessor::savePreset (const juce::String& name, bool overwrite)
{
    juce::XmlElement xml (presetTag);
    xml.setAttribute ("formatVersion", presetFormatVersion);
    xml.setAttribute ("pluginVersion", JucePlugin_VersionString);
    auto stateXml = state.copyState().createXml();
    stateXml->removeAttribute (presetNameProperty);
    xml.addChildElement (stateXml.release());

    juce::String saved;
    if (const auto written = presets.write (name, xml, overwrite, saved); written.failed())
        return written;
    setPresetName (saved);
    return juce::Result::ok();
}

juce::Result RumblerAudioProcessor::renameCurrentPreset (const juce::String& proposed)
{
    juce::String renamed;
    if (const auto result = presets.rename (getPresetName(), proposed, renamed); result.failed())
        return result;
    state.state.setProperty (presetNameProperty, renamed, nullptr);
    return juce::Result::ok();
}

juce::Result RumblerAudioProcessor::deleteCurrentPreset()
{
    // Like Kicker and Chopper: the sound and the name stay, and the name shows as modified since its file has gone.
    return presets.remove (getPresetName());
}

void RumblerAudioProcessor::applyPresetState (const juce::XmlElement& stateXml)
{
    // Parameters the preset doesn't mention (added in a later version) go back to their defaults.
    const auto tree = juce::ValueTree::fromXml (stateXml);
    for (auto* parameter : getParameters())
    {
        auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (parameter);
        if (ranged == nullptr)
            continue;
        const auto child = tree.getChildWithProperty ("id", ranged->getParameterID());
        const float normalised = child.isValid() ? ranged->convertTo0to1 (static_cast<float> (child.getProperty ("value")))
                                                 : ranged->getDefaultValue();
        ranged->setValueNotifyingHost (normalised);
    }
}

juce::Result RumblerAudioProcessor::loadPresetFile (const juce::File& file)
{
    const auto prefix = "Couldn't load the preset \"" + file.getFileNameWithoutExtension() + "\". ";
    if (! file.existsAsFile())
        return juce::Result::fail (prefix + "Its file has gone.");
    if (file.getSize() > (1 << 20))
        return juce::Result::fail (prefix + "Its file is too large.");

    const auto xml = juce::parseXML (file);
    if (xml == nullptr || ! xml->hasTagName (presetTag) || xml->getChildByName (state.state.getType()) == nullptr)
        return juce::Result::fail (prefix + "It isn't a Rumbler preset, or it's damaged.");
    if (xml->getIntAttribute ("formatVersion", 0) > presetFormatVersion)
        return juce::Result::fail (prefix + "It was saved by a newer Rumbler.");

    applyPresetState (*xml->getChildByName (state.state.getType()));
    setPresetName (file.getFileNameWithoutExtension());
    return juce::Result::ok();
}

juce::Result RumblerAudioProcessor::loadPreset (int index)
{
    if (! juce::isPositiveAndBelow (index, presets.size()))
        return juce::Result::fail ("There's no such preset.");
    return loadPresetFile (presets.fileFor (presets.getNames()[index]));
}

void RumblerAudioProcessor::nextPreset()
{
    presets.rescan();
    if (presets.size() == 0)
        return;
    const int current = getCurrentPresetIndex();
    loadPreset (current < 0 ? 0 : (current + 1) % presets.size());
}

void RumblerAudioProcessor::previousPreset()
{
    presets.rescan();
    if (presets.size() == 0)
        return;
    const int current = getCurrentPresetIndex();
    loadPreset (current <= 0 ? presets.size() - 1 : current - 1);
}

void RumblerAudioProcessor::initialise()
{
    for (auto* parameter : getParameters())
        parameter->setValueNotifyingHost (parameter->getDefaultValue());
    setPresetName ({});
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new RumblerAudioProcessor();
}
