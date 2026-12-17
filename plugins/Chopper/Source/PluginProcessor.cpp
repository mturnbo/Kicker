#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
const juce::Identifier stateTag { "ChopperState" };
const juce::Identifier sampleTag { "Sample" };
const juce::Identifier slicesTag { "Slices" };
const juce::Identifier sliceTag { "Slice" };
constexpr int stateVersion = 2; // 1 had the sample only, before the pads
constexpr const char* snapAttribute = "snapToBeats";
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
    engine.prepare (sampleRate);
    activeVoices.store (0);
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
        engine.stopAll();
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

    padReader.read (padSettings);

    const auto starts = auditionStarts.exchange (0);
    const auto stops = auditionStops.exchange (0);
    for (int pad = 0; pad < chopper::numPads; ++pad)
    {
        if ((starts & (1u << pad)) != 0)
            triggerPad (pad, 1.0f, current);
        if ((stops & (1u << pad)) != 0)
            engine.noteOff (pad, padSettings);
    }

    // Render up to each note so it starts or releases on the exact sample.
    const int numSamples = buffer.getNumSamples();
    int position = 0;
    const auto renderTo = [&] (int end)
    {
        if (current != nullptr && end > position)
        {
            player.render (*current, buffer, position, end - position);
            engine.render (*current, buffer, position, end - position, padSettings);
        }
        position = juce::jmax (position, end);
    };

    for (const auto metadata : midi)
    {
        const auto message = metadata.getMessage();
        const bool noteOn = message.isNoteOn();
        if (! noteOn && ! message.isNoteOff())
            continue;

        renderTo (juce::jlimit (0, numSamples, metadata.samplePosition));
        if (noteOn)
            ++midiNoteCount;

        const int pad = chopper::padForNote (message.getNoteNumber());
        if (pad < 0)
            continue;
        if (noteOn)
            triggerPad (pad, message.getFloatVelocity(), current);
        else
            engine.noteOff (pad, padSettings);
    }
    renderTo (numSamples);
    activeVoices.store (engine.getNumActiveVoices());

    double playhead = -1.0;
    if (current != nullptr && player.isPlaying())
        playhead = player.getPosition() / current->playbackSampleRate;
    else if (current != nullptr && paused)
        playhead = resumePosition / current->playbackSampleRate;
    playheadSeconds.store (playhead);
    playing.store (player.isPlaying());
}

void ChopperAudioProcessor::triggerPad (int pad, float velocity, const chopper::Sample* current) noexcept
{
    ++padHits[static_cast<size_t> (pad)];
    ++hitCount;
    if (current == nullptr)
        return;

    const double rate = current->playbackSampleRate;
    const int length = current->playback.getNumSamples();
    const auto slice = readSliceForPlayback (pad);
    const auto first = static_cast<int> (std::llround (slice.start * rate));
    const auto end = static_cast<int> (std::llround (slice.end * rate));
    engine.noteOn (pad, velocity, juce::jlimit (0, length, first), juce::jlimit (0, length, end), padSettings);
}

chopper::Slice ChopperAudioProcessor::getSlice (int pad) const
{
    // Off the audio thread, wait for any write to finish, so the slice read is always the one last written.
    const juce::ScopedLock lock (sliceWriteLock);
    const auto& slot = sliceSlots[static_cast<size_t> (pad)];
    return { slot.start.load (std::memory_order_relaxed), slot.end.load (std::memory_order_relaxed) };
}

chopper::Slice ChopperAudioProcessor::readSliceForPlayback (int pad) const noexcept
{
    // Real-time safe: retries while a write is in progress, but never waits for long. Writes take nanoseconds,
    // so the limit is only there in case the writer is preempted mid-write; then the pad plays nothing this time.
    const auto& slot = sliceSlots[static_cast<size_t> (pad)];
    for (int attempt = 0; attempt < 64; ++attempt)
    {
        const auto before = slot.version.load (std::memory_order_acquire);
        if ((before & 1u) != 0)
            continue;
        const chopper::Slice slice { slot.start.load (std::memory_order_relaxed), slot.end.load (std::memory_order_relaxed) };
        std::atomic_thread_fence (std::memory_order_acquire);
        if (slot.version.load (std::memory_order_relaxed) == before)
            return slice;
    }
    return {};
}

chopper::Slices ChopperAudioProcessor::getSlices() const
{
    const juce::ScopedLock lock (sliceWriteLock);
    chopper::Slices slices;
    for (int pad = 0; pad < chopper::numPads; ++pad)
        slices[static_cast<size_t> (pad)] = getSlice (pad);
    return slices;
}

void ChopperAudioProcessor::setSlice (int pad, chopper::Slice slice)
{
    const juce::ScopedLock lock (sliceWriteLock);
    auto& slot = sliceSlots[static_cast<size_t> (pad)];
    slot.version.fetch_add (1, std::memory_order_acq_rel);
    std::atomic_thread_fence (std::memory_order_release);
    slot.start.store (slice.start, std::memory_order_relaxed);
    slot.end.store (slice.end, std::memory_order_relaxed);
    slot.version.fetch_add (1, std::memory_order_release);
}

