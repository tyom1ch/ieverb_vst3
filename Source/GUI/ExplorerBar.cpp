#include "ExplorerBar.h"

// Local coordinates: component origin = design (12, 386). Boxes as in the mockup.
namespace
{
constexpr int boxX = 10, boxW = 274, headerH = 38, rowH = 31;
constexpr int sitesY = 14, presetsY = 343, presetsBoxH = 152;
const juce::Colour pane (0xffd6dff7), paneBody (0xfff3f6fd), linkBlue (0xff1c2d8a), linkHot (0xff3a6cff);
}

ExplorerBar::ExplorerBar()
    : folder (XP::asset ("folder")), star (XP::asset ("star")), globe (XP::asset ("globe"))
{
}

void ExplorerBar::setSites (const juce::Array<Item>& items) { sites = items; repaint(); }
void ExplorerBar::setPresets (const juce::Array<Item>& items)
{
    presets = items;
    presetScroll = juce::jlimit (0, juce::jmax (0, presets.size() - 3), presetScroll);
    repaint();
}

juce::Rectangle<int> ExplorerBar::sitesHeader() const { return { boxX, sitesY, boxW, headerH }; }
juce::Rectangle<int> ExplorerBar::presetsHeader() const
{
    const int y = sitesCollapsed ? sitesY + headerH + 16 : presetsY;
    return { boxX, y, boxW, headerH };
}
juce::Rectangle<int> ExplorerBar::presetsBody() const
{
    const auto h = presetsHeader();
    return { boxX, h.getBottom(), boxW, presetsBoxH - headerH };
}

juce::Rectangle<int> ExplorerBar::rowRect (bool p, int index) const
{
    if (p) return { boxX + 8, presetsBody().getY() + 6 + (index - presetScroll) * rowH, boxW - 16, rowH };
    return { boxX + 8, sitesY + headerH + 10 + index * rowH, boxW - 16, rowH };
}

ExplorerBar::HitResult ExplorerBar::findHit (juce::Point<int> p) const
{
    if (sitesHeader().contains (p)) return { Hit::sitesHeader, -1 };
    if (presetsHeader().contains (p)) return { Hit::presetsHeader, -1 };
    if (! sitesCollapsed)
        for (int i = 0; i < sites.size(); ++i)
            if (rowRect (false, i).contains (p)) return { Hit::site, i };
    if (! presetsCollapsed && presetsBody().contains (p))
        for (int i = presetScroll; i < presets.size(); ++i)
            if (rowRect (true, i).contains (p)) return { Hit::preset, i };
    return {};
}

