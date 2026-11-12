#pragma once
#include <JuceHeader.h>
#include "FactoryPresets.h"

// Factory presets + user presets (XML, *.irxp) in
// %APPDATA%\PTU Audio\Internet Reverb Explorer\Presets. Favorites are kept in
// favorites.xml next to them. Message thread only.
class PresetManager
{
public:
    struct Entry
    {
        juce::String name, category, tags;
        bool factory = true;
        int factoryIndex = -1;
        juce::File file;
        bool favorite = false;
        int algorithm = 1;
    };

    explicit PresetManager (juce::AudioProcessorValueTreeState&);

    static juce::File getFolder();
    static constexpr const char* extension = ".irxp";

    void refresh();
    const juce::Array<Entry>& getEntries() const noexcept { return entries; }
    int indexOf (const juce::String& name) const;
    juce::Array<int> search (const juce::String& query) const;   // name / category / tags
    juce::Array<int> favorites() const;
    juce::Array<int> userPresets() const;

    bool load (int index);
    bool saveUser (const juce::String& name, const juce::String& category, const juce::String& tags);
    bool renameUser (int index, const juce::String& newName);
    bool deleteUser (int index);
    void toggleFavorite (int index);
    bool exportTo (const juce::File&) const;
    bool importFrom (const juce::File&);

    juce::String getCurrentName() const { return currentName; }
    void setCurrentName (const juce::String& n) { currentName = n; }

    bool keepMixOnLoad = false;        // Internet Options > General > preset behaviour
    bool* suppressRecording = nullptr; // set while presets write parameters (no per-control history pages)
    std::function<void()> onChange;    // list or current preset changed
    std::function<void (const juce::String& name, int algorithm)> onLoaded; // for history / navigation

private:
    void applyFactory (const IRXPresets::Factory&);
    void applyTree (const juce::ValueTree&);
    juce::ValueTree capture (const juce::String& name, const juce::String& category, const juce::String& tags) const;
    void setParam (const juce::String& id, float realValue);
    void saveFavorites() const;
    static juce::String sanitise (const juce::String&);

    juce::AudioProcessorValueTreeState& apvts;
    juce::Array<Entry> entries;
    juce::StringArray favoriteNames;
    juce::String currentName { "Dream Hall" };
    bool dummyFlag = false;
};
