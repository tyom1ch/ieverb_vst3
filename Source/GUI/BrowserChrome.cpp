#include "BrowserChrome.h"

namespace IE
{
//==============================================================================
TitleBar::TitleBar() : icon (XP::asset ("ie_title"))
{
    for (auto* b : { &minButton, &maxButton, &closeButton }) addAndMakeVisible (b);
    minButton.setTooltip ("Minimize (smallest UI scale)");
    maxButton.setTooltip ("Maximize (largest UI scale that fits)");
    closeButton.setTooltip ("Close");
    minButton.onClick = [this] { if (onMinimise) onMinimise(); };
    maxButton.onClick = [this] { if (onMaximise) onMaximise(); };
    closeButton.onClick = [this] { if (onClose) onClose(); };
}

void TitleBar::paint (juce::Graphics& g)
{
    XP::drawCaptionBar (g, getLocalBounds().toFloat(), true, 14.0f);
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    g.drawImage (icon, juce::Rectangle<float> (12.0f, 12.0f, 32.0f, 32.0f), juce::RectanglePlacement::centred);
    const auto text = juce::String::fromUTF8 ("Internet Reverb Explorer 6.0 \xe2\x80\x93 PTU Audio");
    const auto area = juce::Rectangle<int> (58, 2, getWidth() - 220, getHeight() - 4);
    g.setFont (XP::font (29.0f, true));
    g.setColour (juce::Colour (0xff0a1e6e));
    g.drawText (text, area.translated (2, 2), juce::Justification::centredLeft, true);
    g.setColour (juce::Colours::white);
    g.drawText (text, area, juce::Justification::centredLeft, true);
}

void TitleBar::resized()
{
    const int s = 38, y = (getHeight() - s) / 2 + 1;
    closeButton.setBounds (getWidth() - 14 - s, y, s, s);
    maxButton.setBounds (closeButton.getX() - 6 - s, y, s, s);
    minButton.setBounds (maxButton.getX() - 6 - s, y, s, s);
}

//==============================================================================
ToolButton::ToolButton (const juce::String& caption, juce::Image icon, Layout l, bool withDropDown)
    : juce::Button (caption), image (icon), layout (l), dropDown (withDropDown)
{
    if (image.isValid()) {
        disabledImage = image.createCopy();
        disabledImage.desaturate();
        disabledImage.multiplyAllAlphas (0.55f);
    }
    setTooltip (caption);
}

void ToolButton::mouseDown (const juce::MouseEvent& e)
{
    if (dropDown && e.x > getWidth() - 26 && onDropDown && isEnabled()) { onDropDown(); return; }
    juce::Button::mouseDown (e);
}

void ToolButton::paintButton (juce::Graphics& g, bool hover, bool down)
{
    auto r = getLocalBounds().toFloat().reduced (2.0f);
    const bool enabled = isEnabled();
    const bool pressed = (down || getToggleState()) && enabled;
    if (enabled && (hover || pressed)) {
        // IE6 hot-tracking: raised (hover) or sunken (pressed) rounded frame.
        g.setColour (pressed ? juce::Colour (0xffe0ddd0) : juce::Colours::white.withAlpha (0.5f));
        g.fillRoundedRectangle (r, 4.0f);
        g.setColour (pressed ? XP::C::shadow : juce::Colour (0xffcdc8b4));
        g.drawRoundedRectangle (r, 4.0f, 2.0f);
        if (dropDown) {
            g.setColour (juce::Colour (0xffcdc8b4));
            g.fillRect (r.getRight() - 26.0f, r.getY() + 6.0f, 2.0f, r.getHeight() - 12.0f);
        }
    }
    const auto& img = enabled ? image : disabledImage;
    const float shift = pressed ? 1.5f : 0.0f;
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    g.setFont (XP::font (24.0f));
    g.setColour (enabled ? XP::C::text : XP::C::greyText);
    auto content = r.withTrimmedRight (dropDown ? 26.0f : 0.0f);
    if (layout == Layout::side) {
        const auto icon = juce::Rectangle<float> (44.0f, 44.0f).withCentre ({ content.getX() + 30.0f, content.getCentreY() }).translated (shift, shift);
        g.drawImage (img, icon, juce::RectanglePlacement::centred);
        g.drawText (getButtonText(), content.withTrimmedLeft (58.0f).translated (shift, shift), juce::Justification::centredLeft, false);
    } else {
        const auto icon = juce::Rectangle<float> (44.0f, 44.0f).withCentre ({ content.getCentreX(), content.getY() + 30.0f }).translated (shift, shift);
        g.drawImage (img, icon, juce::RectanglePlacement::centred);
        g.drawText (getButtonText(), content.withTrimmedTop (52.0f).translated (shift, shift), juce::Justification::centred, false);
    }
    if (dropDown) {
        juce::Path tri;
        const float cx = r.getRight() - 13.0f, cy = r.getCentreY();
        tri.addTriangle (cx - 6.0f, cy - 3.0f, cx + 6.0f, cy - 3.0f, cx, cy + 4.0f);
        g.setColour (enabled ? XP::C::text : XP::C::greyText);
        g.fillPath (tri);
    }
}

//==============================================================================
Throbber::Throbber() : logo (XP::asset ("throbber"))
{
    setInterceptsMouseClicks (false, false);
}

void Throbber::setBusy (bool b)
{
    if (b == busy) return;
    busy = b;
    if (busy) startTimerHz (30); else { stopTimer(); phase = 0.0f; }
    repaint();
}

void Throbber::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colours::white);
    g.setColour (XP::C::shadow);
    g.drawRect (getLocalBounds().removeFromLeft (2));
    auto area = getLocalBounds().toFloat().reduced (10.0f, 4.0f);
    if (busy) {
        // IE6 throbber: the flag waves while a page loads (here: while algorithms crossfade).
        const float wave = std::sin (phase * 2.0f);
        area = area.translated (0.0f, 2.0f * wave);
        g.setColour (juce::Colour (0xff3d70d6).withAlpha (0.25f + 0.2f * std::abs (wave)));
        g.fillEllipse (area.expanded (4.0f));
    }
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    g.drawImage (logo, area, juce::RectanglePlacement::centred);
}

