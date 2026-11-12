#include "Dialogs.h"
#include "../PluginProcessor.h"
#include "../Parameters.h"

namespace XP
{
void drawIcon (juce::Graphics& g, juce::Rectangle<float> r, Icon icon)
{
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    switch (icon) {
        case Icon::none: return;
        case Icon::ie: g.drawImage (asset ("ie_title"), r, juce::RectanglePlacement::centred); return;
        case Icon::warning: {
            juce::Path tri;
            tri.addTriangle (r.getCentreX(), r.getY() + 2.0f, r.getRight() - 2.0f, r.getBottom() - 4.0f, r.getX() + 2.0f, r.getBottom() - 4.0f);
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xffffef7a), r.getX(), r.getY(), juce::Colour (0xfff2b600), r.getX(), r.getBottom(), false));
            g.fillPath (tri);
            g.setColour (juce::Colour (0xff8a6400));
            g.strokePath (tri, juce::PathStrokeType (2.5f, juce::PathStrokeType::curved));
            g.setColour (juce::Colours::black);
            g.setFont (font (r.getHeight() * 0.62f, true));
            g.drawText ("!", r.withTrimmedTop (r.getHeight() * 0.2f), juce::Justification::centred);
            return;
        }
        case Icon::info: case Icon::error: case Icon::question: {
            const auto base = icon == Icon::error ? juce::Colour (0xffe0301e) : juce::Colour (0xff2d62d8);
            g.setGradientFill (juce::ColourGradient (base.brighter (0.6f), r.getX(), r.getY(), base.darker (0.3f), r.getRight(), r.getBottom(), false));
            g.fillEllipse (r.reduced (2.0f));
            g.setColour (juce::Colours::white);
            g.drawEllipse (r.reduced (3.0f), 2.5f);
            if (icon == Icon::error) {
                const auto c = r.reduced (r.getWidth() * 0.32f);
                juce::Path x;
                x.startNewSubPath (c.getTopLeft()); x.lineTo (c.getBottomRight());
                x.startNewSubPath (c.getTopRight()); x.lineTo (c.getBottomLeft());
                g.strokePath (x, juce::PathStrokeType (r.getWidth() * 0.1f));
            } else {
                g.setFont (font (r.getHeight() * 0.62f, true));
                g.drawText (icon == Icon::info ? "i" : "?", r, juce::Justification::centred);
            }
            return;
        }
    }
}

namespace
{
class MessageBody final : public juce::Component
{
public:
    MessageBody (const juce::String& t, Icon i, int w) : icon (i)
    {
        juce::AttributedString s;
        s.append (t, font (23.0f), C::text);
        layout.createLayout (s, static_cast<float> (w - 140));
        setSize (w, juce::jmax (110, static_cast<int> (layout.getHeight()) + 44));
    }
    void paint (juce::Graphics& g) override
    {
        drawIcon (g, { 26.0f, 22.0f, 64.0f, 64.0f }, icon);
        layout.draw (g, juce::Rectangle<float> (120.0f, 26.0f, static_cast<float> (getWidth() - 136), static_cast<float> (getHeight() - 30)));
    }
private:
    Icon icon;
    juce::TextLayout layout;
};

class InputBody final : public juce::Component
{
public:
    InputBody (const juce::String& p, const juce::String& initial) : prompt (p)
    {
        editor.setFont (font (23.0f));
        editor.setText (initial, false);
        editor.setSelectAllWhenFocused (true);
        editor.setIndents (8, 8);
        addAndMakeVisible (editor);
        setSize (720, 150);
    }
    void paint (juce::Graphics& g) override { g.setColour (C::text); g.setFont (font (23.0f)); g.drawText (prompt, 24, 14, getWidth() - 48, 34, juce::Justification::centredLeft); }
    void resized() override { editor.setBounds (24, 56, getWidth() - 48, 42); }
    juce::String prompt;
    juce::TextEditor editor;
};
}

//==============================================================================
DialogHost::DialogHost() { setVisible (false); }
DialogHost::~DialogHost() = default;

void DialogHost::show (std::unique_ptr<DialogWindow> w)
{
    if (current != nullptr) closeCurrent();
    current = std::move (w);
    current->host = this;
    addAndMakeVisible (*current);
    resized();
    setVisible (true);
    toFront (false);
    if (auto* b = current->getButton (0)) b->grabKeyboardFocus();
}

