#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Parameters.h"

namespace P = IRXParams;

namespace
{
constexpr std::array<const char*, 30> ids {
    P::algorithm, P::decay, P::predelay, P::size, P::diffusion, P::damping, P::width, P::mix, P::lowcut, P::highcut,
    P::early, P::late, P::modrate, P::moddepth, P::feedback, P::shimmer, P::pitch, P::stereomod, P::freeze, P::reverse,
    P::quality, P::output, P::modulation, P::shimmeron, P::vintagemode, P::modshape, P::grain, P::tailmode, P::freezefade, P::bypass
};
enum Ix { iAlgorithm, iDecay, iPredelay, iSize, iDiffusion, iDamping, iWidth, iMix, iLowcut, iHighcut, iEarly, iLate,
          iModrate, iModdepth, iFeedback, iShimmer, iPitch, iStereomod, iFreeze, iReverse, iQuality, iOutput, iModulation,
          iShimmeron, iVintagemode, iModshape, iGrain, iTailmode, iFreezefade, iBypass };

juce::File settingsFile() { return PresetManager::getFolder().getParentDirectory().getChildFile ("settings.xml"); }
}

InternetReverbExplorerProcessor::InternetReverbExplorerProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMETERS", P::createLayout())
{
    for (size_t i = 0; i < ids.size(); ++i) raw[i] = apvts.getRawParameterValue (ids[i]);
    presets.suppressRecording = &restoring;
    presets.onLoaded = [this] (const juce::String& name, int) { recordPage (name); };
    loadGlobalSettings();
    addListener (this);
    recordPage ("Home");
}

InternetReverbExplorerProcessor::~InternetReverbExplorerProcessor()
{
    removeListener (this);
}

irx::ChainSettings InternetReverbExplorerProcessor::readSettings() const
{
    const auto v = [this] (int i) { return raw[static_cast<size_t> (i)]->load(); };
    const auto choice = [&v] (int i, int max) { return juce::jlimit (0, max, juce::roundToInt (v (i))); };
    irx::ChainSettings s;
    s.algorithm = static_cast<irx::Algorithm> (choice (iAlgorithm, irx::numAlgorithms - 1));
    auto& e = s.engine;
    e.decay = v (iDecay);
    e.size = v (iSize) * 0.01f;
    e.diffusion = v (iDiffusion) * 0.01f;
    e.dampingHz = v (iDamping);
    e.early = v (iEarly) <= -59.9f ? 0.0f : juce::Decibels::decibelsToGain (v (iEarly));
    e.late = v (iLate) <= -59.9f ? 0.0f : juce::Decibels::decibelsToGain (v (iLate));
    e.modRate = v (iModrate);
    e.modDepth = v (iModdepth) * 0.01f;
    e.feedback = v (iFeedback) * 0.01f;
    e.shimmer = v (iShimmer) * 0.01f;
    e.pitch = std::round (v (iPitch));
    e.stereoMod = v (iStereomod) * 0.01f;
    e.grain = v (iGrain) * 0.01f;
    e.freeze = v (iFreeze) > 0.5f ? 1.0f : 0.0f;
    e.modulation = v (iModulation) > 0.5f;
    e.shimmerOn = v (iShimmeron) > 0.5f;
    e.modShape = static_cast<irx::LfoShape> (choice (iModshape, 2));
    e.quality = static_cast<irx::Quality> (choice (iQuality, 2));
    e.vintageMode = static_cast<irx::VintageMode> (choice (iVintagemode, 3));
    s.predelayMs = v (iPredelay);
    s.width = v (iWidth) * 0.01f;
    s.mix = v (iMix) * 0.01f;
    s.lowCutHz = v (iLowcut);
    s.highCutHz = v (iHighcut);
    s.outputDb = v (iOutput);
    s.reverse = v (iReverse) > 0.5f;
    s.bypass = v (iBypass) > 0.5f;
    s.spillover = choice (iTailmode, 1) == 0;
    s.stop = stopped.load();
    static constexpr float fades[] { 0.05f, 0.25f, 1.0f };
    s.freezeFadeSeconds = fades[choice (iFreezefade, 2)];
    return s;
}

void InternetReverbExplorerProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    rate.store (sampleRate);
    chain.setSettings (readSettings());
    chain.prepare (sampleRate, samplesPerBlock);
    setLatencySamples (0);
}

