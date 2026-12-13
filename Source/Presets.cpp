#include "Presets.h"

#include "PluginParameters.h"

namespace kicker
{
namespace
{
const juce::Identifier presetIndexProperty { "presetIndex" };
const juce::Identifier presetNameProperty { "presetName" };
const juce::Identifier presetKindProperty { "presetKind" };
const juce::String userKind { "user" };

constexpr int presetFormatVersion = 1;
const juce::String presetTag { "KickerPreset" };
const juce::String parameterTag { "PARAM" };

std::unique_ptr<juce::XmlElement> readPresetFile (const juce::File& file)
{
    auto xml = juce::parseXML (file);
    if (xml == nullptr || ! xml->hasTagName (presetTag))
        return nullptr;
    return xml;
}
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

juce::File PresetManager::defaultUserDirectory()
{
    return juce::File::getSpecialLocation (juce::File::userHomeDirectory)
        .getChildFile ("Library/Audio/Presets/mturnbo/Kicker");
}

PresetManager::PresetManager (juce::AudioProcessorValueTreeState& stateToUse, juce::File directory)
    : state (stateToUse), userDirectory (std::move (directory))
{
    rescan();
    loadedValues = factoryValues (0);
}

void PresetManager::setUserDirectory (juce::File directory)
{
    userDirectory = std::move (directory);
    rescan();
    restoreFromState();
}

void PresetManager::rescan()
{
    userPresets.clear();

    if (userDirectory.isDirectory())
    {
        for (const auto& file : userDirectory.findChildFiles (juce::File::findFiles, false, juce::String ("*") + fileExtension))
        {
            const auto xml = readPresetFile (file);
            const auto name = file.getFileNameWithoutExtension();
            juce::String trimmed;
            if (xml == nullptr || validateName (name, trimmed).failed() || trimmed != name)
                continue; // unreadable, or a name we wouldn't have written (e.g. a factory name)

            UserPreset preset { name, file, {} };
            for (const auto* parameter : xml->getChildWithTagNameIterator (parameterTag))
                preset.values[parameter->getStringAttribute ("id")] = static_cast<float> (parameter->getDoubleAttribute ("value"));
            userPresets.push_back (std::move (preset));
        }
    }

    std::sort (userPresets.begin(), userPresets.end(),
               [] (const UserPreset& a, const UserPreset& b) { return a.name.compareNatural (b.name) < 0; });
}

int PresetManager::numPresets() const
{
    return numFactoryPresets() + static_cast<int> (userPresets.size());
}

int PresetManager::numFactoryPresets() const
{
    return static_cast<int> (factoryPresets().size());
}

juce::StringArray PresetManager::names() const
{
    juce::StringArray result;
    for (const auto& preset : factoryPresets())
        result.add (preset.name);
    for (const auto& preset : userPresets)
        result.add (preset.name);
    return result;
}

bool PresetManager::isUserPreset (int index) const
{
    return index >= numFactoryPresets() && index < numPresets();
}

int PresetManager::currentIndex() const
{
    const auto savedName = state.state.getProperty (presetNameProperty).toString();

    if (currentIsUser())
    {
        const int index = userIndex (savedName);
        return index >= 0 ? numFactoryPresets() + index : -1;
    }

    // For factory presets the name is the source of truth, so a saved set still finds its preset if the list is reordered.
    juce::StringArray factoryNames;
    for (const auto& preset : factoryPresets())
        factoryNames.add (preset.name);
    const int byName = factoryNames.indexOf (savedName);
    if (byName >= 0)
        return byName;

    const int savedIndex = state.state.getProperty (presetIndexProperty, 0);
    return juce::isPositiveAndBelow (savedIndex, numFactoryPresets()) ? savedIndex : 0;
}

juce::String PresetManager::currentName() const
{
    if (currentIsUser())
        return state.state.getProperty (presetNameProperty).toString();
    return factoryPresets()[static_cast<size_t> (currentIndex())].name;
}

bool PresetManager::currentIsUser() const
{
    return state.state.getProperty (presetKindProperty).toString() == userKind;
}

bool PresetManager::isDirty() const
{
    if (currentIndex() < 0)
        return true;

    for (const auto& [id, value] : currentParameterValues())
    {
        auto* parameter = state.getParameter (id);
        const auto stored = loadedValues.find (id);
        const float expected = stored != loadedValues.end() ? stored->second
                                                            : parameter->convertFrom0to1 (parameter->getDefaultValue());
        // Compare on the normalised scale so the tolerance means the same for Hz, ms and dB.
        if (std::abs (parameter->convertTo0to1 (value) - parameter->convertTo0to1 (expected)) > 1.0e-4f)
            return true;
    }
    return false;
}

void PresetManager::load (int index)
{
    if (! juce::isPositiveAndBelow (index, numPresets()))
        return;

    if (index < numFactoryPresets())
    {
        auto values = factoryValues (static_cast<size_t> (index));
        applyValues (values);
        state.state.setProperty (presetIndexProperty, index, nullptr);
        setCurrent (factoryPresets()[static_cast<size_t> (index)].name, false, std::move (values));
        return;
    }

    const auto& preset = userPresets[static_cast<size_t> (index - numFactoryPresets())];
    applyValues (preset.values);
    setCurrent (preset.name, true, preset.values);
}

void PresetManager::next()
{
    load ((currentIndex() + 1) % numPresets());
}

void PresetManager::previous()
{
    const int current = currentIndex();
    load (current <= 0 ? numPresets() - 1 : current - 1);
}

juce::Result PresetManager::validateName (const juce::String& proposed, juce::String& trimmed)
{
    trimmed = proposed.trim();

    if (trimmed.isEmpty())
        return juce::Result::fail ("Enter a name.");
    if (trimmed.length() > maxNameLength)
        return juce::Result::fail ("Names can be up to " + juce::String (maxNameLength) + " characters.");
    if (trimmed.containsAnyOf ("/\\:") || trimmed.startsWithChar ('.'))
        return juce::Result::fail ("Names can't contain / \\ or :, or start with a dot.");

    for (const auto& preset : factoryPresets())
        if (trimmed.equalsIgnoreCase (preset.name))
            return juce::Result::fail ("\"" + juce::String (preset.name) + "\" is a factory preset. Choose another name.");

    return juce::Result::ok();
}

bool PresetManager::userPresetExists (const juce::String& name) const
{
    return userIndex (name.trim()) >= 0;
}

juce::Result PresetManager::saveAs (const juce::String& proposed, bool overwrite)
{
    juce::String name;
    if (const auto valid = validateName (proposed, name); valid.failed())
        return valid;

    const int existing = userIndex (name);
    if (existing >= 0 && ! overwrite)
        return juce::Result::fail ("A user preset called \"" + userPresets[static_cast<size_t> (existing)].name + "\" already exists.");

    if (! userDirectory.isDirectory() && userDirectory.createDirectory().failed())
        return juce::Result::fail ("Couldn't create the presets folder " + userDirectory.getFullPathName() + ".");

    // Replacing "kick" with "Kick" on a case-insensitive disk: remove the old file first so the new name sticks.
    // (juce::File compares case-insensitively on macOS, so compare the paths as strings.)
    if (existing >= 0 && userPresets[static_cast<size_t> (existing)].file.getFullPathName() != fileFor (name).getFullPathName())
        userPresets[static_cast<size_t> (existing)].file.deleteFile();

    const auto values = currentParameterValues();
    juce::XmlElement xml (presetTag);
    xml.setAttribute ("formatVersion", presetFormatVersion);
    xml.setAttribute ("pluginVersion", JucePlugin_VersionString);
    for (const auto& [id, value] : values)
    {
        auto* parameter = xml.createNewChildElement (parameterTag);
        parameter->setAttribute ("id", id);
        parameter->setAttribute ("value", value);
    }

    if (! xml.writeTo (fileFor (name)))
        return juce::Result::fail ("Couldn't write " + fileFor (name).getFullPathName() + ".");

    rescan();
    setCurrent (name, true, values);
    return juce::Result::ok();
}

juce::Result PresetManager::rename (const juce::String& oldName, const juce::String& proposed)
{
    const int index = userIndex (oldName);
    if (index < 0)
        return juce::Result::fail ("There's no user preset called \"" + oldName + "\".");

    juce::String name;
    if (const auto valid = validateName (proposed, name); valid.failed())
        return valid;

    const int clash = userIndex (name);
    if (clash >= 0 && clash != index)
        return juce::Result::fail ("A user preset called \"" + userPresets[static_cast<size_t> (clash)].name + "\" already exists.");

    const auto source = userPresets[static_cast<size_t> (index)].file;
    const auto target = fileFor (name);
    if (source.getFullPathName() != target.getFullPathName())
    {
        // A case-only rename goes through a temporary name, because moving onto the same file on a
        // case-insensitive disk would delete it.
        const auto temporary = userDirectory.getNonexistentChildFile ("rename", ".tmp", false);
        if (! source.moveFileTo (temporary) || ! temporary.moveFileTo (target))
            return juce::Result::fail ("Couldn't rename " + source.getFileName() + ".");
    }

    const bool wasCurrent = currentIsUser() && currentName().equalsIgnoreCase (userPresets[static_cast<size_t> (index)].name);
    rescan();
    if (wasCurrent)
        state.state.setProperty (presetNameProperty, name, nullptr);
    return juce::Result::ok();
}

juce::Result PresetManager::remove (const juce::String& name)
{
    const int index = userIndex (name);
    if (index < 0)
        return juce::Result::fail ("There's no user preset called \"" + name + "\".");

    if (! userPresets[static_cast<size_t> (index)].file.deleteFile())
        return juce::Result::fail ("Couldn't delete " + userPresets[static_cast<size_t> (index)].file.getFullPathName() + ".");

    rescan();
    return juce::Result::ok();
}

void PresetManager::restoreFromState()
{
    if (currentIsUser())
    {
        const int index = userIndex (currentName());
        loadedValues = index >= 0 ? userPresets[static_cast<size_t> (index)].values : std::map<juce::String, float> {};
        return;
    }

    loadedValues = factoryValues (static_cast<size_t> (currentIndex()));
}

std::map<juce::String, float> PresetManager::currentParameterValues() const
{
    std::map<juce::String, float> values;
    for (auto* parameter : state.processor.getParameters())
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (parameter))
            values[ranged->getParameterID()] = ranged->convertFrom0to1 (ranged->getValue());
    return values;
}

std::map<juce::String, float> PresetManager::factoryValues (size_t index) const
{
    std::map<juce::String, float> values;
    for (const auto& value : factoryPresets()[index].values)
        values[value.parameterId] = value.value;
    return values;
}

void PresetManager::applyValues (const std::map<juce::String, float>& values)
{
    // Parameters the preset doesn't name go back to their defaults; names it has that we don't know are ignored.
    for (auto* parameter : state.processor.getParameters())
    {
        auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (parameter);
        if (ranged == nullptr)
            continue;

        const auto found = values.find (ranged->getParameterID());
        ranged->setValueNotifyingHost (found != values.end() ? ranged->convertTo0to1 (found->second) : ranged->getDefaultValue());
    }
}

void PresetManager::setCurrent (const juce::String& name, bool isUser, std::map<juce::String, float> values)
{
    state.state.setProperty (presetNameProperty, name, nullptr);
    state.state.setProperty (presetKindProperty, isUser ? userKind : juce::String ("factory"), nullptr);
    loadedValues = std::move (values);
}

int PresetManager::userIndex (const juce::String& name) const
{
    for (size_t i = 0; i < userPresets.size(); ++i)
        if (userPresets[i].name.equalsIgnoreCase (name))
            return static_cast<int> (i);
    return -1;
}

juce::File PresetManager::fileFor (const juce::String& name) const
{
    return userDirectory.getChildFile (name + fileExtension);
}
}
