#include "Presets.h"

namespace chopper
{
juce::File PresetLibrary::defaultDirectory()
{
    return juce::File::getSpecialLocation (juce::File::userHomeDirectory).getChildFile ("Library/Audio/Presets/mturnbo/Chopper");
}

PresetLibrary::PresetLibrary (juce::File folder) : directory (std::move (folder))
{
    rescan();
}

void PresetLibrary::setDirectory (juce::File folder)
{
    directory = std::move (folder);
    rescan();
}

void PresetLibrary::rescan()
{
    names.clear();
    if (directory.isDirectory())
    {
        for (const auto& file : directory.findChildFiles (juce::File::findFiles, false, juce::String ("*") + fileExtension))
        {
            // Files are only read when loaded, since each holds a sample. Skip names we wouldn't have written.
            const auto name = file.getFileNameWithoutExtension();
            juce::String trimmed;
            if (validateName (name, trimmed).wasOk() && trimmed == name)
                names.add (name);
        }
    }
    names.sortNatural();
}

int PresetLibrary::indexOf (const juce::String& name) const
{
    for (int i = 0; i < names.size(); ++i)
        if (names[i].equalsIgnoreCase (name))
            return i;
    return -1;
}

juce::File PresetLibrary::fileFor (const juce::String& name) const
{
    return directory.getChildFile (name + fileExtension);
}

juce::Result PresetLibrary::validateName (const juce::String& proposed, juce::String& trimmed)
{
    trimmed = proposed.trim();

    if (trimmed.isEmpty())
        return juce::Result::fail ("Enter a name.");
    if (trimmed.length() > maxNameLength)
        return juce::Result::fail ("Names can be up to " + juce::String (maxNameLength) + " characters.");
    if (trimmed.containsAnyOf ("/\\:") || trimmed.startsWithChar ('.'))
        return juce::Result::fail ("Names can't contain / \\ or :, or start with a dot.");
    if (trimmed.equalsIgnoreCase (initName))
        return juce::Result::fail ("\"Init\" is the name for no preset. Choose another name.");
    return juce::Result::ok();
}

juce::Result PresetLibrary::write (const juce::String& proposed, const juce::XmlElement& xml, bool overwrite, juce::String& savedName)
{
    juce::String name;
    if (const auto valid = validateName (proposed, name); valid.failed())
        return valid;

    const int existing = indexOf (name);
    if (existing >= 0 && ! overwrite)
        return juce::Result::fail ("A preset called \"" + names[existing] + "\" already exists.");

    if (! directory.isDirectory() && directory.createDirectory().failed())
        return juce::Result::fail ("Couldn't create the presets folder " + directory.getFullPathName() + ".");

    // Replacing "loop" with "Loop" on a case-insensitive disk: remove the old file first so the new name sticks.
    // (juce::File compares case-insensitively on macOS, so compare the paths as strings.)
    if (existing >= 0 && fileFor (names[existing]).getFullPathName() != fileFor (name).getFullPathName())
        fileFor (names[existing]).deleteFile();

    // writeTo goes through a temporary file, so a failed write leaves any old preset whole.
    if (! xml.writeTo (fileFor (name)))
        return juce::Result::fail ("Couldn't write " + fileFor (name).getFullPathName() + ".");

    rescan();
    savedName = name;
    return juce::Result::ok();
}

juce::Result PresetLibrary::rename (const juce::String& oldName, const juce::String& proposed, juce::String& newName)
{
    const int index = indexOf (oldName);
    if (index < 0)
        return juce::Result::fail ("There's no preset called \"" + oldName + "\".");

    juce::String name;
    if (const auto valid = validateName (proposed, name); valid.failed())
        return valid;

    const int clash = indexOf (name);
    if (clash >= 0 && clash != index)
        return juce::Result::fail ("A preset called \"" + names[clash] + "\" already exists.");

    const auto source = fileFor (names[index]);
    const auto target = fileFor (name);
    if (source.getFullPathName() != target.getFullPathName())
    {
        // A case-only rename goes through a temporary name, because moving onto the same file on a
        // case-insensitive disk would delete it.
        const auto temporary = directory.getNonexistentChildFile ("rename", ".tmp", false);
        if (! source.moveFileTo (temporary) || ! temporary.moveFileTo (target))
            return juce::Result::fail ("Couldn't rename " + source.getFileName() + ".");
    }

    rescan();
    newName = name;
    return juce::Result::ok();
}

juce::Result PresetLibrary::remove (const juce::String& name)
{
    const int index = indexOf (name);
    if (index < 0)
        return juce::Result::fail ("There's no preset called \"" + name + "\".");

    const auto file = fileFor (names[index]);
    if (! file.deleteFile())
        return juce::Result::fail ("Couldn't delete " + file.getFullPathName() + ".");

    rescan();
    return juce::Result::ok();
}
}
