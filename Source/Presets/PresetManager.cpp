#include "PresetManager.h"
#include "../Parameters.h"

namespace P = IRXParams;

PresetManager::PresetManager (juce::AudioProcessorValueTreeState& s) : apvts (s)
{
    const auto favFile = getFolder().getChildFile ("favorites.xml");
    if (auto xml = juce::XmlDocument::parse (favFile))
        for (auto* e : xml->getChildIterator())
            favoriteNames.addIfNotAlreadyThere (e->getStringAttribute ("name"));
    else if (! favFile.existsAsFile())
        favoriteNames = { "Dream Hall", "Vocal Plate", "Huge Space" };   // first run: the mockup's "My Presets"
    refresh();
}

juce::File PresetManager::getFolder()
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
        .getChildFile ("PTU Audio").getChildFile ("Internet Reverb Explorer").getChildFile ("Presets");
}

void PresetManager::refresh()
{
    entries.clearQuick();
    const auto& f = IRXPresets::factory();
    for (int i = 0; i < static_cast<int> (f.size()); ++i) {
        const auto& p = f[static_cast<size_t> (i)];
        Entry e;
        e.name = p.name; e.category = p.category; e.tags = p.tags; e.factory = true; e.factoryIndex = i;
        e.algorithm = p.algorithm;
        e.favorite = favoriteNames.contains (e.name);
        entries.add (e);
    }
    auto files = getFolder().findChildFiles (juce::File::findFiles, false, juce::String ("*") + extension);
    files.sort();
    for (const auto& file : files)
        if (auto xml = juce::XmlDocument::parse (file)) {
            Entry e;
            e.name = xml->getStringAttribute ("presetName", file.getFileNameWithoutExtension());
            e.category = xml->getStringAttribute ("category", "My Presets");
            e.tags = xml->getStringAttribute ("tags");
            e.factory = false; e.file = file;
            e.favorite = favoriteNames.contains (e.name);
            if (auto* alg = xml->getChildByAttribute ("id", P::algorithm))
                e.algorithm = juce::roundToInt (alg->getDoubleAttribute ("value", 1.0));
            entries.add (e);
        }
}

int PresetManager::indexOf (const juce::String& name) const
{
    for (int i = 0; i < entries.size(); ++i)
        if (entries.getReference (i).name == name) return i;
    return -1;
}

juce::Array<int> PresetManager::search (const juce::String& query) const
{
    juce::Array<int> result;
    const auto words = juce::StringArray::fromTokens (query.toLowerCase(), " ,;", "");
    for (int i = 0; i < entries.size(); ++i) {
        const auto& e = entries.getReference (i);
        const auto hay = (e.name + " " + e.category + " " + e.tags + " "
                          + irx::algorithmName (static_cast<irx::Algorithm> (e.algorithm))).toLowerCase();
        bool all = true;
        for (const auto& w : words) if (w.isNotEmpty() && ! hay.contains (w)) { all = false; break; }
        if (all) result.add (i);
    }
    return result;
}

juce::Array<int> PresetManager::favorites() const
{
    juce::Array<int> r;
    for (int i = 0; i < entries.size(); ++i) if (entries.getReference (i).favorite) r.add (i);
    return r;
}

juce::Array<int> PresetManager::userPresets() const
{
    juce::Array<int> r;
    for (int i = 0; i < entries.size(); ++i) if (! entries.getReference (i).factory) r.add (i);
    return r;
}

void PresetManager::setParam (const juce::String& id, float realValue)
{
    if (keepMixOnLoad && (id == P::mix || id == P::output)) return;
    if (auto* p = apvts.getParameter (id)) {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (realValue));
        p->endChangeGesture();
    }
}

void PresetManager::applyFactory (const IRXPresets::Factory& f)
{
    const juce::ScopedValueSetter<bool> quiet (suppressRecording != nullptr ? *suppressRecording : dummyFlag, true);
    setParam (P::algorithm, static_cast<float> (f.algorithm));
    setParam (P::decay, f.decay); setParam (P::predelay, f.predelay); setParam (P::size, f.size);
    setParam (P::diffusion, f.diffusion); setParam (P::damping, f.damping); setParam (P::width, f.width);
    setParam (P::mix, f.mix); setParam (P::lowcut, f.lowcut); setParam (P::highcut, f.highcut);
    setParam (P::early, f.early); setParam (P::late, f.late); setParam (P::modrate, f.modrate);
    setParam (P::moddepth, f.moddepth); setParam (P::feedback, f.feedback); setParam (P::shimmer, f.shimmer);
    setParam (P::pitch, f.pitch); setParam (P::stereomod, f.stereomod);
    setParam (P::modulation, f.modulation ? 1.0f : 0.0f); setParam (P::shimmeron, f.shimmeron ? 1.0f : 0.0f);
    setParam (P::reverse, f.reverse ? 1.0f : 0.0f); setParam (P::freeze, 0.0f);
    setParam (P::vintagemode, static_cast<float> (f.vintagemode)); setParam (P::modshape, static_cast<float> (f.modshape));
    setParam (P::grain, f.grain);
}

