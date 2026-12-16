#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
const juce::Identifier stateTag { "ChopperState" };
const juce::Identifier sampleTag { "Sample" };
constexpr const char* fileNameAttribute = "fileName";
constexpr const char* sampleRateAttribute = "originalSampleRate";
constexpr const char* flacAttribute = "flac";
}

// Loads one file on the loader thread. It checks for cancellation (the plug-in closing) after the slow read, and
// the processor drops its result if a state was restored meanwhile.
class ChopperAudioProcessor::LoadJob : public juce::ThreadPoolJob
{
public:
    LoadJob (ChopperAudioProcessor& p, juce::File f, uint64_t g)
        : juce::ThreadPoolJob ("Load sample"), processor (p), file (std::move (f)), generation (g) {}

    JobStatus runJob() override
    {
        processor.loadFileForGeneration (file, generation, [this] { return shouldExit(); });
        --processor.pendingLoads;
        return jobHasFinished;
    }

private:
    ChopperAudioProcessor& processor;
    juce::File file;
    uint64_t generation;
};

ChopperAudioProcessor::ChopperAudioProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
    chopper::registerSampleFormats (formats);
}

ChopperAudioProcessor::~ChopperAudioProcessor()
{
    // The job uses this object's members, so wait until it has really finished before they go. A running job
    // is asked to stop and skips its result; a read stuck on a slow volume is waited for rather than abandoned.
    while (! loader.removeAllJobs (true, 1000))
    {
    }
    cancelPendingUpdate();
}

double ChopperAudioProcessor::currentPlaybackRate() const
{
    return hostRate.load();
}

void ChopperAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    // Hosts set these before calling prepareToPlay; set them here too so getSampleRate() always matches.
    setRateAndBufferSizeDetails (sampleRate, samplesPerBlock);
    if (chopper::isSupportedSampleRate (sampleRate))
        hostRate.store (sampleRate);
    player.prepare (sampleRate);
    playingSample = nullptr;
    paused = false;
    resumePosition = 0;
    playing.store (false);
    playheadSeconds.store (-1.0);

    const juce::ScopedLock lock (sampleLock);
    matchHostRate();
}

void ChopperAudioProcessor::matchHostRate()
{
    // Resample again from the original audio, so quality doesn't drop with each rate change.
    const double rate = currentPlaybackRate();
    if (sample == nullptr || juce::exactlyEqual (sample->playbackSampleRate, rate))
        return;

    auto resampled = std::make_shared<chopper::Sample> (*sample);
    resampled->playbackSampleRate = rate;
    resampled->playback = chopper::resample (sample->original, sample->originalSampleRate, rate);
    sample = std::move (resampled);
    handoff.publish (sample);
}

bool ChopperAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainInputChannelSet().isDisabled()
        && layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void ChopperAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();

    // A new sample (a load, a restored state or a rate change) stops what was playing.
    const auto* current = handoff.acquire();
    if (current != playingSample)
    {
        player.stopNow();
        playingSample = current;
        paused = false;
        resumePosition = 0;
    }

    if (rewindRequested.exchange (false))
    {
        if (player.isPlaying())
            player.start (player.getGain(), 0);
        resumePosition = 0;
    }
    if (pauseRequested.exchange (false) && player.isPlaying())
    {
        resumePosition = player.getPosition();
        paused = true;
        player.stop();
    }
    if (playRequested.exchange (false) && current != nullptr && ! player.isPlaying())
    {
        player.start (1.0f, paused ? resumePosition : 0);
        paused = false;
        resumePosition = 0;
        ++hitCount;
    }

    // Render up to each note-on so notes start on the exact sample. Velocity sets the level.
    const int numSamples = buffer.getNumSamples();
    int position = 0;
    for (const auto metadata : midi)
    {
        const auto message = metadata.getMessage();
        if (! message.isNoteOn())
            continue;

        const int eventPosition = juce::jlimit (0, numSamples, metadata.samplePosition);
        if (current != nullptr)
        {
            player.render (*current, buffer, position, eventPosition - position);
            player.start (message.getFloatVelocity());
            paused = false;
            resumePosition = 0;
        }
        position = eventPosition;
        ++hitCount;
        ++midiNoteCount;
    }

    if (current != nullptr)
        player.render (*current, buffer, position, numSamples - position);

    double playhead = -1.0;
    if (current != nullptr && player.isPlaying())
        playhead = player.getPosition() / current->playbackSampleRate;
    else if (current != nullptr && paused)
        playhead = resumePosition / current->playbackSampleRate;
    playheadSeconds.store (playhead);
    playing.store (player.isPlaying());
}

