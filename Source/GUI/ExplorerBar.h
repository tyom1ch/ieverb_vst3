#pragma once
#include <JuceHeader.h>
#include <functional>
#include "XPStyle.h"

// IE6 Explorer Bar with two collapsible task panes:
//   "Reverb Sites" - the eight algorithms (click = navigate)
//   "My Presets"   - favorite presets (click = load)
class ExplorerBar final : public juce::Component
{
public:
    struct Item { juce::String text; int id = 0; bool selected = false; };

    ExplorerBar();
    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    void setSites (const juce::Array<Item>& items);
    void setPresets (const juce::Array<Item>& items);

    std::function<void (int id)> onSite, onPreset;
    std::function<void (int id, juce::Point<int>)> onPresetContext;   // right click

private:
    enum class Hit { none, sitesHeader, presetsHeader, site, preset };
    struct HitResult { Hit kind = Hit::none; int index = -1; };
    HitResult findHit (juce::Point<int>) const;
    juce::Rectangle<int> sitesHeader() const, presetsHeader() const, presetsBody() const;
    juce::Rectangle<int> rowRect (bool presets, int index) const;

    juce::Array<Item> sites, presets;
    bool sitesCollapsed = false, presetsCollapsed = false;
    HitResult hover;
    int presetScroll = 0;
    juce::Image folder, star, globe;
};