//==============================================================================
AddressBar::AddressBar() : ieIcon (XP::asset ("ie_small"))
{
    go.icon = XP::asset ("go");
    field.setFont (XP::font (24.0f));
    field.setIndents (44, 7);
    field.setColour (juce::TextEditor::outlineColourId, juce::Colours::transparentBlack);
    field.setColour (juce::TextEditor::focusedOutlineColourId, juce::Colours::transparentBlack);
    field.setSelectAllWhenFocused (true);
    field.onReturnKey = [this] { if (onGo) onGo (field.getText()); };
    field.setTooltip ("Type reverb://hall, reverb://plate ... or a preset name and press Enter");
    addAndMakeVisible (field);
    addAndMakeVisible (drop);
    addAndMakeVisible (go);
    addAndMakeVisible (links);
    go.setTooltip ("Go to the address in the Address bar");
    links.setTooltip ("Links: quick access to every reverb site and your favorites");
    go.onClick = [this] { if (onGo) onGo (field.getText()); };
    links.onClick = [this] { if (onLinks) onLinks (&links); };
    drop.onClick = [this] {
        if (! getSuggestions) return;
        juce::PopupMenu m;
        const auto list = getSuggestions();
        for (int i = 0; i < list.size(); ++i) m.addItem (i + 1, list[i]);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&field).withMinimumWidth (field.getWidth()),
                         [this, list] (int r) { if (r > 0) { setUrl (list[r - 1]); if (onGo) onGo (list[r - 1]); } });
    };
}

void AddressBar::setUrl (const juce::String& url)
{
    if (! field.hasKeyboardFocus (false)) field.setText (url, false);
}

void AddressBar::paint (juce::Graphics& g)
{
    g.setColour (XP::C::text);
    g.setFont (XP::font (24.0f));
    g.drawText ("Address:", 12, 0, 110, getHeight(), juce::Justification::centredLeft);
    const auto f = field.getBounds().toFloat();
    g.setColour (XP::C::fieldBorder);
    g.drawRect (f.getUnion (drop.getBounds().toFloat()).expanded (2.0f), 2.0f);
    XP::drawEtchedLine (g, links.getX() - 10, 6, getHeight() - 12, true);
}

