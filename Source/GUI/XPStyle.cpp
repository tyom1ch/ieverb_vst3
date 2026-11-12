#include "XPStyle.h"
#include "BinaryData.h"

namespace XP
{
juce::Font font (float size, bool bold)
{
    return juce::Font (juce::FontOptions ("Tahoma", size, bold ? juce::Font::bold : juce::Font::plain));
}

void drawGroup (juce::Graphics& g, juce::Rectangle<int> r, const juce::String& title, float titleSize)
{
    const auto f = font (titleSize);
    const float textW = juce::GlyphArrangement::getStringWidth (f, title) + 16.0f;
    const auto box = r.toFloat().withTrimmedTop (titleSize * 0.5f).reduced (1.0f);
    juce::Path outline;
    outline.addRoundedRectangle (box, 6.0f);
    g.saveState();
    g.excludeClipRegion (juce::Rectangle<float> (box.getX() + 10.0f, box.getY() - titleSize * 0.5f,
                                                 textW, titleSize).toNearestInt());
    g.setColour (C::groupLine);
    g.strokePath (outline, juce::PathStrokeType (2.0f));
    g.restoreState();
    g.setColour (C::text);
    g.setFont (f);
    g.drawText (title, juce::Rectangle<float> (box.getX() + 16.0f, static_cast<float> (r.getY()) - 2.0f,
                                               textW, titleSize + 4.0f), juce::Justification::centredLeft, false);
}

void drawField (juce::Graphics& g, juce::Rectangle<float> r, bool enabled)
{
    g.setColour (enabled ? C::window : C::face);
    g.fillRect (r);
    g.setColour (C::fieldBorder);
    g.drawRect (r, 2.0f);
}

void drawButtonFace (juce::Graphics& g, juce::Rectangle<float> r, bool hover, bool down, bool focused, bool enabled)
{
    r = r.reduced (1.0f);
    juce::ColourGradient fill (down ? juce::Colour (0xffe5e4dd) : juce::Colour (0xfffefefe), 0.0f, r.getY(),
                               down ? juce::Colour (0xfff0efea) : juce::Colour (0xffe3e1d7), 0.0f, r.getBottom(), false);
    if (! down) fill.addColour (0.85, juce::Colour (0xfff2f1ec));
    g.setGradientFill (fill);
    g.fillRoundedRectangle (r, 6.0f);

    if (enabled && (hover || focused) && ! down) {
        g.setColour (hover ? C::hotOrange : C::focusBlue);
        g.drawRoundedRectangle (r.reduced (2.5f), 4.0f, 3.0f);
        if (hover) { g.setColour (C::hotLight); g.drawLine (r.getX() + 5, r.getY() + 3.5f, r.getRight() - 5, r.getY() + 3.5f, 2.0f); }
    }
    g.setColour (enabled ? C::buttonEdge : juce::Colour (0xffc9c7ba));
    g.drawRoundedRectangle (r, 6.0f, 2.0f);
}

void drawArrow (juce::Graphics& g, juce::Rectangle<float> r, int direction, juce::Colour colour)
{
    const auto c = r.getCentre();
    const float s = std::min (r.getWidth(), r.getHeight()) * 0.22f;
    juce::Path p;
    p.startNewSubPath (-s, -s * 0.5f); p.lineTo (0.0f, s * 0.5f); p.lineTo (s, -s * 0.5f);
    const float angle = direction == 0 ? juce::MathConstants<float>::pi
                      : direction == 1 ? -juce::MathConstants<float>::halfPi
                      : direction == 3 ? juce::MathConstants<float>::halfPi : 0.0f;
    p.applyTransform (juce::AffineTransform::rotation (angle).translated (c.x, c.y));
    g.setColour (colour);
    g.strokePath (p, juce::PathStrokeType (s * 0.55f, juce::PathStrokeType::mitered, juce::PathStrokeType::square));
}

void drawDropButton (juce::Graphics& g, juce::Rectangle<float> r, bool hover, bool down, bool enabled)
{
    r = r.reduced (1.0f);
    const auto top = ! enabled ? juce::Colour (0xfff4f3ee) : down ? juce::Colour (0xff6e8ed3) : hover ? juce::Colour (0xffd2defc) : juce::Colour (0xffc1d3fb);
    const auto bottom = ! enabled ? juce::Colour (0xffe0ded3) : down ? juce::Colour (0xffa6bcf0) : hover ? juce::Colour (0xffb0c8fd) : juce::Colour (0xffa8c0f5);
    g.setGradientFill (juce::ColourGradient (top, 0.0f, r.getY(), bottom, 0.0f, r.getBottom(), false));
    g.fillRoundedRectangle (r, 4.0f);
    g.setColour (enabled ? juce::Colour (0xffb9cbf3) : juce::Colour (0xffd5d3c8));
    g.drawRoundedRectangle (r, 4.0f, 2.0f);
    drawArrow (g, r, 2, enabled ? juce::Colour (0xff4d6185) : C::greyText);
}

void drawCaptionBar (juce::Graphics& g, juce::Rectangle<float> r, bool roundedTop, float radius)
{
    juce::ColourGradient grad (C::captionTop, 0.0f, r.getY(), C::captionDark, 0.0f, r.getBottom(), false);
    grad.addColour (0.10, juce::Colour (0xff2a7fff));
    grad.addColour (0.22, C::caption);
    grad.addColour (0.72, juce::Colour (0xff0a5ef0));
    grad.addColour (0.88, juce::Colour (0xff0553e6));
    g.setGradientFill (grad);
    juce::Path p;
    p.addRoundedRectangle (r.getX(), r.getY(), r.getWidth(), r.getHeight(), radius, radius,
                           roundedTop, roundedTop, false, false);
    g.fillPath (p);
    g.setColour (juce::Colours::white.withAlpha (0.35f));
    g.drawLine (r.getX() + radius, r.getY() + 2.0f, r.getRight() - radius, r.getY() + 2.0f, 2.0f);
}

void drawCaptionButton (juce::Graphics& g, juce::Rectangle<float> r, int kind, bool hover, bool down)
{
    const bool close = kind == 2;
    auto base = close ? juce::Colour (0xffe0552f) : juce::Colour (0xff2f6ff7);
    if (hover) base = base.brighter (0.25f);
    if (down) base = base.darker (0.25f);
    juce::ColourGradient grad (base.brighter (0.55f), r.getX(), r.getY(), base.darker (0.15f), r.getRight(), r.getBottom(), false);
    grad.addColour (0.45, base);
    g.setGradientFill (grad);
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (juce::Colours::white);
    g.drawRoundedRectangle (r.reduced (1.0f), 6.0f, 2.2f);

    const auto c = r.reduced (r.getWidth() * 0.28f);
    if (kind == 0) {
        g.fillRect (juce::Rectangle<float> (c.getX(), c.getBottom() - 6.0f, c.getWidth() * 0.6f, 5.0f));
    } else if (kind == 1) {
        g.drawRect (c, 2.0f);
        g.fillRect (c.withHeight (5.0f));
    } else {
        juce::Path x;
        x.startNewSubPath (c.getTopLeft()); x.lineTo (c.getBottomRight());
        x.startNewSubPath (c.getTopRight()); x.lineTo (c.getBottomLeft());
        g.strokePath (x, juce::PathStrokeType (4.0f, juce::PathStrokeType::mitered, juce::PathStrokeType::square));
    }
}

void drawWindowFrame (juce::Graphics& g, juce::Rectangle<float> r, float captionHeight, float border)
{
    // Side and bottom borders of a Luna window; the caption is drawn separately.
    const auto body = r.withTrimmedTop (captionHeight);
    juce::ColourGradient side (juce::Colour (0xff0019cf), body.getX(), 0.0f, juce::Colour (0xff1c5ef7), body.getX() + border, 0.0f, false);
    g.setGradientFill (side);
    g.fillRect (body.withWidth (border));
    side = juce::ColourGradient (juce::Colour (0xff1c5ef7), body.getRight() - border, 0.0f, juce::Colour (0xff0019cf), body.getRight(), 0.0f, false);
    g.setGradientFill (side);
    g.fillRect (body.withTrimmedLeft (body.getWidth() - border));
    juce::ColourGradient bottom (juce::Colour (0xff1c5ef7), 0.0f, body.getBottom() - border, juce::Colour (0xff0019cf), 0.0f, body.getBottom(), false);
    g.setGradientFill (bottom);
    g.fillRect (body.withTrimmedTop (body.getHeight() - border));
}

void drawProgress (juce::Graphics& g, juce::Rectangle<float> r, float proportion)
{
    g.setColour (C::window);
    g.fillRoundedRectangle (r, 4.0f);
    g.setColour (juce::Colour (0xff686868));
    g.drawRoundedRectangle (r, 4.0f, 2.0f);
    auto inner = r.reduced (5.0f);
    const float block = 16.0f, gap = 4.0f;
    const int count = static_cast<int> ((inner.getWidth() * juce::jlimit (0.0f, 1.0f, proportion)) / (block + gap));
    for (int i = 0; i < count; ++i) {
        auto b = juce::Rectangle<float> (inner.getX() + static_cast<float> (i) * (block + gap), inner.getY(), block, inner.getHeight());
        juce::ColourGradient grad (juce::Colour (0xff2ac22a), 0.0f, b.getY(), juce::Colour (0xff1e9d1e), 0.0f, b.getBottom(), false);
        grad.addColour (0.35, juce::Colour (0xffa9eca9));
        g.setGradientFill (grad);
        g.fillRect (b);
    }
}

//==============================================================================
LookAndFeel::LookAndFeel()
{
    setDefaultSansSerifTypefaceName ("Tahoma");
    setColour (juce::ResizableWindow::backgroundColourId, C::face);
    setColour (juce::TextButton::buttonColourId, C::face);
    setColour (juce::TextButton::textColourOffId, C::text);
    setColour (juce::TextButton::textColourOnId, C::text);
    setColour (juce::ToggleButton::textColourId, C::text);
    setColour (juce::ComboBox::textColourId, C::text);
    setColour (juce::ComboBox::backgroundColourId, C::window);
    setColour (juce::Label::textColourId, C::text);
    setColour (juce::TextEditor::textColourId, C::text);
    setColour (juce::TextEditor::backgroundColourId, C::window);
    setColour (juce::TextEditor::highlightColourId, C::selection);
    setColour (juce::TextEditor::highlightedTextColourId, juce::Colours::white);
    setColour (juce::CaretComponent::caretColourId, C::text);
    setColour (juce::PopupMenu::backgroundColourId, C::window);
    setColour (juce::PopupMenu::textColourId, C::text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, C::selection);
    setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
    setColour (juce::ListBox::backgroundColourId, C::window);
    setColour (juce::ListBox::outlineColourId, C::fieldBorder);
    setColour (juce::TooltipWindow::textColourId, C::text);
    setColour (juce::Slider::textBoxTextColourId, C::text);
    setColour (juce::Slider::textBoxBackgroundColourId, C::window);
    setColour (juce::Slider::textBoxOutlineColourId, C::fieldBorder);
}

void LookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool hover, bool down)
{
    drawButtonFace (g, b.getLocalBounds().toFloat(), hover, down || b.getToggleState(),
                    b.hasKeyboardFocus (false), b.isEnabled());
}

void LookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool down)
{
    g.setFont (uiFont());
    g.setColour (b.isEnabled() ? C::text : C::greyText);
    auto r = b.getLocalBounds();
    if (down) r.translate (1, 1);
    g.drawText (b.getButtonText(), r, juce::Justification::centred, false);
}

void LookAndFeel::drawTickBox (juce::Graphics& g, juce::Component&, float x, float y, float w, float h,
                               bool ticked, bool enabled, bool hover, bool down)
{
    const auto r = juce::Rectangle<float> (x, y, w, h);
    juce::ColourGradient fill (down ? juce::Colour (0xffb0b0a7) : juce::Colour (0xffdcdcd7), r.getX(), r.getY(),
                               juce::Colours::white, r.getRight(), r.getBottom(), false);
    g.setGradientFill (fill);
    g.fillRect (r);
    if (hover && enabled) {
        g.setColour (juce::Colour (0xfffcc85a));
        g.drawRect (r.reduced (2.0f), 3.0f);
    }
    g.setColour (enabled ? juce::Colour (0xff1c5180) : C::greyText);
    g.drawRect (r, 2.0f);
    if (ticked) {
        const auto c = r.reduced (w * 0.2f);
        juce::Path tick;
        tick.startNewSubPath (c.getX(), c.getY() + c.getHeight() * 0.5f);
        tick.lineTo (c.getX() + c.getWidth() * 0.38f, c.getBottom() - c.getHeight() * 0.1f);
        tick.lineTo (c.getRight(), c.getY() + c.getHeight() * 0.05f);
        g.setColour (enabled ? C::checkMark : C::greyText);
        g.strokePath (tick, juce::PathStrokeType (w * 0.16f, juce::PathStrokeType::mitered, juce::PathStrokeType::square));
    }
}

void LookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool hover, bool down)
{
    const float box = 26.0f;
    const float y = (static_cast<float> (b.getHeight()) - box) * 0.5f;
    drawTickBox (g, b, 2.0f, y, box, box, b.getToggleState(), b.isEnabled(), hover, down);
    g.setFont (font (24.0f));
    g.setColour (b.isEnabled() ? b.findColour (juce::ToggleButton::textColourId) : C::greyText);
    g.drawText (b.getButtonText(), b.getLocalBounds().withTrimmedLeft (static_cast<int> (box) + 14),
                juce::Justification::centredLeft, true);
    if (b.hasKeyboardFocus (false)) {
        g.setColour (juce::Colours::grey);
        const float dash[] { 2.0f, 2.0f };
        const auto w = juce::GlyphArrangement::getStringWidth (font (24.0f), b.getButtonText());
        g.drawDashedLine (juce::Line<float> (box + 12, static_cast<float> (b.getHeight()) - 3, box + 16 + w, static_cast<float> (b.getHeight()) - 3), dash, 2);
    }
}

void LookAndFeel::drawComboBox (juce::Graphics& g, int width, int height, bool down, int, int, int, int, juce::ComboBox& box)
{
    const auto r = juce::Rectangle<float> (0, 0, static_cast<float> (width), static_cast<float> (height));
    drawField (g, r, box.isEnabled());
    const float bw = static_cast<float> (height) - 8.0f;
    drawDropButton (g, juce::Rectangle<float> (r.getRight() - bw - 3.0f, 3.0f, bw, r.getHeight() - 6.0f),
                    box.isMouseOver (true), down, box.isEnabled());
}