void DialogHost::closeCurrent()
{
    if (current == nullptr) return;
    auto* raw = current.release();
    raw->setVisible (false);
    setVisible (false);
    juce::MessageManager::callAsync ([raw] { delete raw; });
}

void DialogHost::resized()
{
    if (current != nullptr) current->setCentrePosition (getLocalBounds().getCentre());
}

void DialogHost::mouseDown (const juce::MouseEvent&) { if (current != nullptr) current->flash(); }

struct DialogWindow::Flasher final : public juce::Timer
{
    explicit Flasher (DialogWindow& w) : owner (w) {}
    void timerCallback() override { if (--owner.flashCount <= 0) stopTimer(); owner.repaint(); }
    DialogWindow& owner;
};

DialogWindow::DialogWindow (const juce::String& t, std::unique_ptr<juce::Component> b, const juce::StringArray& names, std::function<void (int)> result)
    : title (t), body (std::move (b)), onResult (std::move (result))
{
    flasher = std::make_unique<Flasher> (*this);
    addAndMakeVisible (*body);
    addAndMakeVisible (closeButton);
    closeButton.onClick = [this] { finish (escapeResult); };
    for (int i = 0; i < names.size(); ++i) {
        auto* btn = buttons.add (new juce::TextButton (names[i]));
        btn->onClick = [this, i] { finish (i); };
        addAndMakeVisible (btn);
    }
    setSize (juce::jmax (body->getWidth() + 2 * border, 480), captionHeight + body->getHeight() + (buttons.isEmpty() ? 16 : buttonRowHeight) + border);
}

DialogWindow::~DialogWindow() { flasher->stopTimer(); }

void DialogWindow::finish (int result)
{
    if (canClose && ! canClose (result)) return;
    auto cb = onResult;
    if (host != nullptr) host->closeCurrent();
    if (cb) cb (result);
}

void DialogWindow::flash() { flashCount = 6; flasher->startTimer (90); getLookAndFeel().playAlertSound(); }

void DialogWindow::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    g.setColour (juce::Colours::black.withAlpha (0.25f));
    g.fillRoundedRectangle (r.translated (6.0f, 6.0f).withTrimmedRight (6.0f).withTrimmedBottom (6.0f), 14.0f);
    g.setColour (C::face);
    g.fillRect (r.withTrimmedTop (static_cast<float> (captionHeight)));
    drawWindowFrame (g, r, static_cast<float> (captionHeight), static_cast<float> (border));
    const auto caption = r.withHeight (static_cast<float> (captionHeight));
    drawCaptionBar (g, caption, true, 14.0f);
    if ((flashCount & 1) == 1) { g.setColour (juce::Colours::white.withAlpha (0.35f)); g.fillRect (caption.withTrimmedTop (8.0f)); }
    g.setColour (juce::Colours::white);
    g.setFont (font (26.0f, true));
    g.drawText (title, caption.withTrimmedLeft (20.0f).withTrimmedRight (70.0f), juce::Justification::centredLeft, true);
}

void DialogWindow::resized()
{
    closeButton.setBounds (getWidth() - 48, 8, 38, 38);
    body->setBounds (border, captionHeight, getWidth() - 2 * border, body->getHeight());
    const int bw = 160, bh = 44, gap = 14;
    int x = getWidth() - border - 24 - (bw + gap) * buttons.size() + gap;
    if (buttons.size() == 1) x = (getWidth() - bw) / 2;
    for (auto* b : buttons) { b->setBounds (x, getHeight() - border - bh - 16, bw, bh); x += bw + gap; }
}

void DialogWindow::mouseDown (const juce::MouseEvent& e) { if (e.y < captionHeight) dragger.startDraggingComponent (this, e); }

void DialogWindow::mouseDrag (const juce::MouseEvent& e)
{
    if (e.mouseDownPosition.y >= captionHeight) return;
    dragger.dragComponent (this, e, nullptr);
    if (auto* p = getParentComponent()) setBounds (getBounds().constrainedWithin (p->getLocalBounds()));
}

