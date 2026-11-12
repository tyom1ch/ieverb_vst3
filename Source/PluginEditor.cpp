#include "PluginEditor.h"
#include "Parameters.h"

namespace P = IRXParams;
namespace L = IRXUI::L;

namespace
{
juce::Rectangle<int> rect (IRXUI::R r) { return { r.x, r.y, r.w, r.h }; }

constexpr std::array<const char*, 7> knobIds { P::decay, P::predelay, P::size, P::diffusion, P::damping, P::width, P::mix };
constexpr std::array<const char*, 7> knobTips {
    "Decay: reverb time (RT60), 0.1 - 60 s. Double-click to reset.",
    "Pre-Delay: gap before the reverb starts, 0 - 500 ms.",
    "Size: scales the space, 0 - 200 %.",
    "Diffusion: echo density and attack smearing.",
    "Damping: highs above this frequency die away faster.",
    "Width: stereo width of the reverb, 0 - 200 %.",
    "Mix: dry / wet balance." };
constexpr std::array<const char*, 8> bannerNames { "room", "hall", "plate", "vintage", "shimmer", "infinite", "ambient", "experimental" };
constexpr std::array<int, 9> intervalChoices { -24, -12, -7, -5, 5, 7, 12, 19, 24 };

enum MenuIds
{
    mNew = 1, mOpen, mSave, mSaveAs, mRename, mDelete, mProperties, mClose,
    mUndo = 20, mRedo, mCopy, mPaste, mFind,
    mStop = 40, mRefresh, mBack, mForward, mHome, mVisualDb,
    mAddFav = 60, mOrganize,
    mOptions = 80, mSearch, mHistory,
    mHelp = 100, mAbout,
    mScaleBase = 300, mGoBase = 400, mFavBase = 1000
};
}