void LookAndFeel::positionComboBoxText (juce::ComboBox& box, juce::Label& label)
{
    const int left = box.getProperties().getWithDefault ("textIndent", 8);
    label.setBounds (left, 3, box.getWidth() - box.getHeight() - left, box.getHeight() - 6);
    label.setFont (getComboBoxFont (box));
    label.setColour (juce::Label::textColourId, box.isEnabled() ? C::text : C::greyText);
}

juce::PopupMenu::Options LookAndFeel::getOptionsForComboBoxPopupMenu (juce::ComboBox& box, juce::Label& label)
{
    return LookAndFeel_V4::getOptionsForComboBoxPopupMenu (box, label).withStandardItemHeight (34);
}

void LookAndFeel::drawPopupMenuBackground (juce::Graphics& g, int width, int height)
{
    g.fillAll (C::window);
    g.setColour (C::shadow);
    g.drawRect (0, 0, width, height, 2);
}

void LookAndFeel::getIdealPopupMenuItemSize (const juce::String& text, bool isSeparator, int, int& idealWidth, int& idealHeight)
{
    if (isSeparator) { idealWidth = 60; idealHeight = 14; return; }
    idealHeight = 36;
    idealWidth = static_cast<int> (juce::GlyphArrangement::getStringWidth (getPopupMenuFont(), text)) + 100;
}

void LookAndFeel::drawPopupMenuItem (juce::Graphics& g, const juce::Rectangle<int>& area, bool isSeparator, bool isActive,
                                     bool isHighlighted, bool isTicked, bool hasSubMenu, const juce::String& text,
                                     const juce::String& shortcutKeyText, const juce::Drawable* icon, const juce::Colour*)
{
    if (isSeparator) {
        g.setColour (C::shadow);
        g.fillRect (area.getX() + 4, area.getCentreY() - 1, area.getWidth() - 8, 2);
        return;
    }
    auto r = area;
    if (isHighlighted && isActive) { g.setColour (C::selection); g.fillRect (r); }
    const auto textColour = ! isActive ? C::greyText : isHighlighted ? juce::Colours::white : C::text;
    g.setColour (textColour);

    auto iconArea = r.removeFromLeft (40).toFloat();
    if (icon != nullptr) {
        icon->drawWithin (g, iconArea.reduced (6.0f), juce::RectanglePlacement::centred, isActive ? 1.0f : 0.5f);
    } else if (isTicked) {
        const auto c = iconArea.withSizeKeepingCentre (14.0f, 14.0f);
        juce::Path tick;
        tick.startNewSubPath (c.getX(), c.getCentreY());
        tick.lineTo (c.getX() + 5.0f, c.getBottom());
        tick.lineTo (c.getRight(), c.getY());
        g.strokePath (tick, juce::PathStrokeType (3.0f));
    }
    if (hasSubMenu) drawArrow (g, r.removeFromRight (34).toFloat(), 1, textColour);
    g.setFont (getPopupMenuFont());
    g.drawText (text, r.withTrimmedRight (8), juce::Justification::centredLeft, true);
    if (shortcutKeyText.isNotEmpty())
        g.drawText (shortcutKeyText, r.withTrimmedRight (12), juce::Justification::centredRight, true);
}

