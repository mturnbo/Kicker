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
const juce::Identifier presetTag { "ChopperPreset" };
constexpr int presetFormatVersion = 1;
const juce::Identifier presetNameProperty { "presetName" };
}

// Reads and decodes one preset on the loader thread; the processor applies it on the message thread.
class ChopperAudioProcessor::PresetJob : public juce::ThreadPoolJob
{
public:
    PresetJob (ChopperAudioProcessor& p, juce::File f, juce::String n, uint64_t g)
        : juce::ThreadPoolJob ("Load preset"), processor (p), file (std::move (f)), name (std::move (n)), generation (g) {}

    JobStatus runJob() override
    {
        auto result = readPresetFile (file, processor.currentPlaybackRate());
        {
            const juce::ScopedLock lock (processor.sampleLock);
            if (! shouldExit() && generation == processor.stateGeneration)
            {
                if (auto* error = std::get_if<juce::String> (&result))
                    processor.loadError = *error;
                else
                    processor.pendingPreset.reset (new PendingPreset { std::get<DecodedState> (std::move (result)), name, generation });
            }
        }
        --processor.pendingLoads;
        processor.triggerAsyncUpdate();
        return jobHasFinished;
    }

private:
    ChopperAudioProcessor& processor;
    juce::File file;
    juce::String name;
    uint64_t generation;
};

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
    presetBaseline = captureBaseline();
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
    // A preset the loader has decoded is applied here, on the message thread.
    std::unique_ptr<PendingPreset> preset;
    {
        const juce::ScopedLock lock (sampleLock);
        if (pendingPreset != nullptr && pendingPreset->generation == stateGeneration)
            preset = std::move (pendingPreset);
        pendingPreset.reset();
    }
    if (preset != nullptr)
    {
        applyState (std::move (preset->decoded));
        setPresetName (preset->name);
    }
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

std::unique_ptr<juce::XmlElement> ChopperAudioProcessor::createStateXml()
{
    auto xml = std::make_unique<juce::XmlElement> (stateTag);
    xml->setAttribute ("version", stateVersion);
    xml->setAttribute (snapAttribute, getSnapToBeats());

    if (auto parameters = state.copyState().createXml())
        xml->addChildElement (parameters.release());

    // A copy taken under the writers' lock, so a drag in progress can't make a slice read as empty.
    const auto savedSlices = getSlices();
    auto* slices = xml->createNewChildElement (slicesTag);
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
        auto* child = xml->createNewChildElement (sampleTag);
        child->setAttribute (fileNameAttribute, current->fileName);
        child->setAttribute (sampleRateAttribute, current->originalSampleRate);
        child->setAttribute (flacAttribute, chopper::encodeFlac (current->original).toBase64Encoding());
    }
    return xml;
}

void ChopperAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    copyXmlToBinary (*createStateXml(), destData);
}