InternetReverbExplorerEditor::InternetReverbExplorerEditor (InternetReverbExplorerProcessor& p)
    : AudioProcessorEditor (&p), processor (p)
{
    float initialScale = processor.getEditorScale();
    setLookAndFeel (&lnf);
    setOpaque (true);
    content.setOpaque (true);
    content.setBounds (0, 0, IRXUI::designWidth, IRXUI::designHeight);
    addAndMakeVisible (content);
    setWantsKeyboardFocus (true);

    header = XP::asset ("header");
    for (size_t i = 0; i < banners.size(); ++i) banners[i] = XP::asset (bannerNames[i]);

    // Caption, menu, throbber ------------------------------------------------
    titleBar.setBounds (rect (L::titleBar));
    titleBar.onMinimise = [this] { setUiScale (IRXUI::minimumScale); };
    titleBar.onMaximise = [this] { fitLargestScale(); };
    titleBar.onClose = [this] {
        XP::showMessage (dialogs, "Internet Reverb Explorer",
                         "Internet Reverb Explorer cannot close this window: it belongs to your DAW.\n\n"
                         "Close the plug-in window from the host. Your reverb will keep running.", XP::Icon::warning);
    };
    content.addAndMakeVisible (titleBar);
    menuBar.setModel (this);
    menuBar.setBounds (rect (L::menuBar));
    content.addAndMakeVisible (menuBar);
    throbber.setBounds (rect (L::throbber));
    content.addAndMakeVisible (throbber);

    // Toolbar ---------------------------------------------------------------
    auto backIcon = XP::asset ("back");
    juce::Image forwardIcon (juce::Image::ARGB, backIcon.getWidth(), backIcon.getHeight(), true);
    {
        juce::Graphics g (forwardIcon);   // the reference only shows a disabled Forward: mirror Back
        g.drawImageTransformed (backIcon, juce::AffineTransform::scale (-1.0f, 1.0f).translated (static_cast<float> (backIcon.getWidth()), 0.0f));
    }
    using TB = IE::ToolButton;
    backB = std::make_unique<TB> ("Back", backIcon, TB::Layout::side, true);
    forwardB = std::make_unique<TB> ("Forward", forwardIcon, TB::Layout::side, true);
    stopB = std::make_unique<TB> ("Stop", XP::asset ("stop"), TB::Layout::below);
    refreshB = std::make_unique<TB> ("Refresh", XP::asset ("refresh"), TB::Layout::below);
    homeB = std::make_unique<TB> ("Home", XP::asset ("home"), TB::Layout::below);
    searchB = std::make_unique<TB> ("Search", XP::asset ("search"), TB::Layout::below);
    favoritesB = std::make_unique<TB> ("Favorites", XP::asset ("favorites"), TB::Layout::below);
    historyB = std::make_unique<TB> ("History", XP::asset ("history"), TB::Layout::below);
    mailB = std::make_unique<TB> ("Mail", XP::asset ("mail"), TB::Layout::below);
    TB* order[] { backB.get(), forwardB.get(), stopB.get(), refreshB.get(), homeB.get(), searchB.get(), favoritesB.get(), historyB.get(), mailB.get() };
    const char* tips[] {
        "Back: previous page / undo the last change (Alt+Left)", "Forward: next page / redo (Alt+Right)",
        "Stop: no new sound enters the reverb, the tail rings out (Esc)", "Refresh: new random modulation (F5)",
        "Home: go to your start page", "Search presets by name, category or tag (Ctrl+F)",
        "Favorites (Ctrl+I)", "History of visited pages and edits (Ctrl+H)", "Mail: export the current preset to a file" };
    for (int i = 0; i < 9; ++i) {
        const auto t = L::tools[static_cast<size_t> (i)];
        order[i]->setBounds (t.centre - t.width / 2, L::toolbar.y + 4, t.width, L::toolbar.h - 8);
        order[i]->setTooltip (tips[i]);
        content.addAndMakeVisible (order[i]);
    }
    backB->setBounds (20, L::toolbar.y + 4, 160, L::toolbar.h - 8);
    forwardB->setBounds (190, L::toolbar.y + 4, 185, L::toolbar.h - 8);
    backB->onClick = [this] { goBack(); };
    forwardB->onClick = [this] { goForward(); };
    backB->onDropDown = [this] { showHistoryMenu (true, backB.get()); };
    forwardB->onDropDown = [this] { showHistoryMenu (false, forwardB.get()); };
    stopB->onClick = [this] { toggleStop(); };
    refreshB->onClick = [this] { refresh(); };
    homeB->onClick = [this] { goHome(); };
    searchB->onClick = [this] { IRXDialogs::showSearch (dialogs, processor); };
    favoritesB->onClick = [this] { IRXDialogs::showFavorites (dialogs, processor); };
    historyB->onClick = [this] { IRXDialogs::showHistory (dialogs, processor, [this] (int page) {
        if (auto* pg = processor.history.jumpTo (page)) { processor.restoreSnapshot (pg->state); hide404(); }
    }); };
    mailB->onClick = [this] { exportPreset(); };

    // Address bar -------------------------------------------------------------
    address.setBounds (rect (L::addressRow));
    address.onGo = [this] (const juce::String& url) { openUrl (url); };
    address.getSuggestions = [this] {
        juce::StringArray s;
        for (auto a : P::displayOrder) s.add (juce::String ("reverb://") + irx::algorithmSlug (a));
        for (auto i : processor.presets.favorites()) s.add (processor.presets.getEntries().getReference (i).name);
        return s;
    };
    address.onLinks = [this] (juce::Component* c) { showLinksMenu (c); };
    content.addAndMakeVisible (address);

    // Explorer bar ------------------------------------------------------------
    explorer.setBounds (rect (L::explorer));
    explorer.onSite = [this] (int alg) { hide404(); processor.navigateTo (static_cast<irx::Algorithm> (alg)); };
    explorer.onPreset = [this] (int entry) { hide404(); processor.presets.load (entry); };
    explorer.onPresetContext = [this] (int entry, juce::Point<int> pos) { presetContextMenu (entry, pos); };
    content.addAndMakeVisible (explorer);

    // Controls ------------------------------------------------------------------
    knobs.setBounds (rect (L::knobPanel));
    content.addAndMakeVisible (knobs);
    for (size_t i = 0; i < knobIds.size(); ++i) {
        knobAttachments[i] = std::make_unique<SA> (processor.apvts, knobIds[i], knobs.knobs[i]);
        auto* param = processor.apvts.getParameter (knobIds[i]);
        knobs.knobs[i].setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));
        knobs.knobs[i].setTooltip (knobTips[i]);
        knobs.values[i]->refresh();
        knobs.values[i]->setTooltip ("Click to type a value");
    }
    side.setBounds (rect (L::sidePanel));
    content.addAndMakeVisible (side);
    const auto labels = P::displayNames();
    for (int i = 0; i < 8; ++i) side.algorithm.addItem (labels[i], static_cast<int> (P::displayOrder[static_cast<size_t> (i)]) + 1);
    side.algorithm.onChange = [this] {
        const int id = side.algorithm.getSelectedId();
        if (id > 0 && id - 1 != static_cast<int> (processor.getAlgorithm())) { hide404(); processor.navigateTo (static_cast<irx::Algorithm> (id - 1)); }
    };
    qualityAttachment = std::make_unique<CA> (processor.apvts, P::quality, side.quality);
    modulationAttachment = std::make_unique<BA> (processor.apvts, P::modulation, side.modulation);
    shimmerAttachment = std::make_unique<BA> (processor.apvts, P::shimmeron, side.shimmer);
    freezeAttachment = std::make_unique<BA> (processor.apvts, P::freeze, side.infinite);
    reverseAttachment = std::make_unique<BA> (processor.apvts, P::reverse, side.reverse);
    side.help.onClick = [this] { IRXDialogs::showHelp (dialogs); };
    side.context.onChange = [this] {
        const int id = side.context.getSelectedId();
        if (id <= 0) return;
        if (contextKind == "vintage") setChoiceParam (P::vintagemode, id - 1);
        else if (contextKind == "pitch") {
            if (auto* prm = processor.apvts.getParameter (P::pitch)) {
                prm->beginChangeGesture();
                prm->setValueNotifyingHost (prm->convertTo0to1 (static_cast<float> (intervalChoices[static_cast<size_t> (id - 1)])));
                prm->endChangeGesture();
            }
        }
    };

    visualizer = std::make_unique<TailVisualizer> (processor.energyFifo());
    visualizer->setBounds (rect (L::visualizer));
    content.addAndMakeVisible (*visualizer);

    status.setBounds (rect (L::statusBar));
    content.addAndMakeVisible (status);

    notFound.setBounds (L::banner.x, L::banner.y, L::sidePanel.x + L::sidePanel.w - L::banner.x, L::sidePanel.h);
    notFound.onLink = [this] (const juce::String& url) { openUrl (url); };
    content.addChildComponent (notFound);

    dialogs.setBounds (content.getLocalBounds());
    content.addChildComponent (dialogs);

    processor.presets.onChange = [safe = juce::Component::SafePointer<InternetReverbExplorerEditor> (this)] {
        if (safe != nullptr) { safe->presetShown = {}; safe->updateExplorer(); }
    };
    updateExplorer();

    // Window size --------------------------------------------------------------
    setResizable (true, true);
    setResizeLimits (IRXUI::windowWidth (IRXUI::minimumScale), IRXUI::windowHeight (IRXUI::minimumScale),
                     IRXUI::windowWidth (IRXUI::maximumScale), IRXUI::windowHeight (IRXUI::maximumScale));
    if (auto* c = getConstrainer()) c->setFixedAspectRatio (static_cast<double> (IRXUI::designWidth) / IRXUI::designHeight);
    if (const auto* d = juce::Desktop::getInstance().getDisplays().getDisplayForPoint (juce::Desktop::getMousePosition().toFloat()))
        initialScale = juce::jmin (initialScale, (d->userBounds.getWidth() - 80.0f) / static_cast<float> (IRXUI::windowWidth (1.0f)),
                                   (d->userBounds.getHeight() - 120.0f) / static_cast<float> (IRXUI::windowHeight (1.0f)));
    setUiScale (initialScale);
    startTimerHz (30);
}