void ExplorerBar::paint (juce::Graphics& g)
{
    // Explorer bar background: soft blue gradient like the XP task pane.
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff7ba2e7), 0.0f, 0.0f, juce::Colour (0xff6375d6), 0.0f, static_cast<float> (getHeight()), false));
    g.fillAll();
    g.setGradientFill (juce::ColourGradient (pane, 0.0f, 0.0f, juce::Colour (0xffc6d3f7), 0.0f, static_cast<float> (getHeight()), false));
    g.fillRect (getLocalBounds().reduced (2, 0));

    const auto drawRows = [&] (const juce::Array<Item>& items, bool isPresets, juce::Rectangle<int> clip) {
        g.saveState();
        g.reduceClipRegion (clip);
        const auto& icon = isPresets ? folder : folder;
        for (int i = isPresets ? presetScroll : 0; i < items.size(); ++i) {
            const auto r = rowRect (isPresets, i);
            if (r.getY() > clip.getBottom()) break;
            const auto& item = items.getReference (i);
            const bool hot = hover.index == i && hover.kind == (isPresets ? Hit::preset : Hit::site);
            g.drawImage (icon, juce::Rectangle<float> (30.0f, 24.0f).withCentre ({ static_cast<float> (r.getX()) + 22.0f, static_cast<float> (r.getCentreY()) }), juce::RectanglePlacement::centred);
            const auto f = XP::font (24.0f);
            const auto textR = r.withTrimmedLeft (44);
            const int tw = static_cast<int> (juce::GlyphArrangement::getStringWidth (f, item.text)) + 8;
            if (item.selected) {
                g.setColour (XP::C::selection);
                g.fillRect (textR.withWidth (juce::jmin (tw, textR.getWidth())).reduced (0, 2));
            }
            g.setFont (f);
            g.setColour (item.selected ? juce::Colours::white : hot ? linkHot : linkBlue);
            g.drawText (item.text, textR.withTrimmedLeft (4), juce::Justification::centredLeft, true);
            if (hot && ! item.selected) g.fillRect (textR.getX() + 4, r.getBottom() - 6, juce::jmin (tw - 8, textR.getWidth() - 4), 2);
        }
        g.restoreState();
    };

    // Reverb Sites
    const auto sh = sitesHeader();
    XP::drawExplorerHeader (g, sh.toFloat(), "Reverb Sites", sitesCollapsed, hover.kind == Hit::sitesHeader);
    if (! sitesCollapsed) {
        const auto body = juce::Rectangle<int> (boxX, sh.getBottom(), boxW, 314 - headerH);
        g.setColour (paneBody); g.fillRect (body);
        g.setColour (juce::Colours::white); g.drawRect (body, 2);
        drawRows (sites, false, body);
    }

    // My Presets (favorites)
    const auto ph = presetsHeader();
    XP::drawExplorerHeader (g, ph.toFloat(), "     My Presets", presetsCollapsed, hover.kind == Hit::presetsHeader);
    g.drawImage (star, juce::Rectangle<float> (28.0f, 28.0f).withCentre ({ static_cast<float> (ph.getX()) + 22.0f, static_cast<float> (ph.getCentreY()) }), juce::RectanglePlacement::centred);
    if (! presetsCollapsed) {
        const auto body = presetsBody();
        g.setColour (paneBody); g.fillRect (body);
        g.setColour (juce::Colours::white); g.drawRect (body, 2);
        if (presets.isEmpty()) {
            g.setColour (linkBlue.withAlpha (0.7f));
            g.setFont (XP::font (20.0f));
            g.drawFittedText ("No favorites yet.\nFavorites > Add to Favorites", body.reduced (12), juce::Justification::centredLeft, 3);
        }
        drawRows (presets, true, body.reduced (2));
        if (presets.size() > 3) {
            g.setColour (linkBlue.withAlpha (0.6f));
            g.setFont (XP::font (17.0f));
            g.drawText (juce::String (presetScroll + 1) + "-" + juce::String (juce::jmin (presets.size(), presetScroll + 3)) + " / " + juce::String (presets.size()),
                        body.withTrimmedRight (8).withTrimmedBottom (2), juce::Justification::bottomRight);
        }
    }

    // Decorative globe at the bottom, as in the reference.
    const auto bottom = getLocalBounds().removeFromBottom (82);
    g.drawImage (globe, bottom.toFloat(), juce::RectanglePlacement::xMid | juce::RectanglePlacement::yBottom | juce::RectanglePlacement::fillDestination);
}

void ExplorerBar::mouseMove (const juce::MouseEvent& e)
{
    const auto h = findHit (e.getPosition());
    if (h.kind != hover.kind || h.index != hover.index) { hover = h; repaint(); }
    setMouseCursor (h.kind == Hit::none ? juce::MouseCursor::NormalCursor : juce::MouseCursor::PointingHandCursor);
}

void ExplorerBar::mouseExit (const juce::MouseEvent&) { hover = {}; repaint(); }

void ExplorerBar::mouseUp (const juce::MouseEvent& e)
{
    const auto h = findHit (e.getPosition());
    switch (h.kind) {
        case Hit::sitesHeader: sitesCollapsed = ! sitesCollapsed; break;
        case Hit::presetsHeader: presetsCollapsed = ! presetsCollapsed; break;
        case Hit::site: if (onSite) onSite (sites[h.index].id); break;
        case Hit::preset:
            if (e.mods.isPopupMenu()) { if (onPresetContext) onPresetContext (presets[h.index].id, e.getScreenPosition()); }
            else if (onPreset) onPreset (presets[h.index].id);
            break;
        case Hit::none: break;
    }
    repaint();
}

void ExplorerBar::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    if (! presetsBody().contains (e.getPosition())) return;
    presetScroll = juce::jlimit (0, juce::jmax (0, presets.size() - 3), presetScroll + (w.deltaY < 0 ? 1 : -1));
    repaint();
}
