#pragma once
#include <JuceHeader.h>

// Browser-style history of complete parameter snapshots.
//  * Navigation (algorithm, preset, address bar) and finished UI edits push a page.
//  * Back / Forward step through the pages and restore their snapshot, which
//    makes them a parameter undo / redo as well.
//  * The History panel lists every page; clicking one jumps there.
// Message thread only.
class NavigationHistory
{
public:
    struct Page
    {
        juce::String url;      // reverb://hall
        juce::String title;    // "Dream Hall" or "Decay 4.50 s"
        juce::ValueTree state; // parameter snapshot
        juce::Time time;
        juce::String editKey;  // parameter id for edit pages (coalescing), empty for navigation
    };

    static constexpr int maxPages = 200;

    void push (Page page)
    {
        // Typing over a page discards the forward pages, like a browser.
        while (pages.size() > index + 1) pages.removeLast();
        // Coalesce repeated edits of the same control (within a few seconds) into one page.
        if (index >= 0 && page.editKey.isNotEmpty() && pages.getReference (index).editKey == page.editKey
            && (page.time - pages.getReference (index).time).inSeconds() < 4.0) {
            pages.getReference (index) = std::move (page);
            return;
        }
        pages.add (std::move (page));
        while (pages.size() > maxPages) pages.remove (0);
        index = pages.size() - 1;
    }

    bool canGoBack() const noexcept { return index > 0; }
    bool canGoForward() const noexcept { return index >= 0 && index < pages.size() - 1; }
    const Page* back() { return canGoBack() ? &pages.getReference (--index) : nullptr; }
    const Page* forward() { return canGoForward() ? &pages.getReference (++index) : nullptr; }
    const Page* jumpTo (int i) { if (! juce::isPositiveAndBelow (i, pages.size())) return nullptr; index = i; return &pages.getReference (i); }
    const Page* current() const { return juce::isPositiveAndBelow (index, pages.size()) ? &pages.getReference (index) : nullptr; }

    const juce::Array<Page>& getPages() const noexcept { return pages; }
    int getIndex() const noexcept { return index; }
    void clear() { pages.clear(); index = -1; }

    // Titles of the pages behind / ahead of the current one (for the Back/Forward drop-downs).
    juce::Array<int> backList (int maxItems = 12) const { juce::Array<int> r; for (int i = index - 1; i >= 0 && r.size() < maxItems; --i) r.add (i); return r; }
    juce::Array<int> forwardList (int maxItems = 12) const { juce::Array<int> r; for (int i = index + 1; i < pages.size() && r.size() < maxItems; ++i) r.add (i); return r; }

private:
    juce::Array<Page> pages;
    int index = -1;
};