InternetReverbExplorerEditor::~InternetReverbExplorerEditor()
{
    stopTimer();
    processor.presets.onChange = nullptr;
    menuBar.setModel (nullptr);
    setLookAndFeel (nullptr);
}

//==============================================================================
void InternetReverbExplorerEditor::paint (juce::Graphics& g) { g.fillAll (XP::C::frame); }

void InternetReverbExplorerEditor::resized()
{
    const auto pl = IRXUI::fit (getWidth(), getHeight());
    content.setTransform (juce::AffineTransform::scale (pl.factor).translated (pl.x, pl.y));
    currentScale = IRXUI::scaleForFactor (pl.factor);
    processor.setEditorScale (currentScale);
}

void InternetReverbExplorerEditor::setUiScale (float s)
{
    s = IRXUI::validScale (s);
    setSize (IRXUI::windowWidth (s), IRXUI::windowHeight (s));
}

void InternetReverbExplorerEditor::fitLargestScale()
{
    float best = IRXUI::maximumScale;
    if (const auto* d = juce::Desktop::getInstance().getDisplays().getDisplayForRect (getScreenBounds()))
        best = juce::jmin (best, (d->userBounds.getWidth() - 80.0f) / static_cast<float> (IRXUI::windowWidth (1.0f)),
                           (d->userBounds.getHeight() - 120.0f) / static_cast<float> (IRXUI::windowHeight (1.0f)));
    setUiScale (best);
}