void showMessage (DialogHost& host, const juce::String& title, const juce::String& text, Icon icon,
                  const juce::StringArray& buttons, std::function<void (int)> onResult)
{
    auto w = std::make_unique<DialogWindow> (title, std::make_unique<MessageBody> (text, icon, 740), buttons, std::move (onResult));
    w->escapeResult = buttons.size() - 1;
    host.show (std::move (w));
}

void showTextInput (DialogHost& host, const juce::String& title, const juce::String& prompt, const juce::String& initial,
                    std::function<void (const juce::String&)> onOk)
{
    auto body = std::make_unique<InputBody> (prompt, initial);
    auto* b = body.get();
    auto w = std::make_unique<DialogWindow> (title, std::move (body), juce::StringArray { "OK", "Cancel" },
        [b, onOk] (int r) { if (r == 0 && onOk && b->editor.getText().trim().isNotEmpty()) onOk (b->editor.getText().trim()); });
    w->escapeResult = 1;
    b->editor.onReturnKey = [win = w.get()] { win->finish (0); };
    host.show (std::move (w));
    b->editor.grabKeyboardFocus();
}
}

//==============================================================================
namespace IRXDialogs
{
namespace
{
using Proc = InternetReverbExplorerProcessor;

// Simple list model with a text per row and a double-click action.
class RowList final : public juce::ListBox, private juce::ListBoxModel
{
public:
    RowList() { setModel (this); setRowHeight (32); setOutlineThickness (2); }
    ~RowList() override { setModel (nullptr); }
    juce::StringArray rows;
    juce::Array<bool> bold;
    std::function<void (int)> onOpen;
    void set (const juce::StringArray& r, const juce::Array<bool>& b = {}) { rows = r; bold = b; updateContent(); repaint(); }
private:
    int getNumRows() override { return rows.size(); }
    void paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected) override
    {
        if (selected) g.fillAll (XP::C::selection);
        g.setColour (selected ? juce::Colours::white : XP::C::text);
        g.setFont (XP::font (22.0f, bold[row]));
        g.drawText (rows[row], 10, 0, w - 14, h, juce::Justification::centredLeft, true);
    }
    void listBoxItemDoubleClicked (int row, const juce::MouseEvent&) override { if (onOpen) onOpen (row); }
    void returnKeyPressed (int row) override { if (onOpen) onOpen (row); }
};

juce::String describe (const PresetManager::Entry& e)
{
    return (e.favorite ? juce::String::fromUTF8 ("\xe2\x98\x85 ") : juce::String ("    ")) + e.name + "   -   " + e.category
         + "  (" + irx::algorithmName (static_cast<irx::Algorithm> (e.algorithm)) + (e.factory ? ")" : ", user)");
}

class SearchBody final : public juce::Component
{
public:
    explicit SearchBody (Proc& p) : proc (p)
    {
        query.setFont (XP::font (23.0f));
        query.setIndents (8, 8);
        query.setTextToShowWhenEmpty ("Type a name, category or tag: vocal, dark, 80s, shimmer ...", XP::C::greyText);
        query.onTextChange = [this] { update(); };
        query.onReturnKey = [this] { if (! indices.isEmpty()) open (list.getSelectedRow() >= 0 ? list.getSelectedRow() : 0); };
        list.onOpen = [this] (int row) { open (row); };
        addAndMakeVisible (query);
        addAndMakeVisible (list);
        setSize (900, 520);
        update();
    }
    void paint (juce::Graphics& g) override
    {
        g.setColour (XP::C::text); g.setFont (XP::font (23.0f));
        g.drawText ("Search for presets:", 24, 10, 400, 32, juce::Justification::centredLeft);
        g.drawText (juce::String (indices.size()) + " found", getWidth() - 224, 10, 200, 32, juce::Justification::centredRight);
    }
    void resized() override { query.setBounds (24, 46, getWidth() - 48, 42); list.setBounds (24, 100, getWidth() - 48, getHeight() - 110); }
    void open (int row) { if (juce::isPositiveAndBelow (row, indices.size())) proc.presets.load (indices[row]); }
    int selected() const { return list.getSelectedRow(); }
private:
    void update()
    {
        indices = proc.presets.search (query.getText());
        juce::StringArray rows;
        for (int i : indices) rows.add (describe (proc.presets.getEntries().getReference (i)));
        list.set (rows);
        repaint();
    }
    Proc& proc;
    juce::TextEditor query;
    RowList list;
    juce::Array<int> indices;
};

class FavoritesBody final : public juce::Component
{
public:
    explicit FavoritesBody (Proc& p) : proc (p)
    {
        for (auto* b : { &openB, &addB, &removeB, &renameB, &deleteB }) addAndMakeVisible (b);
        addAndMakeVisible (list);
        list.onOpen = [this] (int row) { if (auto i = index (row); i >= 0) proc.presets.load (i); };
        openB.onClick = [this] { if (auto i = index (list.getSelectedRow()); i >= 0) proc.presets.load (i); };
        addB.onClick = [this] {
            const int i = proc.presets.indexOf (proc.presets.getCurrentName());
            if (i >= 0 && ! proc.presets.getEntries().getReference (i).favorite) proc.presets.toggleFavorite (i);
            update();
        };
        removeB.onClick = [this] { if (auto i = index (list.getSelectedRow()); i >= 0 && proc.presets.getEntries().getReference (i).favorite) proc.presets.toggleFavorite (i); update(); };
        renameB.onClick = [this] {
            const int i = index (list.getSelectedRow());
            if (i < 0) return;
            if (proc.presets.getEntries().getReference (i).factory) { status = "Factory presets cannot be renamed. Save a copy first."; repaint(); return; }
            renaming = i;
            nameEdit.setText (proc.presets.getEntries().getReference (i).name, false);
            nameEdit.setVisible (true); nameEdit.grabKeyboardFocus();
        };
        deleteB.onClick = [this] {
            const int i = index (list.getSelectedRow());
            if (i < 0) return;
            if (proc.presets.getEntries().getReference (i).factory) { status = "Factory presets cannot be deleted."; repaint(); return; }
            proc.presets.deleteUser (i);
            status = "Preset deleted.";
            update();
        };
        nameEdit.setFont (XP::font (23.0f));
        nameEdit.setIndents (6, 6);
        nameEdit.onReturnKey = [this] {
            if (renaming >= 0 && ! proc.presets.renameUser (renaming, nameEdit.getText())) status = "Rename failed (name in use?).";
            else status = "Renamed.";
            renaming = -1; nameEdit.setVisible (false); update();
        };
        nameEdit.onEscapeKey = [this] { renaming = -1; nameEdit.setVisible (false); };
        addChildComponent (nameEdit);
        setSize (900, 520);
        update();
    }
    void paint (juce::Graphics& g) override
    {
        g.setColour (XP::C::text); g.setFont (XP::font (22.0f));
        g.drawText (juce::String::fromUTF8 ("Favorites (\xe2\x98\x85) and your saved presets. Double-click to open."), 24, 8, getWidth() - 48, 30, juce::Justification::centredLeft);
        g.setColour (juce::Colour (0xff1c2d8a));
        g.drawText (status, 24, getHeight() - 36, getWidth() - 220, 30, juce::Justification::centredLeft);
    }
    void resized() override
    {
        list.setBounds (24, 44, getWidth() - 240, getHeight() - 90);
        int y = 44;
        for (auto* b : { &openB, &addB, &removeB, &renameB, &deleteB }) { b->setBounds (getWidth() - 200, y, 176, 42); y += 52; }
        nameEdit.setBounds (24, getHeight() - 40, getWidth() - 240, 36);
    }
private:
    int index (int row) const { return juce::isPositiveAndBelow (row, indices.size()) ? indices[row] : -1; }
    void update()
    {
        indices.clearQuick();
        for (int i : proc.presets.favorites()) indices.addIfNotAlreadyThere (i);
        for (int i : proc.presets.userPresets()) indices.addIfNotAlreadyThere (i);
        juce::StringArray rows;
        juce::Array<bool> bold;
        for (int i : indices) { rows.add (describe (proc.presets.getEntries().getReference (i))); bold.add (proc.presets.getEntries().getReference (i).name == proc.presets.getCurrentName()); }
        list.set (rows, bold);
        repaint();
    }
    Proc& proc;
    RowList list;
    juce::TextButton openB { "Open" }, addB { "Add current" }, removeB { "Remove" }, renameB { "Rename..." }, deleteB { "Delete" };
    juce::TextEditor nameEdit;
    juce::Array<int> indices;
    juce::String status;
    int renaming = -1;
};

class HistoryBody final : public juce::Component
{
public:
    HistoryBody (Proc& p, std::function<void (int)> jump) : proc (p), jumpTo (std::move (jump))
    {
        list.onOpen = [this] (int row) { const int page = proc.history.getPages().size() - 1 - row; if (jumpTo) jumpTo (page); refresh(); };
        addAndMakeVisible (list);
        setSize (900, 520);
        refresh();
    }
    void refresh()
    {
        juce::StringArray rows;
        juce::Array<bool> bold;
        const auto& pages = proc.history.getPages();
        for (int i = pages.size(); --i >= 0;) {
            const auto& pg = pages.getReference (i);
            rows.add (pg.time.formatted ("%H:%M:%S") + "    " + pg.title + "    " + pg.url);
            bold.add (i == proc.history.getIndex());
        }
        list.set (rows, bold);
    }
    void paint (juce::Graphics& g) override
    {
        g.setColour (XP::C::text); g.setFont (XP::font (22.0f));
        g.drawText ("Pages you visited (newest first). Double-click to go there; Back/Forward step through them.", 24, 8, getWidth() - 48, 30, juce::Justification::centredLeft);
    }
    void resized() override { list.setBounds (24, 44, getWidth() - 48, getHeight() - 54); }
private:
    Proc& proc;
    std::function<void (int)> jumpTo;
    RowList list;
};

class SaveBody final : public juce::Component
{
public:
    explicit SaveBody (const juce::String& name)
    {
        for (auto* e : { &nameEdit, &tagsEdit }) { e->setFont (XP::font (23.0f)); e->setIndents (8, 8); addAndMakeVisible (e); }
        nameEdit.setText (name, false);
        nameEdit.setSelectAllWhenFocused (true);
        for (auto* c = IRXPresets::categories(); *c != nullptr; ++c) category.addItem (*c, category.getNumItems() + 1);
        category.addItem ("My Presets", category.getNumItems() + 1);
        category.setSelectedId (category.getNumItems(), juce::dontSendNotification);
        addAndMakeVisible (category);
        tagsEdit.setTextToShowWhenEmpty ("tags: vocal bright long ...", XP::C::greyText);
        setSize (760, 230);
    }
    void paint (juce::Graphics& g) override
    {
        g.setColour (XP::C::text); g.setFont (XP::font (23.0f));
        g.drawText ("Name:", 24, 20, 140, 40, juce::Justification::centredLeft);
        g.drawText ("Category:", 24, 76, 140, 40, juce::Justification::centredLeft);
        g.drawText ("Tags:", 24, 132, 140, 40, juce::Justification::centredLeft);
    }
    void resized() override
    {
        nameEdit.setBounds (170, 20, getWidth() - 194, 40);
        category.setBounds (170, 76, 300, 40);
        tagsEdit.setBounds (170, 132, getWidth() - 194, 40);
    }
    juce::TextEditor nameEdit, tagsEdit;
    juce::ComboBox category;
};
}