void LookAndFeel::drawMenuBarBackground (juce::Graphics& g, int width, int height, bool, juce::MenuBarComponent&)
{
    g.fillAll (C::face);
    g.setColour (juce::Colours::white);
    g.fillRect (0, height - 2, width, 2);
}

int LookAndFeel::getMenuBarItemWidth (juce::MenuBarComponent& bar, int index, const juce::String& text)
{
    return static_cast<int> (juce::GlyphArrangement::getStringWidth (getMenuBarFont (bar, index, text), text)) + 36;
}

void LookAndFeel::drawMenuBarItem (juce::Graphics& g, int width, int height, int index, const juce::String& text,
                                   bool isMouseOverItem, bool isMenuOpen, bool isMouseOverBar, juce::MenuBarComponent& bar)
{
    const bool active = isMenuOpen || (isMouseOverItem && isMouseOverBar);
    if (active) { g.setColour (C::selection); g.fillRect (0, 2, width, height - 4); }
    g.setColour (active ? juce::Colours::white : C::text);
    g.setFont (getMenuBarFont (bar, index, text));
    g.drawText (text, 0, 0, width, height, juce::Justification::centred, false);
}

void LookAndFeel::drawScrollbarButton (juce::Graphics& g, juce::ScrollBar&, int width, int height, int direction,
                                       bool, bool isMouseOver, bool isButtonDown)
{
    const auto r = juce::Rectangle<float> (0, 0, static_cast<float> (width), static_cast<float> (height)).reduced (1.0f);
    const auto top = isButtonDown ? juce::Colour (0xff6e8ed3) : isMouseOver ? juce::Colour (0xffd8e4fd) : juce::Colour (0xffc8d7fb);
    g.setGradientFill (juce::ColourGradient (top, r.getX(), r.getY(), juce::Colour (0xffb4c8f6), r.getRight(), r.getBottom(), false));
    g.fillRoundedRectangle (r, 4.0f);
    g.setColour (juce::Colours::white);
    g.drawRoundedRectangle (r, 4.0f, 2.0f);
    drawArrow (g, r, direction, juce::Colour (0xff4d6185));
}

void LookAndFeel::drawScrollbar (juce::Graphics& g, juce::ScrollBar&, int x, int y, int width, int height, bool isVertical,
                                 int thumbStart, int thumbSize, bool isMouseOver, bool isMouseDown)
{
    g.setColour (juce::Colour (0xfff4f3ee));
    g.fillRect (x, y, width, height);
    if (thumbSize <= 0) return;
    auto thumb = isVertical ? juce::Rectangle<float> (static_cast<float> (x) + 1.0f, static_cast<float> (thumbStart), static_cast<float> (width) - 2.0f, static_cast<float> (thumbSize))
                            : juce::Rectangle<float> (static_cast<float> (thumbStart), static_cast<float> (y) + 1.0f, static_cast<float> (thumbSize), static_cast<float> (height) - 2.0f);
    const auto base = isMouseDown ? juce::Colour (0xffa6bcf0) : isMouseOver ? juce::Colour (0xffd2defc) : juce::Colour (0xffc1d3fb);
    g.setGradientFill (juce::ColourGradient (base.brighter (0.1f), thumb.getX(), thumb.getY(),
                                             base.darker (0.05f), thumb.getRight(), thumb.getY(), false));
    g.fillRoundedRectangle (thumb, 4.0f);
    g.setColour (juce::Colours::white);
    g.drawRoundedRectangle (thumb.reduced (1.0f), 4.0f, 2.0f);
    // Grip lines in the middle of the thumb.
    g.setColour (juce::Colour (0xff8faeef));
    const auto c = thumb.getCentre();
    for (int i = -2; i <= 2; ++i) {
        if (isVertical) g.fillRect (c.x - 7.0f, c.y + static_cast<float> (i) * 4.0f - 1.0f, 14.0f, 2.0f);
        else            g.fillRect (c.x + static_cast<float> (i) * 4.0f - 1.0f, c.y - 7.0f, 2.0f, 14.0f);
    }
}