void InternetReverbExplorerEditor::paintContent (juce::Graphics& g)
{
    g.fillAll (XP::C::face);
    XP::drawWindowFrame (g, content.getLocalBounds().toFloat(), static_cast<float> (L::titleBar.h), 6.0f);
    // Toolbar band with etched separators (menu, toolbar, address rows).
    XP::drawToolbarBackground (g, rect (L::toolbar).toFloat());
    XP::drawToolbarBackground (g, rect (L::addressRow).toFloat());
    XP::drawEtchedLine (g, L::toolbar.x, L::toolbar.y - 2, L::toolbar.w, false);
    XP::drawEtchedLine (g, L::addressRow.x, L::addressRow.y - 2, L::addressRow.w, false);
    XP::drawEtchedLine (g, L::addressRow.x, L::page.y - 3, L::addressRow.w, false);
    for (int x : L::toolSeparators) XP::drawEtchedLine (g, x, L::toolbar.y + 10, L::toolbar.h - 20, true);
    // Grip dots at the left of each band
    g.setColour (XP::C::shadow);
    for (const int y0 : { L::toolbar.y, L::addressRow.y })
        for (int y = y0 + 8; y < y0 + 40; y += 6) g.fillRect (10, y, 2, 3);

    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    g.drawImage (header, rect (L::header).toFloat(), juce::RectanglePlacement::stretchToFit);

    // Page background
    g.setColour (juce::Colour (0xffc6d3f7));
    g.fillRect (L::banner.x, L::banner.y, L::sidePanel.x + L::sidePanel.w - L::banner.x, L::visualizer.y - L::banner.y + L::visualizer.h + 8);

    // Algorithm banner with a short crossfade between pages.
    const auto br = rect (L::banner).toFloat();
    const auto placement = juce::RectanglePlacement::xLeft | juce::RectanglePlacement::yMid | juce::RectanglePlacement::fillDestination;
    g.saveState();
    g.reduceClipRegion (br.toNearestInt());
    if (previousAlgorithm >= 0 && bannerFade < 1.0f) g.drawImage (banners[static_cast<size_t> (previousAlgorithm)], br, placement);
    if (shownAlgorithm >= 0) {
        g.setOpacity (bannerFade);
        g.drawImage (banners[static_cast<size_t> (shownAlgorithm)], br, placement);
        g.setOpacity (1.0f);
    }
    g.restoreState();
    g.setColour (juce::Colour (0xff8a98c8));
    g.drawRect (br, 2.0f);
}

//==============================================================================
void InternetReverbExplorerEditor::timerCallback()
{
    if (std::abs (processor.getEditorScale() - currentScale) > 0.001f) setUiScale (processor.getEditorScale());

    const int alg = static_cast<int> (processor.getAlgorithm());
    if (alg != shownAlgorithm) {
        previousAlgorithm = shownAlgorithm;
        shownAlgorithm = alg;
        bannerFade = previousAlgorithm < 0 ? 1.0f : 0.0f;
        side.algorithm.setSelectedId (alg + 1, juce::dontSendNotification);
        updateExplorer();
        updateContextControl();
    }
    if (bannerFade < 1.0f) { bannerFade = juce::jmin (1.0f, bannerFade + 0.08f); content.repaint (rect (L::banner)); }
    if (presetShown != processor.presets.getCurrentName()) updateExplorer();

    const bool busy = processor.isTransitioning();
    throbber.setBusy (busy || bannerFade < 1.0f);
    if (! notFound.isVisible()) address.setUrl (processor.currentUrl());

    juce::String statusText = "Done";
    if (busy) statusText = "Opening page " + processor.currentUrl() + "...";
    else if (processor.isStopped()) statusText = "Stopped - no new input enters the reverb (press Stop again to resume)";
    else if (processor.apvts.getRawParameterValue (P::freeze)->load() > 0.5f) statusText = "Infinite - tail frozen";
    else if (notFound.isVisible()) statusText = "Cannot find server or DNS Error";
    status.setTexts (statusText, "Decay: " + P::secondsText (processor.apvts.getRawParameterValue (P::decay)->load()),
                     "CPU: " + juce::String (processor.getCpuLoad(), 1) + "%");

    backB->setEnabled (processor.history.canGoBack());
    forwardB->setEnabled (processor.history.canGoForward());
    stopB->setToggleState (processor.isStopped(), juce::dontSendNotification);

    // Disable controls that do nothing for this algorithm.
    const auto a = processor.getAlgorithm();
    const bool shimmerEnabled = P::isRelevant (a, P::shimmeron);
    side.shimmer.setEnabled (shimmerEnabled);
    side.shimmer.setTooltip (shimmerEnabled ? "Add pitch-shifted shimmer to Hall, Infinite or Ambient" : P::irrelevantReason (a, P::shimmeron));
    if (contextKind == "vintage") side.context.setSelectedId (juce::roundToInt (processor.apvts.getRawParameterValue (P::vintagemode)->load()) + 1, juce::dontSendNotification);
    if (contextKind == "pitch") {
        const int semis = juce::roundToInt (processor.apvts.getRawParameterValue (P::pitch)->load());
        int id = 0;
        for (size_t i = 0; i < intervalChoices.size(); ++i) if (intervalChoices[i] == semis) id = static_cast<int> (i) + 1;
        if (id > 0) side.context.setSelectedId (id, juce::dontSendNotification);
        else side.context.setText (P::semiText (static_cast<float> (semis)), juce::dontSendNotification);
    }
}