void showSearch (XP::DialogHost& host, Proc& p)
{
    auto body = std::make_unique<SearchBody> (p);
    auto* b = body.get();
    auto w = std::make_unique<XP::DialogWindow> ("Search Presets", std::move (body), juce::StringArray { "Open", "Close" }, nullptr);
    w->escapeResult = 1;
    w->canClose = [b] (int r) { if (r == 0) { b->open (b->selected() >= 0 ? b->selected() : 0); } return true; };
    host.show (std::move (w));
}

void showFavorites (XP::DialogHost& host, Proc& p)
{
    host.show (std::make_unique<XP::DialogWindow> ("Organize Favorites", std::make_unique<FavoritesBody> (p), juce::StringArray { "Close" }, nullptr));
}

void showHistory (XP::DialogHost& host, Proc& p, std::function<void (int)> jumpTo)
{
    host.show (std::make_unique<XP::DialogWindow> ("History", std::make_unique<HistoryBody> (p, std::move (jumpTo)), juce::StringArray { "Close" }, nullptr));
}

void showSavePreset (XP::DialogHost& host, Proc& p)
{
    auto body = std::make_unique<SaveBody> (p.presets.getCurrentName());
    auto* b = body.get();
    auto* hostPtr = &host;
    auto w = std::make_unique<XP::DialogWindow> ("Save Preset", std::move (body), juce::StringArray { "Save", "Cancel" },
        [b, &p, hostPtr] (int r) {
            if (r != 0) return;
            const auto name = b->nameEdit.getText().trim();
            if (name.isEmpty()) return;
            if (! p.presets.saveUser (name, b->category.getText(), b->tagsEdit.getText().trim()))
                juce::MessageManager::callAsync ([hostPtr] {
                    XP::showMessage (*hostPtr, "Save Preset", "The preset could not be written to\n" + PresetManager::getFolder().getFullPathName(), XP::Icon::error);
                });
        });
    w->escapeResult = 1;
    host.show (std::move (w));
    b->nameEdit.grabKeyboardFocus();
}

