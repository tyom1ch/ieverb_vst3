#pragma once
#include <JuceHeader.h>
#include <array>
#include <functional>
#include "XPStyle.h"

// Grey XP-era knob with a dotted scale and a black pointer.
class Knob final : public juce::Slider
{
public:
    Knob();
    void paint (juce::Graphics&) override;
};

// Sunken value field under a knob; click to type a value.
class ValueBox final : public juce::Label, private juce::Slider::Listener
{
public:
    explicit ValueBox (juce::Slider&);
    ~ValueBox() override;
    void refresh();
private:
    void sliderValueChanged (juce::Slider*) override { refresh(); }
    void textWasEdited() override;
    juce::Slider& slider;
};

// The seven main controls on a light panel, labels above each knob.
class KnobPanel final : public juce::Component
{
public:
    KnobPanel();
    void paint (juce::Graphics&) override;
    void resized() override;
    std::array<Knob, 7> knobs;
    std::array<std::unique_ptr<ValueBox>, 7> values;
    static constexpr std::array<const char*, 7> names { "Decay", "Pre-Delay", "Size", "Diffusion", "Damping", "Width", "Mix" };
};

// Right-hand dark blue panel: Algorithm, Quality, check boxes, context control.
class ReverbSidePanel final : public juce::Component
{
public:
    ReverbSidePanel();
    void paint (juce::Graphics&) override;
    void resized() override;

    juce::ComboBox algorithm, quality, context;
    juce::ToggleButton modulation { "Modulation" }, shimmer { "Shimmer" }, infinite { "Infinite" }, reverse { "Reverse" };
    juce::TextButton help { "?" };
    juce::String contextLabel;   // "Colour", "Interval" or empty
};
