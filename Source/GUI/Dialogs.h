#pragma once
#include <JuceHeader.h>
#include <functional>
#include <memory>
#include "XPStyle.h"
#include "BrowserChrome.h"

class InternetReverbExplorerProcessor;

// XP modal windows drawn inside the editor (scale with the UI, work in every
// DAW, never open OS windows). One dialog at a time.
namespace XP
{
enum class Icon { none, info, warning, error, question, ie };

class DialogWindow;

class DialogHost final : public juce::Component
{
public:
    DialogHost();
    ~DialogHost() override;
    void show (std::unique_ptr<DialogWindow>);
    void closeCurrent();
    bool isShowingDialog() const noexcept { return current != nullptr; }
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
private:
    std::unique_ptr<DialogWindow> current;
};

class DialogWindow : public juce::Component
{
public:
    DialogWindow (const juce::String& title, std::unique_ptr<juce::Component> body,
                  const juce::StringArray& buttons, std::function<void (int)> onResult);
    ~DialogWindow() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    juce::Component* getBody() const noexcept { return body.get(); }
    juce::TextButton* getButton (int i) const noexcept { return juce::isPositiveAndBelow (i, buttons.size()) ? buttons[i] : nullptr; }
    void finish (int result);
    void flash();
    DialogHost* host = nullptr;
    int escapeResult = 0;
    std::function<bool (int)> canClose;   // return false to keep the window open (e.g. Apply)
private:
    static constexpr int captionHeight = 54, border = 6, buttonRowHeight = 74;
    juce::String title;
    std::unique_ptr<juce::Component> body;
    juce::OwnedArray<juce::TextButton> buttons;
    IE::CaptionButton closeButton { 2 };
    std::function<void (int)> onResult;
    juce::ComponentDragger dragger;
    int flashCount = 0;
    struct Flasher;
    std::unique_ptr<juce::Timer> flasher;
};

void drawIcon (juce::Graphics&, juce::Rectangle<float>, Icon);

void showMessage (DialogHost&, const juce::String& title, const juce::String& text, Icon,
                  const juce::StringArray& buttons = { "OK" }, std::function<void (int)> onResult = nullptr);
void showTextInput (DialogHost&, const juce::String& title, const juce::String& prompt, const juce::String& initial,
                    std::function<void (const juce::String&)> onOk);
}

// Internet Reverb Explorer dialogs ------------------------------------------
namespace IRXDialogs
{
void showSearch (XP::DialogHost&, InternetReverbExplorerProcessor&);
void showFavorites (XP::DialogHost&, InternetReverbExplorerProcessor&);
void showHistory (XP::DialogHost&, InternetReverbExplorerProcessor&, std::function<void (int)> jumpTo);
void showSavePreset (XP::DialogHost&, InternetReverbExplorerProcessor&);
void showHelp (XP::DialogHost&);
void showAbout (XP::DialogHost&);
}

// "The page cannot be displayed": shown inside the page area for unknown addresses.
class NotFoundPage final : public juce::Component
{
public:
    NotFoundPage();
    void paint (juce::Graphics&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void setAddress (const juce::String& a) { address = a; repaint(); }
    std::function<void (const juce::String& url)> onLink;
private:
    juce::Rectangle<int> linkRect (int i) const;
    juce::String address;
    int hot = -1;
};