void InternetReverbExplorerEditor::updateExplorer()
{
    const int alg = static_cast<int> (processor.getAlgorithm());
    juce::Array<ExplorerBar::Item> sites;
    const auto labels = P::displayNames();
    for (int i = 0; i < 8; ++i) {
        const int id = static_cast<int> (P::displayOrder[static_cast<size_t> (i)]);
        sites.add ({ labels[i], id, id == alg });
    }
    explorer.setSites (sites);
    juce::Array<ExplorerBar::Item> favs;
    const auto& entries = processor.presets.getEntries();
    for (int i : processor.presets.favorites())
        favs.add ({ entries.getReference (i).name, i, entries.getReference (i).name == processor.presets.getCurrentName() });
    explorer.setPresets (favs);
    presetShown = processor.presets.getCurrentName();
}

void InternetReverbExplorerEditor::updateContextControl()
{
    const auto a = processor.getAlgorithm();
    side.context.clear (juce::dontSendNotification);
    contextKind = {};
    if (a == irx::Algorithm::vintage) {
        contextKind = "vintage";
        side.contextLabel = "Colour";
        side.context.addItemList ({ "1970s", "1980s", "1990s", "Modern" }, 1);
        side.context.setTooltip ("Vintage colour: internal sample rate, bandwidth and word length of the era");
    } else if (a == irx::Algorithm::shimmer || a == irx::Algorithm::experimental) {
        contextKind = "pitch";
        side.contextLabel = "Interval";
        for (size_t i = 0; i < intervalChoices.size(); ++i) side.context.addItem (P::semiText (static_cast<float> (intervalChoices[i])), static_cast<int> (i) + 1);
        side.context.setTooltip ("Pitch interval of the shimmer / grains (more values in Internet Options)");
    }
    side.context.setVisible (contextKind.isNotEmpty());
    side.repaint();
}

void InternetReverbExplorerEditor::setChoiceParam (const char* id, int index)
{
    if (auto* prm = processor.apvts.getParameter (id)) {
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (prm->convertTo0to1 (static_cast<float> (index)));
        prm->endChangeGesture();
    }
}

//==============================================================================
void InternetReverbExplorerEditor::hide404() { notFound.setVisible (false); }

void InternetReverbExplorerEditor::goBack()
{
    if (notFound.isVisible()) { hide404(); return; }   // like IE: Back leaves the error page
    if (auto* pg = processor.history.back()) processor.restoreSnapshot (pg->state);
}

void InternetReverbExplorerEditor::goForward()
{
    hide404();
    if (auto* pg = processor.history.forward()) processor.restoreSnapshot (pg->state);
}

void InternetReverbExplorerEditor::goHome()
{
    hide404();
    processor.navigateTo (static_cast<irx::Algorithm> (processor.defaultAlgorithm), false);
    processor.recordPage ("Home");
}

void InternetReverbExplorerEditor::toggleStop() { processor.setStopped (! processor.isStopped()); }

void InternetReverbExplorerEditor::refresh()
{
    processor.refreshModulation();
    status.setTexts ("Refreshing modulation...", {}, {});
}