std::variant<ChopperAudioProcessor::DecodedState, juce::String> ChopperAudioProcessor::decodeState (const juce::XmlElement& xml,
                                                                                                  double playbackRate)
{
    if (! xml.hasTagName (stateTag))
        return juce::String ("It isn't a Chopper state.");

    DecodedState decoded;
    decoded.snapToBeats = xml.getBoolAttribute (snapAttribute, true);

    // States from before the pads have no parameters: the pads start from their defaults.
    if (const auto* parameters = xml.getChildByName ("Parameters"))
        decoded.parameters = std::make_unique<juce::XmlElement> (*parameters);

    // A state with no Sample is an empty instance.
    if (const auto* child = xml.getChildByName (sampleTag))
    {
        // The sample's own rate is stored beside the FLAC data, which is always written at the container rate.
        const double rate = child->getDoubleAttribute (sampleRateAttribute);
        if (! chopper::isSupportedSampleRate (rate))
            return juce::String ("Its sample has an unsupported sample rate.");

        juce::MemoryBlock flac;
        juce::AudioBuffer<float> audio;
        const auto maxSamples = static_cast<int> (std::floor (chopper::maxSampleSeconds * rate));
        if (! chopper::fromBoundedBase64 (child->getStringAttribute (flacAttribute), flac, chopper::maxFlacBytes)
            || ! chopper::decodeFlac (flac, audio, maxSamples))
            return juce::String ("Its sample's audio is damaged or too long.");

        auto result = chopper::makeSample (child->getStringAttribute (fileNameAttribute), std::move (audio), rate, playbackRate);
        if (auto* error = std::get_if<juce::String> (&result))
            return *error;
        decoded.sample = std::get<std::shared_ptr<const chopper::Sample>> (std::move (result));
    }

    // Slices saved with the sample, or a first slice for states from before the pads.
    if (decoded.sample != nullptr)
        decoded.slices = chopper::firstSlices (decoded.sample->onsets, decoded.sample->lengthSeconds());
    if (const auto* saved = xml.getChildByName (slicesTag))
    {
        decoded.slices = {};
        for (const auto* child : saved->getChildWithTagNameIterator (sliceTag))
        {
            const int pad = child->getIntAttribute ("pad") - 1;
            const double start = child->getDoubleAttribute ("start");
            const double end = child->getDoubleAttribute ("end");
            const bool valid = std::isfinite (start) && std::isfinite (end) && start >= 0.0 && end <= chopper::maxSampleSeconds;
            if (juce::isPositiveAndBelow (pad, chopper::numPads) && valid)
                decoded.slices[static_cast<size_t> (pad)] = { start, end };
        }
    }
    return decoded;
}

void ChopperAudioProcessor::applyState (DecodedState decoded)
{
    snapToBeats.store (decoded.snapToBeats);
    if (decoded.parameters != nullptr)
        state.replaceState (juce::ValueTree::fromXml (*decoded.parameters));
    else
        resetParametersToDefaults();

    // Replaces whatever a load still in flight would have set.
    const juce::ScopedLock lock (sampleLock);
    ++stateGeneration;
    pendingPreset.reset();
    setSample (std::move (decoded.sample));
    setSlices (decoded.slices);
    loadError.clear();
}

void ChopperAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    // Anything that doesn't decode, its sample included, leaves the current state alone.
    const auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr)
        return;
    auto decoded = decodeState (*xml, currentPlaybackRate());
    if (auto* ok = std::get_if<DecodedState> (&decoded))
    {
        // A restore says nothing to the host. The Set as it was saved is what the preset compares against.
        applyState (std::move (*ok));
        presetBaseline = captureBaseline();
    }
}

std::variant<ChopperAudioProcessor::DecodedState, juce::String> ChopperAudioProcessor::readPresetFile (const juce::File& file,
                                                                                                    double playbackRate)
{
    const auto prefix = "Couldn't load the preset \"" + file.getFileNameWithoutExtension() + "\". ";
    if (! file.existsAsFile())
        return prefix + "Its file has gone.";
    if (file.getSize() > maxPresetBytes)
        return prefix + "Its file is too large.";

    const auto xml = juce::parseXML (file);
    if (xml == nullptr || ! xml->hasTagName (presetTag) || xml->getChildByName (stateTag) == nullptr)
        return prefix + "It isn't a Chopper preset, or it's damaged.";
    if (xml->getIntAttribute ("formatVersion", 0) > presetFormatVersion)
        return prefix + "It was saved by a newer Chopper.";

    auto decoded = decodeState (*xml->getChildByName (stateTag), playbackRate);
    if (auto* error = std::get_if<juce::String> (&decoded))
        return prefix + *error;
    return decoded;
}

juce::String ChopperAudioProcessor::getPresetName() const
{
    return state.state.getProperty (presetNameProperty).toString();
}

void ChopperAudioProcessor::setPresetName (const juce::String& name)
{
    state.state.setProperty (presetNameProperty, name, nullptr);
    presetBaseline = captureBaseline();
}

int ChopperAudioProcessor::getCurrentPresetIndex() const
{
    const auto name = getPresetName();
    return name.isEmpty() ? -1 : presets.indexOf (name);
}