void showHelp (XP::DialogHost& host)
{
    struct HelpBody final : public juce::Component
    {
        HelpBody()
        {
            text.setMultiLine (true);
            text.setReadOnly (true);
            text.setScrollbarsShown (true);
            text.setFont (XP::font (21.0f));
            text.setText (
                "MAIN CONTROLS\n"
                "Decay - reverb time (RT60) 0.1-60 s. Infinite stretches it x4.\n"
                "Pre-Delay - gap before the reverb starts, 0-500 ms.\n"
                "Size - scales every delay line: small rooms to huge spaces (0-200 %).\n"
                "Diffusion - echo density / smearing of the attack.\n"
                "Damping - high frequencies above this decay faster (500 Hz - 20 kHz).\n"
                "Width - stereo width of the reverb (0 = mono, 200 % = extra wide).\n"
                "Mix - dry/wet balance (equal power).\n\n"
                "SIDE PANEL\n"
                "Algorithm - Room, Hall, Plate, Vintage, Shimmer, Ambient, Infinite, Experimental.\n"
                "Quality - Low uses linear interpolation and fewer diffusers (lighter CPU).\n"
                "Modulation - moving delay lines (lusher, fewer metallic resonances).\n"
                "Shimmer - adds pitch-shifted feedback to Hall, Infinite and Ambient.\n"
                "Infinite - freezes the tail: the loop becomes lossless and new input is muted.\n"
                "Reverse - plays the tail backwards in chunks (chunk length follows Size).\n\n"
                "BROWSER\n"
                "Address bar - type reverb://hall, reverb://plate ... or a preset name, press Enter / Go.\n"
                "Back / Forward - step through pages you visited and through your edits (undo / redo).\n"
                "Stop - no new sound enters the reverb; the tail rings out. Click again to resume.\n"
                "Refresh - re-rolls the random modulation without touching other settings.\n"
                "Home - goes to the start page (Tools > Internet Options > General).\n"
                "Search / Favorites / History - find presets, manage favorites, revisit pages.\n"
                "Mail - export the current preset to a file you can send to someone.\n\n"
                "INTERNET OPTIONS (Tools menu)\n"
                "Reverb: early/late balance, damping, diffusion, feedback, low/high cut, output.\n"
                "Modulation: rate, depth, stereo modulation, shape, shimmer amount and interval.\n"
                "Advanced: freeze fade, bypass tail policy, quality, Vintage colour and grain, diagnostics.\n\n"
                "Feedback means: echo regeneration (Ambient), pitch feedback (Shimmer), loop feedback\n"
                "(Experimental). Controls that do nothing for the current algorithm are greyed out.", false);
            addAndMakeVisible (text);
            setSize (980, 600);
        }
        void resized() override { text.setBounds (getLocalBounds().reduced (18)); }
        juce::TextEditor text;
    };
    host.show (std::make_unique<XP::DialogWindow> ("Internet Reverb Explorer Help", std::make_unique<HelpBody>(), juce::StringArray { "OK" }, nullptr));
}

