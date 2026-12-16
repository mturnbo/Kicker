#include <catch2/catch_test_macros.hpp>

#include "PluginEditor.h"
#include "PluginProcessor.h"
#include "TestHelpers.h"

namespace
{
struct EditorFixture
{
    juce::ScopedJuceInitialiser_GUI juce;
    testing::TemporaryFolder folder;
    ChopperAudioProcessor processor;
    std::unique_ptr<ChopperAudioProcessorEditor> editor {
        dynamic_cast<ChopperAudioProcessorEditor*> (processor.createEditor())
    };

    juce::File writeFile (const char* name, double seconds, int channels = 1)
    {
        return testing::writeAudioFile (folder.directory.getChildFile (name),
                                        testing::makeSignal (channels, static_cast<int> (seconds * 44100.0), 44100.0), 44100.0);
    }
};
}

TEST_CASE ("Editor builds at its fixed size and tears down cleanly")
{
    EditorFixture f;
    REQUIRE (f.editor != nullptr);
    CHECK (f.editor->getWidth() == 910);
    CHECK (f.editor->getHeight() == 646);
    CHECK (f.editor->getSampleDisplay().getBounds() == f.editor->getDisplayBounds());
    f.editor.reset();
    CHECK (f.processor.getActiveEditor() == nullptr);
}

TEST_CASE ("With no sample the display asks for one")
{
    EditorFixture f;
    auto& display = f.editor->getSampleDisplay();
    CHECK (display.isShowingEmptyPrompt());
    CHECK (chopper::ui::SampleDisplay::emptyPrompt == "Drop a WAV, AIFF or MP3 up to 10 s");
    CHECK (display.getPeaks().empty());
    CHECK (display.getLoadButton().isVisible());
}

TEST_CASE ("A loaded sample shows its name, details and waveform")
{
    EditorFixture f;
    REQUIRE (f.processor.loadFile (f.writeFile ("amen_120.wav", 4.21, 2)).wasOk());
    f.editor->syncWithProcessor();

    auto& display = f.editor->getSampleDisplay();
    CHECK_FALSE (display.isShowingEmptyPrompt());
    CHECK (display.getTitleText() == "amen_120.wav");
    CHECK (display.getDetailText() == juce::String::fromUTF8 ("4.21 s \xc2\xb7 44.1 kHz \xc2\xb7 Stereo"));

    // One min/max pair per pixel column, worked out once rather than on every paint.
    const auto& peaks = display.getPeaks();
    REQUIRE (peaks.size() == static_cast<size_t> (display.getWaveformArea().getWidth()));
    const auto* firstPeak = peaks.data();
    display.repaint();
    f.editor->syncWithProcessor();
    CHECK (display.getPeaks().data() == firstPeak);

    bool anyNonSilent = false;
    for (const auto& [low, high] : peaks)
    {
        CHECK (low <= high);
        anyNonSilent = anyNonSilent || high > 0.1f;
    }
    CHECK (anyNonSilent);
}

TEST_CASE ("A refused file shows its message and keeps the waveform")
{
    EditorFixture f;
    REQUIRE (f.processor.loadFile (f.writeFile ("loop.wav", 1.0)).wasOk());
    CHECK (f.processor.loadFile (f.writeFile ("too long.wav", 10.5)).failed());
    f.editor->syncWithProcessor();

    auto& display = f.editor->getSampleDisplay();
    CHECK (display.getTitleText() == "loop.wav");
    CHECK (display.getErrorText().contains ("too long.wav"));
    CHECK (display.getErrorText().contains ("up to 10 s"));
}

TEST_CASE ("The window takes one dropped WAV, AIFF or MP3 file")
{
    EditorFixture f;
    CHECK (f.editor->isInterestedInFileDrag ({ "/tmp/a.wav" }));
    CHECK (f.editor->isInterestedInFileDrag ({ "/tmp/a.aiff" }));
    CHECK (f.editor->isInterestedInFileDrag ({ "/tmp/a.mp3" }));
    CHECK_FALSE (f.editor->isInterestedInFileDrag ({ "/tmp/a.txt" }));
    CHECK_FALSE (f.editor->isInterestedInFileDrag ({ "/tmp/a.wav", "/tmp/b.wav" }));

    const auto file = f.writeFile ("dropped.wav", 0.5);
    f.editor->filesDropped ({ file.getFullPathName() }, 100, 100);
    REQUIRE (testing::waitForLoad (f.processor));
    f.editor->syncWithProcessor();
    CHECK (f.editor->getSampleDisplay().getTitleText() == "dropped.wav");
}

// Run explicitly: ChopperTests "[snapshot]"
TEST_CASE ("Write editor snapshots", "[.snapshot]")
{
    EditorFixture f;
    const auto write = [&f] (const char* path)
    {
        f.editor->syncWithProcessor();
        const auto image = f.editor->createComponentSnapshot (f.editor->getLocalBounds(), true, 2.0f);
        const juce::File file (path);
        file.deleteFile();
        juce::FileOutputStream stream (file);
        REQUIRE (stream.openedOk());
        juce::PNGImageFormat png;
        REQUIRE (png.writeImageToStream (image, stream));
    };

    write ("/tmp/chopper_ui_empty.png");
    f.processor.loadFile (f.writeFile ("long_pad.wav", 12.0));
    write ("/tmp/chopper_ui_empty_error.png");
    REQUIRE (f.processor.loadFile (f.writeFile ("amen_120.wav", 4.21, 2)).wasOk());
    write ("/tmp/chopper_ui.png");
    f.processor.loadFile (f.writeFile ("long_pad.wav", 12.0));
    write ("/tmp/chopper_ui_error.png");
}