ChopperAudioProcessor::PresetBaseline ChopperAudioProcessor::captureBaseline() const
{
    PresetBaseline baseline;
    for (auto* parameter : getParameters())
        baseline.parameters.push_back (parameter->getValue());
    baseline.slices = getSlices();
    baseline.sample = getSample().get();
    baseline.snapToBeats = getSnapToBeats();
    return baseline;
}

bool ChopperAudioProcessor::isPresetModified() const
{
    if (getPresetName().isNotEmpty() && getCurrentPresetIndex() < 0)
        return true; // its file has gone

    const auto now = captureBaseline();
    if (now.sample != presetBaseline.sample || now.snapToBeats != presetBaseline.snapToBeats)
        return true;
    for (size_t pad = 0; pad < now.slices.size(); ++pad)
        if (! juce::exactlyEqual (now.slices[pad].start, presetBaseline.slices[pad].start)
            || ! juce::exactlyEqual (now.slices[pad].end, presetBaseline.slices[pad].end))
            return true;
    for (size_t i = 0; i < now.parameters.size() && i < presetBaseline.parameters.size(); ++i)
        if (std::abs (now.parameters[i] - presetBaseline.parameters[i]) > 1.0e-4f)
            return true;
    return false;
}

juce::Result ChopperAudioProcessor::savePreset (const juce::String& name, bool overwrite)
{
    juce::XmlElement xml (presetTag);
    xml.setAttribute ("formatVersion", presetFormatVersion);
    xml.setAttribute ("pluginVersion", JucePlugin_VersionString);
    xml.addChildElement (createStateXml().release());

    juce::String saved;
    if (const auto written = presets.write (name, xml, overwrite, saved); written.failed())
        return written;
    setPresetName (saved);
    triggerAsyncUpdate(); // the Set now names the preset
    return juce::Result::ok();
}

juce::Result ChopperAudioProcessor::renameCurrentPreset (const juce::String& proposed)
{
    juce::String renamed;
    if (const auto result = presets.rename (getPresetName(), proposed, renamed); result.failed())
        return result;
    state.state.setProperty (presetNameProperty, renamed, nullptr);
    triggerAsyncUpdate();
    return juce::Result::ok();
}

juce::Result ChopperAudioProcessor::deleteCurrentPreset()
{
    // Like Kicker: the sound and the name stay, and the name shows as modified since its file has gone.
    return presets.remove (getPresetName());
}

void ChopperAudioProcessor::loadPresetAsync (int index)
{
    if (! juce::isPositiveAndBelow (index, presets.size()))
        return;
    const auto name = presets.getNames()[index];
    uint64_t generation = 0;
    {
        const juce::ScopedLock lock (sampleLock);
        generation = stateGeneration;
    }
    ++pendingLoads;
    loader.addJob (new PresetJob (*this, presets.fileFor (name), name, generation), true);
}

juce::Result ChopperAudioProcessor::loadPresetFile (const juce::File& file)
{
    auto result = readPresetFile (file, currentPlaybackRate());
    if (auto* error = std::get_if<juce::String> (&result))
    {
        const juce::ScopedLock lock (sampleLock);
        loadError = *error;
        return juce::Result::fail (*error);
    }
    applyState (std::get<DecodedState> (std::move (result)));
    setPresetName (file.getFileNameWithoutExtension());
    triggerAsyncUpdate();
    return juce::Result::ok();
}

void ChopperAudioProcessor::nextPreset()
{
    presets.rescan();
    if (presets.size() == 0)
        return;
    const int current = getCurrentPresetIndex();
    loadPresetAsync (current < 0 ? 0 : (current + 1) % presets.size());
}

void ChopperAudioProcessor::previousPreset()
{
    presets.rescan();
    if (presets.size() == 0)
        return;
    const int current = getCurrentPresetIndex();
    loadPresetAsync (current <= 0 ? presets.size() - 1 : current - 1);
}

void ChopperAudioProcessor::initialise()
{
    applyState ({});
    setPresetName ({});
    triggerAsyncUpdate();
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