void LookAndFeel::fillTextEditorBackground (juce::Graphics& g, int width, int height, juce::TextEditor& e)
{
    g.setColour (e.isEnabled() ? C::window : C::face);
    g.fillRect (0, 0, width, height);
}

void LookAndFeel::drawTextEditorOutline (juce::Graphics& g, int width, int height, juce::TextEditor&)
{
    g.setColour (C::fieldBorder);
    g.drawRect (0, 0, width, height, 2);
}

void LookAndFeel::drawLabel (juce::Graphics& g, juce::Label& label)
{
    g.fillAll (label.findColour (juce::Label::backgroundColourId));
    if (! label.isBeingEdited()) {
        g.setColour (label.findColour (juce::Label::textColourId).withMultipliedAlpha (label.isEnabled() ? 1.0f : 0.5f));
        g.setFont (getLabelFont (label));
        g.drawText (label.getText(), label.getLocalBounds().reduced (label.getBorderSize().getLeft(), 0),
                    label.getJustificationType(), true);
    }
    if (label.getProperties()["xpField"]) {
        g.setColour (C::fieldBorder);
        g.drawRect (label.getLocalBounds(), 2);
    }
}

juce::Rectangle<int> LookAndFeel::getTooltipBounds (const juce::String& tipText, juce::Point<int> screenPos, juce::Rectangle<int> parentArea)
{
    // Tooltips live inside the scaled editor content, so sizes are design units.
    const auto f = font (21.0f);
    const int w = juce::jmin (760, static_cast<int> (juce::GlyphArrangement::getStringWidth (f, tipText)) + 22);
    const int h = 36;
    return juce::Rectangle<int> (screenPos.x > parentArea.getCentreX() ? screenPos.x - (w + 12) : screenPos.x + 24,
                                 screenPos.y > parentArea.getCentreY() ? screenPos.y - (h + 6) : screenPos.y + 6, w, h)
        .constrainedWithin (parentArea);
}

void LookAndFeel::drawTooltip (juce::Graphics& g, const juce::String& text, int width, int height)
{
    g.fillAll (C::tooltip);
    g.setColour (C::text);
    g.drawRect (0, 0, width, height, 1);
    g.setFont (font (21.0f));
    g.drawText (text, 10, 0, width - 14, height, juce::Justification::centredLeft, true);
}

void LookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int width, int height, float sliderPos, float,
                                    float, juce::Slider::SliderStyle, juce::Slider& s)
{
    // XP trackbar: sunken groove with a green-edged pointer.
    const float cy = static_cast<float> (y) + static_cast<float> (height) * 0.5f;
    const auto groove = juce::Rectangle<float> (static_cast<float> (x), cy - 4.0f, static_cast<float> (width), 8.0f);
    g.setColour (juce::Colour (0xfff4f3ee)); g.fillRect (groove);
    g.setColour (C::shadow); g.drawRect (groove, 2.0f);
    const auto thumb = juce::Rectangle<float> (22.0f, 40.0f).withCentre ({ sliderPos, cy });
    juce::Path p;
    p.addRoundedRectangle (thumb, 3.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colours::white, thumb.getX(), thumb.getY(),
                                             juce::Colour (0xffe6e3d6), thumb.getRight(), thumb.getBottom(), false));
    g.fillPath (p);
    g.setColour (s.isMouseOverOrDragging() ? C::hotOrange : juce::Colour (0xff21a121));
    g.drawRoundedRectangle (thumb.reduced (1.5f), 3.0f, 2.5f);
    g.setColour (juce::Colour (0xff708090));
    g.drawRoundedRectangle (thumb, 3.0f, 1.0f);
}

//==============================================================================
juce::Image asset (const char* name)
{
    const juce::String resource = juce::String (name) + "_png";
    int size = 0;
    if (const char* data = BinaryData::getNamedResource (resource.toRawUTF8(), size))
        return juce::ImageCache::getFromMemory (data, size);
    jassertfalse;
    return {};
}