void InternetReverbExplorerEditor::openUrl (const juce::String& raw)
{
    auto url = raw.trim();
    auto key = url.toLowerCase();
    if (key.startsWith ("reverb://")) key = key.substring (9);
    else if (key.startsWith ("http://") || key.startsWith ("www.")) key = key.fromFirstOccurrenceOf ("//", false, false);
    key = key.trimCharactersAtEnd ("/");
    for (int i = 0; i < irx::numAlgorithms; ++i) {
        const auto a = static_cast<irx::Algorithm> (i);
        if (key == irx::algorithmSlug (a)) { hide404(); processor.navigateTo (a); return; }
    }
    // reverb://<algorithm>/<preset> or a bare preset name ("dream hall", "dream-hall").
    const auto presetKey = key.fromLastOccurrenceOf ("/", false, false).replaceCharacters ("-_", "  ").trim();
    const auto& entries = processor.presets.getEntries();
    for (int i = 0; i < entries.size(); ++i)
        if (entries.getReference (i).name.toLowerCase() == presetKey) { hide404(); processor.presets.load (i); return; }
    // 404: the page changes, the audio does not.
    notFound.setAddress (url.startsWithIgnoreCase ("reverb://") ? url : "reverb://" + url);
    notFound.setVisible (true);
    notFound.toFront (false);
    dialogs.toFront (false);
}

void InternetReverbExplorerEditor::showHistoryMenu (bool backList, juce::Component* target)
{
    const auto list = backList ? processor.history.backList() : processor.history.forwardList();
    juce::PopupMenu m;
    for (int idx : list) m.addItem (idx + 1, processor.history.getPages().getReference (idx).title);
    m.addSeparator();
    m.addItem (-1, "History...");
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (target), [this] (int r) {
        if (r == -1) { historyB->triggerClick(); return; }
        if (r > 0) if (auto* pg = processor.history.jumpTo (r - 1)) { hide404(); processor.restoreSnapshot (pg->state); }
    });
}

void InternetReverbExplorerEditor::showLinksMenu (juce::Component* target)
{
    juce::PopupMenu m;
    const auto labels = P::displayNames();
    for (int i = 0; i < 8; ++i) m.addItem (i + 1, juce::String ("reverb://") + irx::algorithmSlug (P::displayOrder[static_cast<size_t> (i)]) + "   (" + labels[i] + ")");
    m.addSeparator();
    for (int i : processor.presets.favorites()) m.addItem (mFavBase + i, processor.presets.getEntries().getReference (i).name);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (target), [this] (int r) {
        if (r >= mFavBase) { hide404(); processor.presets.load (r - mFavBase); }
        else if (r > 0) { hide404(); processor.navigateTo (P::displayOrder[static_cast<size_t> (r - 1)]); }
    });
}

void InternetReverbExplorerEditor::exportPreset()
{
    const auto file = PresetManager::getFolder().getChildFile (processor.presets.getCurrentName() + PresetManager::extension);
    chooser = std::make_unique<juce::FileChooser> ("Mail / export preset", file, juce::String ("*") + PresetManager::extension);
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting,
        [safe = juce::Component::SafePointer<InternetReverbExplorerEditor> (this)] (const juce::FileChooser& fc) {
            if (safe == nullptr || fc.getResult() == juce::File()) return;
            const auto f = fc.getResult().withFileExtension (PresetManager::extension);
            if (safe->processor.presets.exportTo (f))
                XP::showMessage (safe->dialogs, "Mail", "The preset was saved as\n" + f.getFullPathName() + "\n\nAttach it to an e-mail or send it any other way.", XP::Icon::info);
            else
                XP::showMessage (safe->dialogs, "Mail", "Could not write " + f.getFullPathName(), XP::Icon::error);
        });
}

void InternetReverbExplorerEditor::importPreset()
{
    chooser = std::make_unique<juce::FileChooser> ("Open preset", PresetManager::getFolder(), juce::String ("*") + PresetManager::extension);
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [safe = juce::Component::SafePointer<InternetReverbExplorerEditor> (this)] (const juce::FileChooser& fc) {
            if (safe == nullptr || fc.getResult() == juce::File()) return;
            if (! safe->processor.presets.importFrom (fc.getResult()))
                XP::showMessage (safe->dialogs, "Open", "This file is not an Internet Reverb Explorer preset.", XP::Icon::error);
        });
}

void InternetReverbExplorerEditor::copySettings()
{
    if (auto xml = processor.snapshot().createXml())
        juce::SystemClipboard::copyTextToClipboard (xml->toString());
}