bool InternetReverbExplorerProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet(), out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    return in == out || (in == juce::AudioChannelSet::mono() && out == juce::AudioChannelSet::stereo());
}

void InternetReverbExplorerProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) { process (buffer, false); }
void InternetReverbExplorerProcessor::processBlockBypassed (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) { process (buffer, true); }

void InternetReverbExplorerProcessor::process (juce::AudioBuffer<float>& buffer, bool hostBypass)
{
    juce::ScopedNoDenormals noDenormals;
    const auto start = juce::Time::getHighResolutionTicks();
    const int n = buffer.getNumSamples();
    if (n == 0) return;
    lastBlock.store (n);
    const int inChannels = getTotalNumInputChannels(), outChannels = getTotalNumOutputChannels();
    // Mono in, stereo out: duplicate the input first.
    if (inChannels == 1 && outChannels == 2 && buffer.getNumChannels() > 1) buffer.copyFrom (1, 0, buffer, 0, 0, n);
    const int channels = juce::jmin (2, outChannels, buffer.getNumChannels());

    chain.setSettings (readSettings());
    chain.process (buffer.getArrayOfWritePointers(), channels, n, hostBypass);

    const double seconds = juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - start);
    const double budget = n / juce::jmax (1.0, rate.load());
    const float load = static_cast<float> (100.0 * seconds / budget);
    cpuLoad.store (cpuLoad.load() + 0.05f * (load - cpuLoad.load()));
}

double InternetReverbExplorerProcessor::getTailLengthSeconds() const
{
    const float d = raw[iDecay]->load();
    return juce::jmin (120.0, static_cast<double> (d) * (getAlgorithm() == irx::Algorithm::infinite ? 4.0 : 1.2) + 0.5);
}

//==============================================================================
irx::Algorithm InternetReverbExplorerProcessor::getAlgorithm() const
{
    return static_cast<irx::Algorithm> (juce::jlimit (0, irx::numAlgorithms - 1, juce::roundToInt (raw[iAlgorithm]->load())));
}

juce::String InternetReverbExplorerProcessor::currentUrl() const
{
    return juce::String ("reverb://") + irx::algorithmSlug (getAlgorithm());
}

juce::ValueTree InternetReverbExplorerProcessor::snapshot() const
{
    juce::ValueTree t ("SNAPSHOT");
    for (auto* param : getParameters())
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (param)) {
            if (r->getParameterID() == P::bypass) continue;
            t.setProperty (r->getParameterID(), r->getValue(), nullptr);
        }
    t.setProperty ("presetName", presets.getCurrentName(), nullptr);
    return t;
}

void InternetReverbExplorerProcessor::restoreSnapshot (const juce::ValueTree& t)
{
    const juce::ScopedValueSetter<bool> quiet (restoring, true);
    for (auto* param : getParameters())
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (param))
            if (t.hasProperty (r->getParameterID())) {
                const float v = static_cast<float> (t.getProperty (r->getParameterID()));
                if (std::abs (v - r->getValue()) > 1.0e-6f) {
                    r->beginChangeGesture();
                    r->setValueNotifyingHost (v);
                    r->endChangeGesture();
                }
            }
    presets.setCurrentName (t.getProperty ("presetName", presets.getCurrentName()).toString());
    if (presets.onChange) presets.onChange();
}

void InternetReverbExplorerProcessor::recordPage (const juce::String& title, const juce::String& editKey)
{
    NavigationHistory::Page page;
    page.url = currentUrl();
    page.title = title;
    page.state = snapshot();
    page.time = juce::Time::getCurrentTime();
    page.editKey = editKey;
    history.push (std::move (page));
}

void InternetReverbExplorerProcessor::navigateTo (irx::Algorithm a, bool record)
{
    if (auto* p = apvts.getParameter (P::algorithm)) {
        const juce::ScopedValueSetter<bool> quiet (restoring, true);
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (static_cast<float> (a)));
        p->endChangeGesture();
    }
    if (record) recordPage (irx::algorithmName (a));
}

void InternetReverbExplorerProcessor::refreshModulation()
{
    chain.requestReseed (static_cast<uint32_t> (random.nextInt()) | 1u);
}

