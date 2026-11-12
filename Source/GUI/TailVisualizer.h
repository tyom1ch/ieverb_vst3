#pragma once
#include <JuceHeader.h>
#include <array>
#include "DSP/ReverbChain.h"

// Scrolling history of the wet signal's envelope (peak per 256 samples),
// read from the lock-free FIFO filled on the audio thread.
class TailVisualizer final : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    explicit TailVisualizer (irx::EnergyFifo&);
    void paint (juce::Graphics&) override;
    void mouseUp (const juce::MouseEvent&) override;   // click: toggle linear / dB view
    void toggleScale() { decibels = ! decibels; repaint(); }
private:
    void timerCallback() override;
    irx::EnergyFifo& fifo;
    static constexpr int columns = 600;
    std::array<float, columns> history {};
    int writePos = 0;
    bool decibels = true;
    float lastPeak = 0.0f;
};