bool ChopperAudioProcessor::setSliceForSample (int pad, chopper::Slice slice, const chopper::Sample* editedSample)
{
    const juce::ScopedLock lock (sampleLock);
    if (editedSample == nullptr || sample.get() != editedSample)
        return false;
    setSlice (pad, slice);
    return true;
}

bool ChopperAudioProcessor::assignDefaultSlice (int pad)
{
    if (! juce::isPositiveAndBelow (pad, chopper::numPads))
        return false;
    {
        const juce::ScopedLock lock (sampleLock);
        if (sample == nullptr || ! getSlice (pad).isEmpty())
            return false;
        const auto slice = chopper::nextDefaultSlice (pad, getSlices(), sample->onsets, sample->lengthSeconds());
        if (slice.isEmpty())
            return false;
        setSlice (pad, slice);
    }
    notifyStateChanged();
    return true;
}

void ChopperAudioProcessor::clearSlice (int pad)
{
    if (! juce::isPositiveAndBelow (pad, chopper::numPads) || getSlice (pad).isEmpty())
        return;
    setSlice (pad, {});
    notifyStateChanged();
}

void ChopperAudioProcessor::setSnapToBeats (bool shouldSnap)
{
    if (snapToBeats.exchange (shouldSnap) != shouldSnap)
        notifyStateChanged();
}

void ChopperAudioProcessor::setSlices (const chopper::Slices& slices)
{
    for (int pad = 0; pad < chopper::numPads; ++pad)
        setSlice (pad, slices[static_cast<size_t> (pad)]);
}

void ChopperAudioProcessor::startAudition (int pad)
{
    if (juce::isPositiveAndBelow (pad, chopper::numPads))
        auditionStarts.fetch_or (1u << pad);
}

void ChopperAudioProcessor::stopAudition (int pad)
{
    if (juce::isPositiveAndBelow (pad, chopper::numPads))
        auditionStops.fetch_or (1u << pad);
}

uint32_t ChopperAudioProcessor::getPadHitCount (int pad) const
{
    return padHits[static_cast<size_t> (pad)].load();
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
    setSlices (chopper::firstSlices (sample->onsets, sample->lengthSeconds()));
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
    xml.setAttribute ("version", stateVersion);
    xml.setAttribute (snapAttribute, getSnapToBeats());

    if (auto parameters = state.copyState().createXml())
        xml.addChildElement (parameters.release());

    // A copy taken under the writers' lock, so a drag in progress can't make a slice read as empty.
    const auto savedSlices = getSlices();
    auto* slices = xml.createNewChildElement (slicesTag);
    for (int pad = 0; pad < chopper::numPads; ++pad)
    {
        const auto& slice = savedSlices[static_cast<size_t> (pad)];
        auto* child = slices->createNewChildElement (sliceTag);
        child->setAttribute ("pad", pad + 1);
        // Full precision, so a slice comes back on exactly the same sample.
        child->setAttribute ("start", juce::String (slice.start, 17));
        child->setAttribute ("end", juce::String (slice.end, 17));
    }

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

    snapToBeats.store (xml->getBoolAttribute (snapAttribute, true));

    // States from before the pads have no parameters: the pads start from their defaults.
    if (const auto* parameters = xml->getChildByName (state.state.getType()))
        state.replaceState (juce::ValueTree::fromXml (*parameters));
    else
        resetParametersToDefaults();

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

    // Slices saved with the sample, or a first slice for states from before the pads.
    auto slices = restored != nullptr ? chopper::firstSlices (restored->onsets, restored->lengthSeconds()) : chopper::Slices {};
    if (const auto* saved = xml->getChildByName (slicesTag))
    {
        slices = {};
        for (const auto* child : saved->getChildWithTagNameIterator (sliceTag))
        {
            const int pad = child->getIntAttribute ("pad") - 1;
            const double start = child->getDoubleAttribute ("start");
            const double end = child->getDoubleAttribute ("end");
            const bool valid = std::isfinite (start) && std::isfinite (end) && start >= 0.0 && end <= chopper::maxSampleSeconds;
            if (juce::isPositiveAndBelow (pad, chopper::numPads) && valid)
                slices[static_cast<size_t> (pad)] = { start, end };
        }
    }

    // Restoring replaces whatever a load still in flight would have set, and says nothing to the host.
    const juce::ScopedLock lock (sampleLock);
    ++stateGeneration;
    setSample (std::move (restored));
    setSlices (slices);
    loadError.clear();
}

void ChopperAudioProcessor::resetParametersToDefaults()
{
    for (auto* parameter : getParameters())
        parameter->setValueNotifyingHost (parameter->getDefaultValue());
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ChopperAudioProcessor();
}