void AddressBar::resized()
{
    field.setBounds (129, 4, 1121, getHeight() - 8);
    drop.setBounds (field.getRight(), 6, 34, getHeight() - 12);
    go.setBounds (1294, 2, 100, getHeight() - 4);
    links.setBounds (1414, 2, getWidth() - 1418, getHeight() - 4);
    field.toFront (false);
}

// The IE icon sits inside the address field.
void AddressBar::paintOverChildren (juce::Graphics& g)
{
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    const auto f = field.getBounds().toFloat();
    g.drawImage (ieIcon, juce::Rectangle<float> (30.0f, 30.0f).withCentre ({ f.getX() + 22.0f, f.getCentreY() }), juce::RectanglePlacement::centred);
}

void AddressBar::Go::paintButton (juce::Graphics& g, bool hover, bool down)
{
    auto r = getLocalBounds().toFloat().reduced (2.0f);
    if (hover || down) {
        g.setColour (down ? juce::Colour (0xffe0ddd0) : juce::Colours::white.withAlpha (0.5f));
        g.fillRoundedRectangle (r, 4.0f);
        g.setColour (XP::C::shadow); g.drawRoundedRectangle (r, 4.0f, 1.5f);
    }
    g.drawImage (icon, juce::Rectangle<float> (34.0f, 34.0f).withCentre ({ r.getX() + 24.0f, r.getCentreY() }), juce::RectanglePlacement::centred);
    g.setColour (XP::C::text);
    g.setFont (XP::font (24.0f));
    g.drawText ("Go", r.withTrimmedLeft (48.0f), juce::Justification::centredLeft);
}

void AddressBar::Links::paintButton (juce::Graphics& g, bool hover, bool down)
{
    auto r = getLocalBounds().toFloat().reduced (2.0f);
    if (hover || down) {
        g.setColour (down ? juce::Colour (0xffe0ddd0) : juce::Colours::white.withAlpha (0.5f));
        g.fillRoundedRectangle (r, 4.0f);
    }
    g.setColour (XP::C::text);
    g.setFont (XP::font (24.0f));
    g.drawText ("Links", r.withTrimmedLeft (14.0f), juce::Justification::centredLeft);
    g.setFont (XP::font (20.0f, true));
    g.drawText (juce::String::fromUTF8 ("\xc2\xbb"), r.withTrimmedRight (6.0f).withTrimmedBottom (r.getHeight() * 0.4f), juce::Justification::topRight);
}

//==============================================================================
StatusBar::StatusBar() : globe (XP::asset ("globe_small")) {}

void StatusBar::setTexts (const juce::String& s, const juce::String& d, const juce::String& c)
{
    if (s == statusText && d == decayText && c == cpuText) return;
    statusText = s; decayText = d; cpuText = c;
    repaint();
}

void StatusBar::paint (juce::Graphics& g)
{
    g.fillAll (XP::C::face);
    g.setColour (juce::Colours::white);
    g.fillRect (0, 0, getWidth(), 2);
    const int h = getHeight();
    const int panes[] { 884, 1066, 1246 };
    for (int x : panes) XP::drawEtchedLine (g, x, 8, h - 14, true);
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    g.drawImage (globe, juce::Rectangle<float> (12.0f, (static_cast<float> (h) - 30.0f) * 0.5f, 30.0f, 30.0f), juce::RectanglePlacement::centred);
    g.drawImage (globe, juce::Rectangle<float> (1262.0f, (static_cast<float> (h) - 30.0f) * 0.5f, 30.0f, 30.0f), juce::RectanglePlacement::centred);
    g.setColour (XP::C::text);
    g.setFont (XP::font (23.0f));
    g.drawText (statusText, 52, 0, 820, h, juce::Justification::centredLeft, true);
    g.drawText (decayText, 906, 0, 150, h, juce::Justification::centredLeft, true);
    g.drawText (cpuText, 1088, 0, 150, h, juce::Justification::centredLeft, true);
    g.drawText ("Internet", 1300, 0, 150, h, juce::Justification::centredLeft, true);
    // Size grip dots
    g.setColour (XP::C::shadow);
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j <= i; ++j)
            g.fillRect (getWidth() - 10 - j * 7, h - 10 - (i - j) * 7, 4, 4);
}
}
