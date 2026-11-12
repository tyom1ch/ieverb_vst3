#pragma once
#include <JuceHeader.h>

// Windows XP "Luna" (blue) look. All sizes are design units: one XP pixel at
// 96 DPI equals two design units (UI scale 100% = factor 0.5).
namespace XP
{
namespace C
{
const juce::Colour face        { 0xffece9d8 };   // dialog / window background
const juce::Colour faceLight   { 0xfff7f6f0 };
const juce::Colour faceDark    { 0xffd6d2c2 };
const juce::Colour shadow      { 0xffaca899 };
const juce::Colour groupLine   { 0xffd0d0bf };
const juce::Colour fieldBorder { 0xff7f9db9 };
const juce::Colour window      { 0xffffffff };
const juce::Colour text        { 0xff000000 };
const juce::Colour greyText    { 0xffaca899 };
const juce::Colour selection   { 0xff316ac5 };
const juce::Colour buttonEdge  { 0xff003c74 };
const juce::Colour hotOrange   { 0xffe5a535 };
const juce::Colour hotLight    { 0xffffe7a2 };
const juce::Colour focusBlue   { 0xff98b8ea };
const juce::Colour captionTop  { 0xff3d95ff };
const juce::Colour caption     { 0xff0a5cf2 };
const juce::Colour captionDark { 0xff0042d8 };
const juce::Colour frame       { 0xff0831d9 };
const juce::Colour checkMark   { 0xff1c3b8c };
const juce::Colour tooltip     { 0xffffffe1 };
}

juce::Font font (float size, bool bold = false);
inline juce::Font uiFont()   { return font (23.0f); }

// Paint helpers shared by widgets and dialogs.
void drawGroup (juce::Graphics&, juce::Rectangle<int> r, const juce::String& title, float titleSize = 25.0f);
void drawField (juce::Graphics&, juce::Rectangle<float> r, bool enabled = true);   // white sunken field, XP blue border
void drawButtonFace (juce::Graphics&, juce::Rectangle<float> r, bool hover, bool down, bool focused, bool enabled);
void drawDropButton (juce::Graphics&, juce::Rectangle<float> r, bool hover, bool down, bool enabled);
void drawArrow (juce::Graphics&, juce::Rectangle<float> r, int direction, juce::Colour); // 0 up, 1 right, 2 down, 3 left
void drawCaptionBar (juce::Graphics&, juce::Rectangle<float> r, bool roundedTop, float radius);
void drawCaptionButton (juce::Graphics&, juce::Rectangle<float> r, int kind, bool hover, bool down); // 0 min, 1 max, 2 close
void drawWindowFrame (juce::Graphics&, juce::Rectangle<float> r, float captionHeight, float border);
void drawProgress (juce::Graphics&, juce::Rectangle<float> r, float proportion);
// IE6 / XP explorer bar task-pane header (blue gradient, rounded top, chevron).
void drawExplorerHeader (juce::Graphics&, juce::Rectangle<float> r, const juce::String& title, bool collapsed, bool hover);
void drawEtchedLine (juce::Graphics&, int x, int y, int length, bool vertical);
void drawToolbarBackground (juce::Graphics&, juce::Rectangle<float> r);

// Embedded PNG by base name ("back" -> BinaryData::back_png). Cached by ImageCache.
juce::Image asset (const char* name);

class LookAndFeel final : public juce::LookAndFeel_V4
{
public:
    LookAndFeel();

    // Buttons and check boxes
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool hover, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool hover, bool down) override;
    juce::Font getTextButtonFont (juce::TextButton&, int) override { return uiFont(); }
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool hover, bool down) override;
    void drawTickBox (juce::Graphics&, juce::Component&, float x, float y, float w, float h,
                      bool ticked, bool enabled, bool hover, bool down) override;

    // Combo boxes and popup menus
    void drawComboBox (juce::Graphics&, int width, int height, bool down, int, int, int, int, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override { return uiFont(); }
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    juce::PopupMenu::Options getOptionsForComboBoxPopupMenu (juce::ComboBox&, juce::Label&) override;
    void drawPopupMenuBackground (juce::Graphics&, int width, int height) override;
    void drawPopupMenuItem (juce::Graphics&, const juce::Rectangle<int>& area, bool isSeparator, bool isActive,
                            bool isHighlighted, bool isTicked, bool hasSubMenu, const juce::String& text,
                            const juce::String& shortcutKeyText, const juce::Drawable* icon, const juce::Colour* textColour) override;
    juce::Font getPopupMenuFont() override { return font (22.0f); }
    void getIdealPopupMenuItemSize (const juce::String& text, bool isSeparator, int standardMenuItemHeight,
                                    int& idealWidth, int& idealHeight) override;
    int getPopupMenuBorderSize() override { return 3; }

    // Menu bar
    void drawMenuBarBackground (juce::Graphics&, int width, int height, bool isMouseOverBar, juce::MenuBarComponent&) override;
    void drawMenuBarItem (juce::Graphics&, int width, int height, int itemIndex, const juce::String& itemText,
                          bool isMouseOverItem, bool isMenuOpen, bool isMouseOverBar, juce::MenuBarComponent&) override;
    juce::Font getMenuBarFont (juce::MenuBarComponent&, int, const juce::String&) override { return font (24.0f); }
    int getMenuBarItemWidth (juce::MenuBarComponent&, int itemIndex, const juce::String& itemText) override;

    // Scroll bars (XP blue)
    bool areScrollbarButtonsVisible() override { return true; }
    int getDefaultScrollbarWidth() override { return 34; }
    int getScrollbarButtonSize (juce::ScrollBar&) override { return 34; }
    int getMinimumScrollbarThumbSize (juce::ScrollBar&) override { return 24; }
    void drawScrollbarButton (juce::Graphics&, juce::ScrollBar&, int width, int height, int direction,
                              bool isVertical, bool isMouseOver, bool isButtonDown) override;
    void drawScrollbar (juce::Graphics&, juce::ScrollBar&, int x, int y, int width, int height, bool isVertical,
                        int thumbStart, int thumbSize, bool isMouseOver, bool isMouseDown) override;

    // Text fields, labels, tooltips
    void fillTextEditorBackground (juce::Graphics&, int width, int height, juce::TextEditor&) override;
    void drawTextEditorOutline (juce::Graphics&, int width, int height, juce::TextEditor&) override;
    void drawLabel (juce::Graphics&, juce::Label&) override;
    juce::Rectangle<int> getTooltipBounds (const juce::String& tipText, juce::Point<int> screenPos, juce::Rectangle<int> parentArea) override;
    void drawTooltip (juce::Graphics&, const juce::String& text, int width, int height) override;

    // Linear sliders inside dialogs (XP trackbar)
    void drawLinearSlider (juce::Graphics&, int x, int y, int width, int height, float sliderPos, float minPos,
                           float maxPos, juce::Slider::SliderStyle, juce::Slider&) override;
    int getSliderThumbRadius (juce::Slider& s) override { return s.getProperties().getWithDefault ("thumbRadius", 12); }

    // Tabs (Internet Options)
    int getTabButtonBestWidth (juce::TabBarButton&, int tabDepth) override;
    void drawTabButton (juce::TabBarButton&, juce::Graphics&, bool isMouseOver, bool isMouseDown) override;
    void drawTabbedButtonBarBackground (juce::TabbedButtonBar&, juce::Graphics&) override {}
    void drawTabAreaBehindFrontButton (juce::TabbedButtonBar&, juce::Graphics&, int w, int h) override;
    juce::Font getTabButtonFont (juce::TabBarButton&, float) override { return font (22.0f); }
};
}