void InternetReverbExplorerEditor::pasteSettings()
{
    if (auto xml = juce::XmlDocument::parse (juce::SystemClipboard::getTextFromClipboard()))
        if (xml->hasTagName ("SNAPSHOT")) {
            processor.restoreSnapshot (juce::ValueTree::fromXml (*xml));
            processor.recordPage ("Paste settings");
            return;
        }
    XP::showMessage (dialogs, "Paste", "The clipboard does not contain Internet Reverb Explorer settings.\nUse Edit > Copy Settings first.", XP::Icon::warning);
}

void InternetReverbExplorerEditor::addCurrentToFavorites()
{
    const int i = processor.presets.indexOf (processor.presets.getCurrentName());
    if (i < 0) { IRXDialogs::showSavePreset (dialogs, processor); return; }
    if (! processor.presets.getEntries().getReference (i).favorite) processor.presets.toggleFavorite (i);
    XP::showMessage (dialogs, "Add Favorite", "\"" + processor.presets.getCurrentName() + "\" is now in My Presets.", XP::Icon::info);
}

void InternetReverbExplorerEditor::presetContextMenu (int entry, juce::Point<int>)
{
    const auto& e = processor.presets.getEntries().getReference (entry);
    juce::PopupMenu m;
    m.addItem (1, "Open");
    m.addItem (2, "Remove from Favorites");
    m.addItem (3, "Rename...", ! e.factory);
    m.addItem (4, "Delete", ! e.factory);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&explorer), [this, entry] (int r) {
        auto& pm = processor.presets;
        if (r == 1) pm.load (entry);
        else if (r == 2) pm.toggleFavorite (entry);
        else if (r == 3)
            XP::showTextInput (dialogs, "Rename Preset", "New name:", pm.getEntries().getReference (entry).name,
                               [this, entry] (const juce::String& n) { processor.presets.renameUser (entry, n); });
        else if (r == 4) pm.deleteUser (entry);
    });
}

//==============================================================================
bool InternetReverbExplorerEditor::keyPressed (const juce::KeyPress& k)
{
    const auto mods = k.getModifiers();
    if (k == juce::KeyPress (juce::KeyPress::leftKey, juce::ModifierKeys::altModifier, 0)) { goBack(); return true; }
    if (k == juce::KeyPress (juce::KeyPress::rightKey, juce::ModifierKeys::altModifier, 0)) { goForward(); return true; }
    if (k.getKeyCode() == juce::KeyPress::F5Key) { refresh(); return true; }
    if (k.getKeyCode() == juce::KeyPress::escapeKey) { toggleStop(); return true; }
    if (mods.isCommandDown()) {
        switch (juce::CharacterFunctions::toLowerCase (k.getTextCharacter())) {
            case 'z': goBack(); return true;
            case 'y': goForward(); return true;
            case 'f': IRXDialogs::showSearch (dialogs, processor); return true;
            case 'h': historyB->triggerClick(); return true;
            case 'i': IRXDialogs::showFavorites (dialogs, processor); return true;
            case 'd': addCurrentToFavorites(); return true;
            case 's': IRXDialogs::showSavePreset (dialogs, processor); return true;
            default: break;
        }
    }
    return false;
}

//==============================================================================
juce::StringArray InternetReverbExplorerEditor::getMenuBarNames()
{
    return { "File", "Edit", "View", "Favorites", "Tools", "Help" };
}

