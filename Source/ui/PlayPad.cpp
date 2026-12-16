#include "ui/PlayPad.h"

#include "ui/KickerLookAndFeel.h"

namespace kicker::ui
{
namespace
{
constexpr double flashMs = 150.0;
}

PlayPad::PlayPad()
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    setTitle ("Play");
    setDescription ("Click to audition, or send MIDI");
}

void PlayPad::flash()
{
    litUntil = juce::Time::getMillisecondCounterHiRes() + flashMs;
    repaint();
    startTimer (static_cast<int> (flashMs) + 10);
}

void PlayPad::timerCallback()
{
    stopTimer();
    repaint();
}

void PlayPad::mouseDown (const juce::MouseEvent&)
{
    if (onPlay)
        onPlay();
    flash();
}

void PlayPad::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat().reduced (1.0f);
    const bool lit = isLit();

    g.setColour (colours::accent.withAlpha (lit ? 0.35f : 0.12f));
    g.fillRoundedRectangle (bounds, sizes::panelCorner);
    g.setColour (colours::accent);
    g.drawRoundedRectangle (bounds, sizes::panelCorner, 2.0f);

    // "Play" and the hint on one line, centred together.
    const juce::String title ("Play");
    const juce::String hint ("click to audition, or send MIDI");
    const auto titleFont = font (18.0f, true);
    const auto hintFont = font (sizes::valueFont);
    const float gap = 12.0f;
    const float titleWidth = juce::GlyphArrangement::getStringWidth (titleFont, title) + 2.0f;
    const float hintWidth = juce::GlyphArrangement::getStringWidth (hintFont, hint) + 2.0f;
    auto line = bounds.withSizeKeepingCentre (titleWidth + gap + hintWidth, bounds.getHeight());

    g.setColour (colours::text);
    g.setFont (titleFont);
    g.drawText (title, line.removeFromLeft (titleWidth), juce::Justification::centredLeft);
    line.removeFromLeft (gap);
    g.setColour (colours::muted);
    g.setFont (hintFont);
    g.drawText (hint, line, juce::Justification::centredLeft);
}
}
