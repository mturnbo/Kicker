#include "Presets.h"

#include "PluginParameters.h"

namespace kicker
{
namespace
{
const juce::Identifier presetIndexProperty { "presetIndex" };
const juce::Identifier presetNameProperty { "presetName" };
}

// Values were checked with KickerRender and the reference analysis script; see docs/presets.md.
const std::vector<FactoryPreset>& factoryPresets()
{
    using namespace paramIds;

    static const std::vector<FactoryPreset> presets {
        { "Init", {} },
        { "808 Long",
          { { tune, 48.0f }, { decay, 1200.0f }, { sweep, 14.0f }, { sweepTime, 40.0f },
            { clickLevel, 8.0f }, { clickLength, 4.0f }, { drive, 12.0f } } },
        { "909 Punch",
          { { tune, 57.0f }, { decay, 380.0f }, { sweep, 40.0f }, { sweepTime, 18.0f },
            { clickLevel, 70.0f }, { clickTone, 6000.0f }, { clickLength, 6.0f }, { drive, 35.0f } } },
        { "Techno Rumble",
          { { tune, 50.0f }, { decay, 520.0f }, { sweep, 30.0f }, { sweepTime, 30.0f },
            { clickLevel, 35.0f }, { drive, 70.0f }, { driveMode, 2.0f }, { tone, 1800.0f } } },
        { "Hard Clip",
          { { tune, 55.0f }, { decay, 320.0f }, { sweep, 36.0f }, { sweepTime, 22.0f },
            { clickLevel, 90.0f }, { clickLength, 6.0f }, { drive, 80.0f }, { driveMode, 1.0f }, { level, -1.5f } } },
        { "Short Tight",
          { { tune, 63.0f }, { decay, 190.0f }, { sweep, 36.0f }, { sweepTime, 12.0f },
            { clickLevel, 60.0f }, { clickTone, 8000.0f }, { clickLength, 3.0f }, { drive, 30.0f } } },
        { "Sub Boom",
          { { tune, 42.0f }, { decay, 800.0f }, { sweep, 12.0f }, { sweepTime, 50.0f },
            { clickLevel, 3.0f }, { drive, 10.0f }, { tone, 6000.0f } } },
    };

    return presets;
}

PresetManager::PresetManager (juce::AudioProcessorValueTreeState& stateToUse)
    : state (stateToUse)
{
}

int PresetManager::numPresets() const
{
    return static_cast<int> (factoryPresets().size());
}

juce::StringArray PresetManager::names() const
{
    juce::StringArray result;
    for (const auto& preset : factoryPresets())
        result.add (preset.name);
    return result;
}

int PresetManager::currentIndex() const
{
    // The name is the source of truth so a saved set still finds its preset if the list is reordered.
    const auto savedName = state.state.getProperty (presetNameProperty).toString();
    const int byName = names().indexOf (savedName);
    if (byName >= 0)
        return byName;

    const int savedIndex = state.state.getProperty (presetIndexProperty, 0);
    return juce::isPositiveAndBelow (savedIndex, numPresets()) ? savedIndex : 0;
}

juce::String PresetManager::currentName() const
{
    return factoryPresets()[static_cast<size_t> (currentIndex())].name;
}

void PresetManager::load (int index)
{
    if (! juce::isPositiveAndBelow (index, numPresets()))
        return;

    const auto& preset = factoryPresets()[static_cast<size_t> (index)];

    for (auto* parameter : state.processor.getParameters())
    {
        auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (parameter);
        if (ranged == nullptr)
            continue;

        float normalised = ranged->getDefaultValue();
        for (const auto& value : preset.values)
            if (ranged->getParameterID() == value.parameterId)
                normalised = ranged->convertTo0to1 (value.value);

        ranged->setValueNotifyingHost (normalised);
    }

    state.state.setProperty (presetIndexProperty, index, nullptr);
    state.state.setProperty (presetNameProperty, juce::String (preset.name), nullptr);
}

void PresetManager::next()
{
    load ((currentIndex() + 1) % numPresets());
}

void PresetManager::previous()
{
    load ((currentIndex() + numPresets() - 1) % numPresets());
}
}