juce::PopupMenu InternetReverbExplorerEditor::getMenuForIndex (int index, const juce::String&)
{
    juce::PopupMenu m;
    const int cur = processor.presets.indexOf (processor.presets.getCurrentName());
    const bool userPreset = cur >= 0 && ! processor.presets.getEntries().getReference (cur).factory;
    switch (index) {
        case 0:
            m.addItem (mNew, "New Window (Home)");
            m.addItem (mOpen, "Open Preset...");
            m.addItem (mSave, "Save Preset...", true, false);
            m.addItem (mSaveAs, "Save As (Export)...");
            m.addItem (mRename, "Rename Preset...", userPreset);
            m.addItem (mDelete, "Delete Preset", userPreset);
            m.addSeparator();
            m.addItem (mProperties, "Properties (Diagnostics)...");
            m.addSeparator();
            m.addItem (mClose, "Close");
            break;
        case 1:
            m.addItem (mUndo, "Undo (Back)\tCtrl+Z", processor.history.canGoBack());
            m.addItem (mRedo, "Redo (Forward)\tCtrl+Y", processor.history.canGoForward());
            m.addSeparator();
            m.addItem (mCopy, "Copy Settings");
            m.addItem (mPaste, "Paste Settings");
            m.addSeparator();
            m.addItem (mFind, "Find Preset...\tCtrl+F");
            break;
        case 2: {
            juce::PopupMenu sizes, go;
            for (int s : IRXUI::scalePercents) sizes.addItem (mScaleBase + s, juce::String (s) + " %", true, juce::roundToInt (currentScale * 100.0f) == s);
            go.addItem (mBack, "Back\tAlt+Left", processor.history.canGoBack());
            go.addItem (mForward, "Forward\tAlt+Right", processor.history.canGoForward());
            go.addItem (mHome, "Home Page");
            go.addSeparator();
            const auto labels = P::displayNames();
            for (int i = 0; i < 8; ++i)
                go.addItem (mGoBase + static_cast<int> (P::displayOrder[static_cast<size_t> (i)]), labels[i], true,
                            P::displayOrder[static_cast<size_t> (i)] == processor.getAlgorithm());
            m.addSubMenu ("Go To", go);
            m.addItem (mStop, "Stop\tEsc", true, processor.isStopped());
            m.addItem (mRefresh, "Refresh\tF5");
            m.addSeparator();
            m.addSubMenu ("Text Size", sizes);
            m.addItem (mVisualDb, "Visualizer: switch dB / linear");
            break;
        }
        case 3:
            m.addItem (mAddFav, "Add to Favorites...\tCtrl+D");
            m.addItem (mOrganize, "Organize Favorites...\tCtrl+I");
            m.addSeparator();
            for (int i : processor.presets.favorites()) m.addItem (mFavBase + i, processor.presets.getEntries().getReference (i).name);
            break;
        case 4:
            m.addItem (mSearch, "Search Presets...");
            m.addItem (mHistory, "History...\tCtrl+H");
            m.addSeparator();
            m.addItem (mOptions, "Internet Options...");
            break;
        case 5:
            m.addItem (mHelp, "Contents and Index");
            m.addSeparator();
            m.addItem (mAbout, "About Internet Reverb Explorer");
            break;
        default: break;
    }
    return m;
}

void InternetReverbExplorerEditor::menuItemSelected (int id, int)
{
    if (id >= mFavBase) { hide404(); processor.presets.load (id - mFavBase); return; }
    if (id >= mGoBase) { hide404(); processor.navigateTo (static_cast<irx::Algorithm> (id - mGoBase)); return; }
    if (id >= mScaleBase) { setUiScale (static_cast<float> (id - mScaleBase) * 0.01f); return; }
    const int cur = processor.presets.indexOf (processor.presets.getCurrentName());
    switch (id) {
        case mNew: case mHome: goHome(); break;
        case mOpen: importPreset(); break;
        case mSave: IRXDialogs::showSavePreset (dialogs, processor); break;
        case mSaveAs: exportPreset(); break;
        case mRename:
            if (cur >= 0) XP::showTextInput (dialogs, "Rename Preset", "New name:", processor.presets.getCurrentName(),
                                             [this, cur] (const juce::String& n) { processor.presets.renameUser (cur, n); });
            break;
        case mDelete:
            if (cur >= 0)
                XP::showMessage (dialogs, "Delete Preset", "Delete \"" + processor.presets.getCurrentName() + "\"?", XP::Icon::question,
                                 { "Yes", "No" }, [this, cur] (int r) { if (r == 0) processor.presets.deleteUser (cur); });
            break;
        case mProperties: case mOptions:
            IRXDialogs::showInternetOptions (dialogs, processor, [this] (float s) { setUiScale (s); }, currentScale);
            break;
        case mClose: titleBar.onClose(); break;
        case mUndo: case mBack: goBack(); break;
        case mRedo: case mForward: goForward(); break;
        case mCopy: copySettings(); break;
        case mPaste: pasteSettings(); break;
        case mFind: case mSearch: IRXDialogs::showSearch (dialogs, processor); break;
        case mStop: toggleStop(); break;
        case mRefresh: refresh(); break;
        case mVisualDb: visualizer->toggleScale(); break;
        case mAddFav: addCurrentToFavorites(); break;
        case mOrganize: IRXDialogs::showFavorites (dialogs, processor); break;
        case mHistory: historyB->triggerClick(); break;
        case mHelp: IRXDialogs::showHelp (dialogs); break;
        case mAbout: IRXDialogs::showAbout (dialogs); break;
        default: break;
    }
}