void InternetReverbExplorerProcessor::audioProcessorParameterChangeGestureEnd (juce::AudioProcessor*, int index)
{
    if (restoring) return;
    auto* param = dynamic_cast<juce::RangedAudioParameter*> (getParameters()[index]);
    if (param == nullptr || param->getParameterID() == P::bypass) return;
    const juce::String key = param->getParameterID();
    const juce::String title = "Edit: " + param->getName (64) + " " + param->getCurrentValueAsText();
    juce::MessageManager::callAsync ([safe = juce::WeakReference<InternetReverbExplorerProcessor> (this), title, key] {
        if (auto* self = safe.get()) self->recordPage (title, key);
    });
}

//==============================================================================
int InternetReverbExplorerProcessor::getNumPrograms() { return static_cast<int> (IRXPresets::factory().size()); }

int InternetReverbExplorerProcessor::getCurrentProgram()
{
    const int i = presets.indexOf (presets.getCurrentName());
    return juce::isPositiveAndBelow (i, getNumPrograms()) ? i : 0;
}

void InternetReverbExplorerProcessor::setCurrentProgram (int index)
{
    if (! juce::isPositiveAndBelow (index, getNumPrograms())) return;
    juce::MessageManager::callAsync ([safe = juce::WeakReference<InternetReverbExplorerProcessor> (this), index] {
        if (auto* self = safe.get()) self->presets.load (index);
    });
}

const juce::String InternetReverbExplorerProcessor::getProgramName (int index)
{
    return juce::isPositiveAndBelow (index, getNumPrograms()) ? juce::String (IRXPresets::factory()[static_cast<size_t> (index)].name) : juce::String();
}

void InternetReverbExplorerProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty ("uiScale", getEditorScale(), nullptr);
    state.setProperty ("preset", presets.getCurrentName(), nullptr);
    state.setProperty ("homeAlgorithm", defaultAlgorithm, nullptr);
    state.setProperty ("keepMix", presets.keepMixOnLoad, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}

void InternetReverbExplorerProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType())) {
            auto t = juce::ValueTree::fromXml (*xml);
            setEditorScale (static_cast<float> (t.getProperty ("uiScale", getEditorScale())));
            presets.setCurrentName (t.getProperty ("preset", presets.getCurrentName()).toString());
            defaultAlgorithm = static_cast<int> (t.getProperty ("homeAlgorithm", defaultAlgorithm));
            presets.keepMixOnLoad = static_cast<bool> (t.getProperty ("keepMix", presets.keepMixOnLoad));
            {
                const juce::ScopedValueSetter<bool> quiet (restoring, true);
                apvts.replaceState (t);
            }
            // Restored projects start a fresh browsing session.
            juce::MessageManager::callAsync ([safe = juce::WeakReference<InternetReverbExplorerProcessor> (this)] {
                if (auto* self = safe.get()) { self->history.clear(); self->recordPage (self->presets.getCurrentName()); }
            });
        }
}

void InternetReverbExplorerProcessor::loadGlobalSettings()
{
    if (auto xml = juce::XmlDocument::parse (settingsFile())) {
        defaultAlgorithm = juce::jlimit (0, irx::numAlgorithms - 1, xml->getIntAttribute ("homeAlgorithm", 1));
        presets.keepMixOnLoad = xml->getBoolAttribute ("keepMix", false);
        editorScale.store (static_cast<float> (xml->getDoubleAttribute ("uiScale", 1.0)));
    }
}

void InternetReverbExplorerProcessor::saveGlobalSettings()
{
    juce::XmlElement x ("IRX_SETTINGS");
    x.setAttribute ("homeAlgorithm", defaultAlgorithm);
    x.setAttribute ("keepMix", presets.keepMixOnLoad);
    x.setAttribute ("uiScale", static_cast<double> (getEditorScale()));
    settingsFile().getParentDirectory().createDirectory();
    x.writeTo (settingsFile());
}

juce::AudioProcessorParameter* InternetReverbExplorerProcessor::getBypassParameter() const { return apvts.getParameter (P::bypass); }
juce::AudioProcessorEditor* InternetReverbExplorerProcessor::createEditor() { return new InternetReverbExplorerEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new InternetReverbExplorerProcessor(); }
