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

    auto text = bounds.withSizeKeepingCentre (bounds.getWidth(), 44.0f);
    g.setColour (colours::text);
    g.setFont (font (20.0f, true));
    g.drawText ("Play", text.removeFromTop (24.0f), juce::Justification::centred);
    g.setColour (colours::muted);
    g.setFont (font (sizes::valueFont));
    g.drawText ("click to audition, or send MIDI", text, juce::Justification::centred);
}
}
