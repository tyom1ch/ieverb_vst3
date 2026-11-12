#pragma once
#include <JuceHeader.h>
#include <atomic>
#include "DSP/ReverbChain.h"
#include "NavigationHistory.h"
#include "Presets/PresetManager.h"

class InternetReverbExplorerProcessor final : public juce::AudioProcessor,
                                               private juce::AudioProcessorListener
{
public:
    InternetReverbExplorerProcessor();
    ~InternetReverbExplorerProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    using juce::AudioProcessor::processBlock;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlockBypassed;
    void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    juce::AudioProcessorParameter* getBypassParameter() const override;

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override;

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState apvts;
    PresetManager presets { apvts };
    NavigationHistory history;

    // Browser actions --------------------------------------------------------
    irx::Algorithm getAlgorithm() const;
    void navigateTo (irx::Algorithm, bool recordPage = true);     // reverb://<slug>
    void recordPage (const juce::String& title, const juce::String& editKey = {});
    void restoreSnapshot (const juce::ValueTree&);
    juce::ValueTree snapshot() const;
    juce::String currentUrl() const;
    void refreshModulation();                                     // Refresh button
    void setStopped (bool s) noexcept { stopped.store (s); }      // Stop button
    bool isStopped() const noexcept { return stopped.load(); }
    bool isRestoring() const noexcept { return restoring; }

    // GUI / diagnostics (lock-free) ------------------------------------------
    irx::EnergyFifo& energyFifo() noexcept { return chain.energy; }
    float getCpuLoad() const noexcept { return cpuLoad.load(); }
    int getNanResets() const noexcept { return chain.nanResets.load(); }
    int getTransitions() const noexcept { return chain.transitions.load(); }
    bool isTransitioning() const noexcept { return chain.transitioning.load(); }
    int getActiveAlgorithm() const noexcept { return chain.activeAlgorithm.load(); }
    double getRate() const noexcept { return rate.load(); }
    int getBlockSize() const noexcept { return lastBlock.load(); }

    // Non-automatable settings (saved with the project, defaults remembered globally).
    float getEditorScale() const noexcept { return editorScale.load(); }
    void setEditorScale (float s) noexcept { editorScale.store (s); }
    int defaultAlgorithm = 1;   // "Home" page
    void saveGlobalSettings();

private:
    irx::ChainSettings readSettings() const;
    void process (juce::AudioBuffer<float>&, bool hostBypass);
    void audioProcessorParameterChanged (juce::AudioProcessor*, int, float) override {}
    void audioProcessorChanged (juce::AudioProcessor*, const juce::AudioProcessorListener::ChangeDetails&) override {}
    void audioProcessorParameterChangeGestureEnd (juce::AudioProcessor*, int parameterIndex) override;
    void loadGlobalSettings();

    irx::ReverbChain chain;
    std::atomic<bool> stopped { false };
    std::atomic<float> cpuLoad { 0.0f }, editorScale { 1.0f };
    std::atomic<double> rate { 44100.0 };
    std::atomic<int> lastBlock { 0 };
    std::array<std::atomic<float>*, 30> raw {};
    bool restoring = false;
    juce::Random random;

    JUCE_DECLARE_WEAK_REFERENCEABLE (InternetReverbExplorerProcessor)
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (InternetReverbExplorerProcessor)
};