void drawExplorerHeader (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& title, bool collapsed, bool hover)
{
    juce::Path p;
    p.addRoundedRectangle (r.getX(), r.getY(), r.getWidth(), r.getHeight(), 7.0f, 7.0f, true, true, false, false);
    juce::ColourGradient grad (juce::Colour (0xff3d70d6), r.getX(), 0.0f, juce::Colour (0xff1c48b8), r.getRight(), 0.0f, false);
    grad.addColour (0.5, juce::Colour (0xff2a5fcf));
    g.setGradientFill (grad);
    g.fillPath (p);
    g.setColour (hover ? juce::Colour (0xffd6e4ff) : juce::Colours::white);
    g.setFont (font (25.0f, true));
    g.drawText (title, r.withTrimmedLeft (16.0f).withTrimmedRight (40.0f), juce::Justification::centredLeft, true);
    // Double chevron in a round button.
    const auto c = juce::Rectangle<float> (24.0f, 24.0f).withCentre ({ r.getRight() - 22.0f, r.getCentreY() });
    g.setColour (juce::Colours::white.withAlpha (hover ? 0.95f : 0.8f));
    juce::Path chev;
    for (int i = 0; i < 2; ++i) {
        const float y = c.getCentreY() + (collapsed ? -5.0f : 5.0f) + static_cast<float> (i) * (collapsed ? 7.0f : -7.0f);
        chev.startNewSubPath (c.getCentreX() - 6.0f, y);
        chev.lineTo (c.getCentreX(), y + (collapsed ? 5.0f : -5.0f));
        chev.lineTo (c.getCentreX() + 6.0f, y);
    }
    g.strokePath (chev, juce::PathStrokeType (2.6f));
}

void drawEtchedLine (juce::Graphics& g, int x, int y, int length, bool vertical)
{
    g.setColour (C::shadow);
    if (vertical) g.fillRect (x, y, 2, length); else g.fillRect (x, y, length, 2);
    g.setColour (juce::Colours::white);
    if (vertical) g.fillRect (x + 2, y, 2, length); else g.fillRect (x, y + 2, length, 2);
}

void drawToolbarBackground (juce::Graphics& g, juce::Rectangle<float> r)
{
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff8f7f1), 0.0f, r.getY(), juce::Colour (0xffe3dfd0), 0.0f, r.getBottom(), false));
    g.fillRect (r);
}

int LookAndFeel::getTabButtonBestWidth (juce::TabBarButton& b, int)
{
    return static_cast<int> (juce::GlyphArrangement::getStringWidth (font (22.0f), b.getButtonText())) + 40;
}

void LookAndFeel::drawTabButton (juce::TabBarButton& b, juce::Graphics& g, bool hover, bool)
{
    const bool front = b.isFrontTab();
    auto r = b.getLocalBounds().toFloat();
    if (! front) r = r.withTrimmedTop (4.0f);
    juce::Path p;
    p.addRoundedRectangle (r.getX() + 1.0f, r.getY(), r.getWidth() - 2.0f, r.getHeight() + 4.0f, 4.0f, 4.0f, true, true, false, false);
    g.setGradientFill (juce::ColourGradient (juce::Colours::white, 0.0f, r.getY(), front ? juce::Colour (0xfffcfcfe) : juce::Colour (0xffecebe6), 0.0f, r.getBottom(), false));
    g.fillPath (p);
    g.setColour (C::fieldBorder);
    g.strokePath (p, juce::PathStrokeType (2.0f));
    if (front || hover) {
        g.setColour (front ? juce::Colour (0xffffc83c) : juce::Colour (0xfff8b33c));
        g.fillRoundedRectangle (r.getX() + 2.0f, r.getY(), r.getWidth() - 4.0f, 5.0f, 2.0f);
    }
    g.setColour (C::text);
    g.setFont (font (22.0f));
    g.drawText (b.getButtonText(), r.toNearestInt(), juce::Justification::centred, false);
}

void LookAndFeel::drawTabAreaBehindFrontButton (juce::TabbedButtonBar&, juce::Graphics& g, int w, int h)
{
    g.setColour (C::fieldBorder);
    g.fillRect (0, h - 2, w, 2);
}
}