bool PresetManager::load (int index)
{
    if (! juce::isPositiveAndBelow (index, entries.size())) return false;
    const auto e = entries.getReference (index);
    if (e.factory) {
        applyFactory (IRXPresets::factory()[static_cast<size_t> (e.factoryIndex)]);
    } else {
        auto xml = juce::XmlDocument::parse (e.file);
        if (xml == nullptr) return false;
        applyTree (juce::ValueTree::fromXml (*xml));
    }
    currentName = e.name;
    if (onLoaded) onLoaded (e.name, e.algorithm);
    if (onChange) onChange();
    return true;
}

juce::ValueTree PresetManager::capture (const juce::String& name, const juce::String& category, const juce::String& tags) const
{
    juce::ValueTree t ("IRX_PRESET");
    t.setProperty ("presetName", name, nullptr);
    t.setProperty ("category", category, nullptr);
    t.setProperty ("tags", tags, nullptr);
    t.setProperty ("version", 1, nullptr);
    for (auto* param : apvts.processor.getParameters())
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (param)) {
            const auto id = r->getParameterID();
            if (id == P::bypass || id == P::freeze) continue;
            juce::ValueTree c ("PARAM");
            c.setProperty ("id", id, nullptr);
            c.setProperty ("value", r->convertFrom0to1 (r->getValue()), nullptr);
            t.addChild (c, -1, nullptr);
        }
    return t;
}

void PresetManager::applyTree (const juce::ValueTree& t)
{
    const juce::ScopedValueSetter<bool> quiet (suppressRecording != nullptr ? *suppressRecording : dummyFlag, true);
    for (const auto& c : t)
        if (c.hasType ("PARAM")) {
            const auto id = c.getProperty ("id").toString();
            if (id == P::bypass) continue;
            setParam (id, static_cast<float> (c.getProperty ("value")));
        }
}

juce::String PresetManager::sanitise (const juce::String& n)
{
    auto s = n.trim().removeCharacters ("\\/:*?\"<>|");
    return s.isEmpty() ? juce::String ("My Preset") : s.substring (0, 64);
}

bool PresetManager::saveUser (const juce::String& rawName, const juce::String& category, const juce::String& tags)
{
    const auto name = sanitise (rawName);
    auto folder = getFolder();
    if (! folder.createDirectory()) return false;
    auto xml = capture (name, category.isEmpty() ? juce::String ("My Presets") : category, tags).createXml();
    if (xml == nullptr || ! xml->writeTo (folder.getChildFile (name + extension))) return false;
    currentName = name;
    refresh();
    if (onChange) onChange();
    return true;
}

bool PresetManager::renameUser (int index, const juce::String& rawName)
{
    if (! juce::isPositiveAndBelow (index, entries.size())) return false;
    const auto e = entries.getReference (index);
    if (e.factory) return false;
    const auto name = sanitise (rawName);
    auto xml = juce::XmlDocument::parse (e.file);
    if (xml == nullptr) return false;
    xml->setAttribute ("presetName", name);
    const auto target = getFolder().getChildFile (name + extension);
    if (target != e.file && target.exists()) return false;
    if (! xml->writeTo (target)) return false;
    if (target != e.file) e.file.deleteFile();
    if (favoriteNames.contains (e.name)) { favoriteNames.removeString (e.name); favoriteNames.add (name); saveFavorites(); }
    if (currentName == e.name) currentName = name;
    refresh();
    if (onChange) onChange();
    return true;
}

bool PresetManager::deleteUser (int index)
{
    if (! juce::isPositiveAndBelow (index, entries.size())) return false;
    const auto e = entries.getReference (index);
    if (e.factory || ! e.file.deleteFile()) return false;
    favoriteNames.removeString (e.name);
    saveFavorites();
    refresh();
    if (onChange) onChange();
    return true;
}

void PresetManager::toggleFavorite (int index)
{
    if (! juce::isPositiveAndBelow (index, entries.size())) return;
    const auto name = entries.getReference (index).name;
    if (favoriteNames.contains (name)) favoriteNames.removeString (name);
    else favoriteNames.add (name);
    saveFavorites();
    refresh();
    if (onChange) onChange();
}

void PresetManager::saveFavorites() const
{
    juce::XmlElement root ("FAVORITES");
    for (const auto& n : favoriteNames) root.createNewChildElement ("FAV")->setAttribute ("name", n);
    getFolder().createDirectory();
    root.writeTo (getFolder().getChildFile ("favorites.xml"));
}

bool PresetManager::exportTo (const juce::File& file) const
{
    auto xml = capture (currentName, "My Presets", {}).createXml();
    return xml != nullptr && xml->writeTo (file);
}

bool PresetManager::importFrom (const juce::File& file)
{
    auto xml = juce::XmlDocument::parse (file);
    if (xml == nullptr || ! xml->hasTagName ("IRX_PRESET")) return false;
    applyTree (juce::ValueTree::fromXml (*xml));
    currentName = xml->getStringAttribute ("presetName", file.getFileNameWithoutExtension());
    if (onLoaded) onLoaded (currentName, static_cast<int> (apvts.getRawParameterValue (P::algorithm)->load()));
    if (onChange) onChange();
    return true;
}