void showAbout (XP::DialogHost& host)
{
    struct AboutBody final : public juce::Component
    {
        AboutBody() { header = XP::asset ("header"); setSize (900, 400); }
        void paint (juce::Graphics& g) override
        {
            g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
            g.drawImage (header, juce::Rectangle<float> (0.0f, 0.0f, static_cast<float> (getWidth()), 140.0f), juce::RectanglePlacement::fillDestination);
            g.setColour (XP::C::text);
            g.setFont (XP::font (23.0f));
            g.drawFittedText ("Internet Reverb Explorer 6.0  (VST3 x64)\n"
                              "Version 6.0.0.2900.xpsp_sp2_reverb\n"
                              "PTU Audio\n\n"
                              "Eight reverb algorithms: Room, Hall, Plate, Vintage, Shimmer, Ambient, Infinite, Experimental.\n"
                              "Cipher strength: 128-bit floating point.\n"
                              "Update versions: none (it is 2002, broadband is a luxury).",
                              24, 160, getWidth() - 48, 230, juce::Justification::topLeft, 8);
        }
        juce::Image header;
    };
    host.show (std::make_unique<XP::DialogWindow> ("About Internet Reverb Explorer", std::make_unique<AboutBody>(), juce::StringArray { "OK" }, nullptr));
}
}