juce::AudioProcessorEditor* ChopperAudioProcessor::createEditor()
{
    return new ChopperAudioProcessorEditor (*this);
}

juce::Result ChopperAudioProcessor::loadFile (const juce::File& file)
{
    uint64_t generation = 0;
    {
        const juce::ScopedLock lock (sampleLock);
        generation = stateGeneration;
    }
    return loadFileForGeneration (file, generation, [] { return false; });
}

void ChopperAudioProcessor::loadFileAsync (const juce::File& file)
{
    uint64_t generation = 0;
    {
        const juce::ScopedLock lock (sampleLock);
        generation = stateGeneration;
    }
    ++pendingLoads;
    loader.addJob (new LoadJob (*this, file, generation), true);
}

juce::Result ChopperAudioProcessor::loadFileForGeneration (const juce::File& file, uint64_t generation,
                                                           const std::function<bool()>& cancelled)
{
    auto result = chopper::readSampleFile (file, formats, currentPlaybackRate());

    const juce::ScopedLock lock (sampleLock);
    if (cancelled() || generation != stateGeneration)
        return juce::Result::fail ("Cancelled"); // closing, or a restored state has replaced the sample since

    if (auto* error = std::get_if<juce::String> (&result))
    {
        loadError = *error;
        return juce::Result::fail (*error);
    }

    setSample (std::get<std::shared_ptr<const chopper::Sample>> (std::move (result)));
    loadError.clear();
    triggerAsyncUpdate(); // tell the host, on the message thread, that the state changed
    return juce::Result::ok();
}

void ChopperAudioProcessor::handleAsyncUpdate()
{
    updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true));
}

void ChopperAudioProcessor::setSample (std::shared_ptr<const chopper::Sample> newSample)
{
    sample = std::move (newSample);
    matchHostRate(); // the host may have changed rate while the file was loading
    handoff.publish (sample);
}

std::shared_ptr<const chopper::Sample> ChopperAudioProcessor::getSample() const
{
    const juce::ScopedLock lock (sampleLock);
    return sample;
}

void ChopperAudioProcessor::freeReplacedSamples()
{
    const juce::ScopedLock lock (sampleLock);
    handoff.collectGarbage();
}

juce::String ChopperAudioProcessor::getLoadError() const
{
    const juce::ScopedLock lock (sampleLock);
    return loadError;
}

void ChopperAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    juce::XmlElement xml (stateTag);
    xml.setAttribute ("version", 1);

    if (const auto current = getSample())
    {
        auto* child = xml.createNewChildElement (sampleTag);
        child->setAttribute (fileNameAttribute, current->fileName);
        child->setAttribute (sampleRateAttribute, current->originalSampleRate);
        child->setAttribute (flacAttribute, chopper::encodeFlac (current->original).toBase64Encoding());
    }

    copyXmlToBinary (xml, destData);
}

void ChopperAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    const auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr || ! xml->hasTagName (stateTag))
        return;

    // A state with no Sample is an empty instance. A Sample that won't decode leaves the current sample alone.
    std::shared_ptr<const chopper::Sample> restored;
    if (const auto* child = xml->getChildByName (sampleTag))
    {
        // The sample's own rate is stored beside the FLAC data, which is always written at the container rate.
        const double rate = child->getDoubleAttribute (sampleRateAttribute);
        if (! chopper::isSupportedSampleRate (rate))
            return;

        juce::MemoryBlock flac;
        juce::AudioBuffer<float> audio;
        const auto maxSamples = static_cast<int> (std::floor (chopper::maxSampleSeconds * rate));
        if (! chopper::fromBoundedBase64 (child->getStringAttribute (flacAttribute), flac, chopper::maxFlacBytes)
            || ! chopper::decodeFlac (flac, audio, maxSamples))
            return;

        auto result = chopper::makeSample (child->getStringAttribute (fileNameAttribute), std::move (audio),
                                           rate, currentPlaybackRate());
        auto* made = std::get_if<std::shared_ptr<const chopper::Sample>> (&result);
        if (made == nullptr)
            return;
        restored = *made;
    }

    // Restoring replaces whatever a load still in flight would have set, and says nothing to the host.
    const juce::ScopedLock lock (sampleLock);
    ++stateGeneration;
    setSample (std::move (restored));
    loadError.clear();
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ChopperAudioProcessor();
}
