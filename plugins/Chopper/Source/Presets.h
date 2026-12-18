#pragma once

#include <juce_core/juce_core.h>

namespace chopper
{
// The user presets folder: one .chopperpreset XML file per preset, named after it, in a folder the user can back
// up. Chopper has no factory presets. This only deals with names and files; what goes in a preset (the sample,
// the pads and their slices) is the processor's. Call everything from the message thread.
class PresetLibrary
{
public:
    static constexpr const char* fileExtension = ".chopperpreset";
    static constexpr int maxNameLength = 64;
    // "Init" is the name shown when no preset is loaded, so no preset may take it.
    static constexpr const char* initName = "Init";

    // ~/Library/Audio/Presets/mturnbo/Chopper
    static juce::File defaultDirectory();

    explicit PresetLibrary (juce::File directory = defaultDirectory());

    // Rescans the given folder. Tests use a temporary folder.
    void setDirectory (juce::File);
    juce::File getDirectory() const { return directory; }
    // Picks up files added, renamed or removed in the Finder.
    void rescan();

    // Sorted by name, naturally ("Loop 2" before "Loop 10").
    const juce::StringArray& getNames() const { return names; }
    int size() const { return names.size(); }
    // Case-insensitive, since the disk is. -1 if there's no such preset.
    int indexOf (const juce::String& name) const;
    juce::File fileFor (const juce::String& name) const;

    // Checks a proposed name: trims it, then rejects empty or over-long names, names with / \ : or a leading dot,
    // and "Init". Returns the trimmed name on success.
    static juce::Result validateName (const juce::String& proposed, juce::String& trimmed);

    // Writes a preset's XML under a checked name. Fails if a preset of that name (in any case) exists and
    // overwrite is false; with overwrite, a preset whose name differs only in case is replaced and takes the new
    // spelling.
    juce::Result write (const juce::String& proposed, const juce::XmlElement&, bool overwrite, juce::String& savedName);
    juce::Result rename (const juce::String& oldName, const juce::String& proposed, juce::String& newName);
    juce::Result remove (const juce::String& name);

private:
    juce::File directory;
    juce::StringArray names;
};
}