//==============================================================================
NotFoundPage::NotFoundPage() {}

juce::Rectangle<int> NotFoundPage::linkRect (int i) const
{
    return { 120 + (i % 4) * 230, 286 + (i / 4) * 38, 220, 34 };
}

void NotFoundPage::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colours::white);
    XP::drawIcon (g, { 34.0f, 30.0f, 60.0f, 60.0f }, XP::Icon::info);
    g.setColour (juce::Colour (0xff000000));
    g.setFont (XP::font (34.0f, true));
    g.drawText ("404 Space Not Found", 120, 30, getWidth() - 140, 44, juce::Justification::centredLeft);
    g.setFont (XP::font (22.0f));
    g.drawFittedText ("The reverb space you are looking for (" + address + ") might have been removed, had its name changed, "
                      "or is temporarily unavailable. Audio keeps playing with the current algorithm.",
                      120, 82, getWidth() - 160, 56, juce::Justification::topLeft, 2);
    g.setColour (juce::Colour (0xffc0c0c0));
    g.fillRect (120, 148, getWidth() - 160, 2);
    g.setColour (XP::C::text);
    g.setFont (XP::font (22.0f, true));
    g.drawText ("Please try the following:", 120, 160, 600, 30, juce::Justification::centredLeft);
    g.setFont (XP::font (22.0f));
    g.drawText (juce::String::fromUTF8 ("\xe2\x80\xa2  Make sure the address is spelled correctly, e.g. reverb://hall"), 140, 192, getWidth() - 180, 28, juce::Justification::centredLeft);
    g.drawText (juce::String::fromUTF8 ("\xe2\x80\xa2  Click the Back button to try another link, or open one of these spaces:"), 140, 222, getWidth() - 180, 28, juce::Justification::centredLeft);
    for (int i = 0; i < irx::numAlgorithms; ++i) {
        const auto r = linkRect (i);
        const auto url = juce::String ("reverb://") + irx::algorithmSlug (static_cast<irx::Algorithm> (i));
        g.setColour (i == hot ? juce::Colour (0xffff3300) : juce::Colour (0xff0000cc));
        g.drawText (url, r, juce::Justification::centredLeft);
        const int w = static_cast<int> (juce::GlyphArrangement::getStringWidth (XP::font (22.0f), url));
        g.fillRect (r.getX(), r.getBottom() - 6, w, 1);
    }
    g.setColour (XP::C::greyText);
    g.setFont (XP::font (19.0f));
    g.drawText ("HTTP 404 - Space not found\nInternet Reverb Explorer", 120, getHeight() - 70, 600, 56, juce::Justification::bottomLeft);
}

void NotFoundPage::mouseMove (const juce::MouseEvent& e)
{
    int h = -1;
    for (int i = 0; i < irx::numAlgorithms; ++i) if (linkRect (i).contains (e.getPosition())) h = i;
    if (h != hot) { hot = h; repaint(); }
    setMouseCursor (h >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
}

void NotFoundPage::mouseUp (const juce::MouseEvent& e)
{
    for (int i = 0; i < irx::numAlgorithms; ++i)
        if (linkRect (i).contains (e.getPosition()) && onLink)
            onLink (juce::String ("reverb://") + irx::algorithmSlug (static_cast<irx::Algorithm> (i)));
}
