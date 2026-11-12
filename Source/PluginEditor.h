#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "GUI/Layout.h"
#include "GUI/XPStyle.h"
#include "GUI/BrowserChrome.h"
#include "GUI/ExplorerBar.h"
#include "GUI/ReverbControls.h"
#include "GUI/TailVisualizer.h"
#include "GUI/Dialogs.h"
#include "GUI/InternetOptions.h"

class InternetReverbExplorerEditor final : public juce::AudioProcessorEditor,
                                           private juce::Timer,
                                           private juce::MenuBarModel
{
public:
    explicit InternetReverbExplorerEditor (InternetReverbExplorerProcessor&);
    ~InternetReverbExplorerEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

private:
    class Content final : public juce::Component
    {
    public:
        explicit Content (InternetReverbExplorerEditor& e) : owner (e) {}
        void paint (juce::Graphics& g) override { owner.paintContent (g); }
    private:
        InternetReverbExplorerEditor& owner;
    };

    void paintContent (juce::Graphics&);
    void timerCallback() override;

    // Browser actions
    void goBack();
    void goForward();
    void goHome();
    void toggleStop();
    void refresh();
    void openUrl (const juce::String&);
    void showHistoryMenu (bool backList, juce::Component* target);
    void showLinksMenu (juce::Component* target);
    void exportPreset();
    void importPreset();
    void copySettings();
    void pasteSettings();
    void addCurrentToFavorites();
    void presetContextMenu (int entry, juce::Point<int>);
    void hide404();

    // UI state
    void setUiScale (float);
    void fitLargestScale();
    void updateExplorer();
    void updateContextControl();
    void setChoiceParam (const char* id, int index);

    // MenuBarModel
    juce::StringArray getMenuBarNames() override;
    juce::PopupMenu getMenuForIndex (int, const juce::String&) override;
    void menuItemSelected (int, int) override;

    InternetReverbExplorerProcessor& processor;
    XP::LookAndFeel lnf;
    Content content { *this };

    IE::TitleBar titleBar;
    juce::MenuBarComponent menuBar;
    IE::Throbber throbber;
    std::unique_ptr<IE::ToolButton> backB, forwardB, stopB, refreshB, homeB, searchB, favoritesB, historyB, mailB;
    IE::AddressBar address;
    ExplorerBar explorer;
    KnobPanel knobs;
    ReverbSidePanel side;
    std::unique_ptr<TailVisualizer> visualizer;
    IE::StatusBar status;
    NotFoundPage notFound;
    XP::DialogHost dialogs;
    juce::TooltipWindow tooltip { &content, 700 };
    std::unique_ptr<juce::FileChooser> chooser;

    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    using BA = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using CA = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    std::array<std::unique_ptr<SA>, 7> knobAttachments;
    std::unique_ptr<CA> qualityAttachment;
    std::unique_ptr<BA> modulationAttachment, shimmerAttachment, freezeAttachment, reverseAttachment;

    juce::Image header;
    std::array<juce::Image, 8> banners;
    int shownAlgorithm = -1, previousAlgorithm = -1;
    float bannerFade = 1.0f;
    float currentScale = 1.0f;
    juce::String presetShown, contextKind;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (InternetReverbExplorerEditor)
};
