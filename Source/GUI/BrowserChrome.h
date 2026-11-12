#pragma once
#include <JuceHeader.h>
#include <functional>
#include "XPStyle.h"

// Internet Explorer 6 window chrome: caption, toolbar buttons, address bar,
// throbber and status bar. Pure UI: actions are wired by the editor.
namespace IE
{
class CaptionButton final : public juce::Button
{
public:
    explicit CaptionButton (int k) : juce::Button ({}), kind (k) {}
    void paintButton (juce::Graphics& g, bool hover, bool down) override { XP::drawCaptionButton (g, getLocalBounds().toFloat(), kind, hover, down); }
private:
    int kind;
};

class TitleBar final : public juce::Component
{
public:
    TitleBar();
    void paint (juce::Graphics&) override;
    void resized() override;
    std::function<void()> onMinimise, onMaximise, onClose;
private:
    CaptionButton minButton { 0 }, maxButton { 1 }, closeButton { 2 };
    juce::Image icon;
};

// Toolbar button. Layout "side": icon with caption on its right (Back/Forward);
// "below": caption under the icon. Optional drop-down arrow segment.
class ToolButton final : public juce::Button
{
public:
    enum class Layout { side, below };
    ToolButton (const juce::String& caption, juce::Image icon, Layout, bool withDropDown = false);
    void paintButton (juce::Graphics&, bool hover, bool down) override;
    void mouseDown (const juce::MouseEvent&) override;
    std::function<void()> onDropDown;
private:
    juce::Image image, disabledImage;
    Layout layout;
    bool dropDown;
};

class Throbber final : public juce::Component, private juce::Timer
{
public:
    Throbber();
    void setBusy (bool b);
    void paint (juce::Graphics&) override;
private:
    void timerCallback() override { phase += 0.12f; repaint(); }
    juce::Image logo;
    bool busy = false;
    float phase = 0.0f;
};

class AddressBar final : public juce::Component
{
public:
    AddressBar();
    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;
    void setUrl (const juce::String&);
    std::function<void (const juce::String&)> onGo;       // URL typed or picked
    std::function<juce::StringArray()> getSuggestions;  // drop-down list
    std::function<void (juce::Component*)> onLinks;     // "Links" menu
private:
    struct Drop final : public juce::Button
    {
        Drop() : juce::Button ("drop") {}
        void paintButton (juce::Graphics& g, bool hover, bool down) override { XP::drawDropButton (g, getLocalBounds().toFloat(), hover, down, true); }
    };
    struct Go final : public juce::Button
    {
        Go() : juce::Button ("Go") {}
        void paintButton (juce::Graphics&, bool hover, bool down) override;
        juce::Image icon;
    };
    struct Links final : public juce::Button
    {
        Links() : juce::Button ("Links") {}
        void paintButton (juce::Graphics&, bool hover, bool down) override;
    };
    juce::TextEditor field;
    Drop drop;
    Go go;
    Links links;
    juce::Image ieIcon;
};

class StatusBar final : public juce::Component
{
public:
    StatusBar();
    void paint (juce::Graphics&) override;
    void setTexts (const juce::String& status, const juce::String& decay, const juce::String& cpu);
private:
    juce::String statusText { "Done" }, decayText, cpuText;
    juce::Image globe;
};
}
