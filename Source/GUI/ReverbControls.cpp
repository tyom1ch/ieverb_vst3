#include "ReverbControls.h"

Knob::Knob()
{
    setSliderStyle (juce::Slider::RotaryVerticalDrag);
    setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    setVelocityBasedMode (false);
    setMouseDragSensitivity (220);
    setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
}

void Knob::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    const float size = std::min (b.getWidth(), b.getHeight());
    const auto centre = b.getCentre();
    const float radius = size * 0.5f - 12.0f;
    const auto params = getRotaryParameters();
    const float prop = static_cast<float> (valueToProportionOfLength (getValue()));
    const float angle = params.startAngleRadians + prop * (params.endAngleRadians - params.startAngleRadians);
    const bool enabled = isEnabled();

    // Dotted scale
    for (int i = 0; i <= 10; ++i) {
        const float a = params.startAngleRadians + static_cast<float> (i) / 10.0f * (params.endAngleRadians - params.startAngleRadians);
        const auto p = centre.getPointOnCircumference (radius + 8.0f, a);
        g.setColour (enabled ? juce::Colour (0xff23307a) : XP::C::greyText);
        g.fillEllipse (juce::Rectangle<float> (3.6f, 3.6f).withCentre (p));
    }
    const auto disc = juce::Rectangle<float> (radius * 2.0f, radius * 2.0f).withCentre (centre);
    g.setColour (juce::Colours::black.withAlpha (0.3f));
    g.fillEllipse (disc.translated (2.0f, 3.0f));
    juce::ColourGradient body (juce::Colour (0xfffdfdfd), disc.getX() + disc.getWidth() * 0.3f, disc.getY() + disc.getHeight() * 0.25f,
                               juce::Colour (0xff8f8f98), disc.getRight(), disc.getBottom(), true);
    body.addColour (0.55, juce::Colour (0xffd8d8dc));
    g.setGradientFill (body);
    g.fillEllipse (disc);
    g.setColour (juce::Colour (0xff3c3c44));
    g.drawEllipse (disc, 2.2f);
    g.setColour (juce::Colours::white.withAlpha (0.7f));
    g.drawEllipse (disc.reduced (3.0f), 1.2f);
    // Pointer
    const auto tip = centre.getPointOnCircumference (radius * 0.92f, angle);
    const auto base = centre.getPointOnCircumference (radius * 0.05f, angle);
    g.setColour (enabled ? juce::Colour (0xff101010) : XP::C::greyText);
    g.drawLine (juce::Line<float> (base, tip), 3.6f);
    if (isMouseOverOrDragging() && enabled) {
        g.setColour (XP::C::hotOrange.withAlpha (0.6f));
        g.drawEllipse (disc.expanded (2.0f), 2.0f);
    }
}

//==============================================================================
ValueBox::ValueBox (juce::Slider& s) : slider (s)
{
    setEditable (true, false, false);
    setJustificationType (juce::Justification::centred);
    setFont (XP::font (24.0f));
    setColour (juce::Label::backgroundColourId, juce::Colours::white);
    setColour (juce::Label::textColourId, XP::C::text);
    getProperties().set ("xpField", true);
    slider.addListener (this);
    refresh();
}

ValueBox::~ValueBox() { slider.removeListener (this); }

void ValueBox::refresh() { setText (slider.getTextFromValue (slider.getValue()), juce::dontSendNotification); }

void ValueBox::textWasEdited()
{
    auto t = getText().trim().replaceCharacter (',', '.');
    if (t.containsAnyOf ("0123456789")) {
        double v = slider.getValueFromText (t);
        // Accept "6 kHz" style input.
        if (t.containsIgnoreCase ("k") && v < 100.0) v *= 1000.0;
        slider.setValue (v, juce::sendNotificationSync);
    }
    refresh();
}

//==============================================================================
KnobPanel::KnobPanel()
{
    for (size_t i = 0; i < knobs.size(); ++i) {
        addAndMakeVisible (knobs[i]);
        values[i] = std::make_unique<ValueBox> (knobs[i]);
        addAndMakeVisible (*values[i]);
    }
}

void KnobPanel::paint (juce::Graphics& g)
{
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xffeef0f8), 0.0f, 0.0f, juce::Colour (0xffd5dbec), 0.0f, static_cast<float> (getHeight()), false));
    g.fillAll();
    g.setColour (juce::Colour (0xffa9b4d3));
    g.drawRect (getLocalBounds(), 2);
    g.setFont (XP::font (24.0f));
    for (size_t i = 0; i < knobs.size(); ++i) {
        g.setColour (knobs[i].isEnabled() ? XP::C::text : XP::C::greyText);
        g.drawText (names[i], knobs[i].getX() - 30, 6, knobs[i].getWidth() + 60, 34, juce::Justification::centred);
    }
}

void KnobPanel::resized()
{
    // Local coordinates: origin = design (310, 660).
    static constexpr std::array<int, 7> centres { 87, 225, 362, 498, 635, 774, 912 };
    for (size_t i = 0; i < knobs.size(); ++i) {
        knobs[i].setBounds (centres[i] - 50, 40, 100, 100);
        values[i]->setBounds (centres[i] - 45, 138, 90, 32);
    }
}

//==============================================================================
ReverbSidePanel::ReverbSidePanel()
{
    for (auto* c : { &algorithm, &quality, &context }) addAndMakeVisible (c);
    for (auto* t : { &modulation, &shimmer, &infinite, &reverse }) {
        t->setColour (juce::ToggleButton::textColourId, juce::Colours::white);
        addAndMakeVisible (t);
    }
    quality.addItemList ({ "Low", "Medium", "High" }, 1);
    help.setTooltip ("Help on the reverb parameters");
    addAndMakeVisible (help);
    modulation.setTooltip ("Modulate the delay lines (chorus-like movement, fewer resonances)");
    shimmer.setTooltip ("Add pitch-shifted shimmer to Hall, Infinite or Ambient");
    infinite.setTooltip ("Infinite: freeze the tail (lossless loop, new input muted)");
    reverse.setTooltip ("Reverse: play the reverb tail backwards in chunks");
    algorithm.setTooltip ("Reverb algorithm (same as the address bar)");
    quality.setTooltip ("Low: linear interpolation, fewer diffusers. High: cubic interpolation, full density");
}

void ReverbSidePanel::paint (juce::Graphics& g)
{
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3555b4), 0.0f, 0.0f, juce::Colour (0xff22398c), 0.0f, static_cast<float> (getHeight()), false));
    g.fillAll();
    g.setColour (juce::Colours::white);
    g.setFont (XP::font (24.0f));
    g.drawText ("Algorithm", 19, 22, 180, 32, juce::Justification::centredLeft);
    g.drawText ("Quality", 19, 103, 180, 32, juce::Justification::centredLeft);
    if (contextLabel.isNotEmpty() && context.isVisible())
        g.drawText (contextLabel, 19, 344, 200, 30, juce::Justification::centredLeft);
}

void ReverbSidePanel::resized()
{
    // Local coordinates: origin = design (1293, 386).
    help.setBounds (187, 10, 32, 32);
    algorithm.setBounds (19, 57, 190, 38);
    quality.setBounds (19, 138, 190, 38);
    const int x = 28, w = 200, h = 34;
    modulation.setBounds (x, 192, w, h);
    shimmer.setBounds (x, 231, w, h);
    infinite.setBounds (x, 269, w, h);
    reverse.setBounds (x, 308, w, h);
    context.setBounds (19, 378, 190, 36);
}
