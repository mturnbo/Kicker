#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <map>
#include <vector>

namespace kicker
{
struct PresetValue
{
    const char* parameterId;
    float value; // plain value, in the parameter's own units (Hz, ms, st, %, dB, choice index)
};

// A factory preset lists only the values that differ from the defaults.
struct FactoryPreset
{
    const char* name;
    std::vector<PresetValue> values;
};

const std::vector<FactoryPreset>& factoryPresets();

// Factory presets (built in, read-only) and user presets (one .kickerpreset XML file each, in a folder the
// user can back up). The combined list is the factory presets in their fixed order, then the user presets
// sorted by name. Call everything from the message thread.
//
// The current preset's kind and name are kept as properties on the state tree, so they are saved and
// restored with the host session. If a session names a user preset whose file has gone, the session's
// parameter values are kept and the preset shows as modified.
class PresetManager
{
public:
    static constexpr const char* fileExtension = ".kickerpreset";
    static constexpr int maxNameLength = 64;

    // ~/Library/Audio/Presets/mturnbo/Kicker
    static juce::File defaultUserDirectory();

    explicit PresetManager (juce::AudioProcessorValueTreeState& state, juce::File userDirectory = defaultUserDirectory());

    // Rescans the given folder. Tests use a temporary folder.
    void setUserDirectory (juce::File directory);
    juce::File getUserDirectory() const { return userDirectory; }
    void rescan();

    int numPresets() const;
    int numFactoryPresets() const;
    juce::StringArray names() const;
    bool isUserPreset (int index) const;

    // -1 if the current preset is a user preset that no longer exists.
    int currentIndex() const;
    juce::String currentName() const;
    bool currentIsUser() const;
    // True when any parameter differs from the current preset's stored values, or the preset is missing.
    bool isDirty() const;

    void load (int index);
    void next();
    void previous();

    // Checks a proposed name: trims it, then rejects empty or over-long names, names with / \ : or a
    // leading dot, and names already used by a factory preset. Returns the trimmed name on success.
    static juce::Result validateName (const juce::String& proposed, juce::String& trimmed);

    bool userPresetExists (const juce::String& name) const;
    // Saves the current parameter values as a user preset and makes it current. Fails if a different-cased or
    // identical user preset already exists and overwrite is false.
    juce::Result saveAs (const juce::String& name, bool overwrite);
    juce::Result rename (const juce::String& oldName, const juce::String& newName);
    // Deletes the file. If it was the current preset, the sound is kept and the preset shows as missing.
    juce::Result remove (const juce::String& name);

    // Re-reads the current preset's stored values after the host restores a session.
    void restoreFromState();

private:
    struct UserPreset
    {
        juce::String name;
        juce::File file;
        std::map<juce::String, float> values; // plain values by parameter ID
    };

    std::map<juce::String, float> currentParameterValues() const;
    std::map<juce::String, float> factoryValues (size_t index) const;
    void applyValues (const std::map<juce::String, float>& values);
    void setCurrent (const juce::String& name, bool isUser, std::map<juce::String, float> values);
    int userIndex (const juce::String& name) const;
    juce::File fileFor (const juce::String& name) const;

    juce::AudioProcessorValueTreeState& state;
    juce::File userDirectory;
    std::vector<UserPreset> userPresets;
    std::map<juce::String, float> loadedValues;
};
}
