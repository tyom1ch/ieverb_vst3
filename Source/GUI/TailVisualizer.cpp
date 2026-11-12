#include "TailVisualizer.h"
#include "XPStyle.h"

TailVisualizer::TailVisualizer (irx::EnergyFifo& f) : fifo (f)
{
    setTooltip ("Wet signal envelope (real audio). Click to switch dB / linear view.");
    startTimerHz (30);
}

void TailVisualizer::timerCallback()
{
    float v;
    bool any = false;
    while (fifo.pop (v)) {
        history[static_cast<size_t> (writePos)] = v;
        writePos = (writePos + 1) % columns;
        lastPeak = v;
        any = true;
    }
    if (any) repaint();
}

void TailVisualizer::mouseUp (const juce::MouseEvent&) { toggleScale(); }

void TailVisualizer::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    // Bevelled frame + dark navy screen.
    g.setColour (juce::Colour (0xff8090c0)); g.drawRect (b, 2.0f);
    const auto screen = b.reduced (4.0f);
    g.setColour (juce::Colour (0xff0a0b2c));
    g.fillRect (screen);
    g.setColour (juce::Colour (0xff1d2160));
    for (int i = 1; i < 12; ++i) {
        const float x = screen.getX() + screen.getWidth() * static_cast<float> (i) / 12.0f;
        g.drawVerticalLine (static_cast<int> (x), screen.getY(), screen.getBottom());
    }
    for (int i = 1; i < 4; ++i) {
        const float y = screen.getY() + screen.getHeight() * static_cast<float> (i) / 4.0f;
        g.drawHorizontalLine (static_cast<int> (y), screen.getX(), screen.getRight());
    }

    const auto level = [this] (float v) {
        if (! decibels) return juce::jlimit (0.0f, 1.0f, v);
        const float db = juce::Decibels::gainToDecibels (v, -66.0f);
        return juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f);
    };
    const float colW = screen.getWidth() / static_cast<float> (columns);
    juce::Path fill;
    fill.startNewSubPath (screen.getX(), screen.getBottom());
    for (int i = 0; i < columns; ++i) {
        const float v = level (history[static_cast<size_t> ((writePos + i) % columns)]);
        fill.lineTo (screen.getX() + static_cast<float> (i) * colW, screen.getBottom() - v * (screen.getHeight() - 4.0f));
    }
    fill.lineTo (screen.getRight(), screen.getBottom());
    fill.closeSubPath();
    juce::ColourGradient grad (juce::Colour (0xffb7a8ff), 0.0f, screen.getY(), juce::Colour (0xff3a2ca8), 0.0f, screen.getBottom(), false);
    grad.addColour (0.5, juce::Colour (0xff6f5cff));
    g.saveState();
    g.reduceClipRegion (screen.toNearestInt());
    g.setGradientFill (grad);
    g.fillPath (fill);
    g.setColour (juce::Colour (0xffd9d2ff).withAlpha (0.85f));
    g.strokePath (fill, juce::PathStrokeType (1.4f));
    g.restoreState();

    g.setColour (juce::Colour (0xff9aa6ff));
    g.setFont (XP::font (17.0f));
    const juce::String scale = decibels ? "-60..0 dB" : "linear";
    g.drawText ("WET  " + scale + "  " + juce::String (juce::Decibels::gainToDecibels (lastPeak, -100.0f), 1) + " dBFS",
                screen.reduced (8.0f, 4.0f).toNearestInt(), juce::Justification::topRight);
}
