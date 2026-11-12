#include "InternetOptions.h"
#include "Layout.h"
#include "../PluginProcessor.h"
#include "../Parameters.h"

namespace P = IRXParams;

namespace IRXDialogs
{
namespace
{
using Proc = InternetReverbExplorerProcessor;
using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
using BA = juce::AudioProcessorValueTreeState::ButtonAttachment;
using CA = juce::AudioProcessorValueTreeState::ComboBoxAttachment;

// A page of label + control rows inside a group box.
class Page : public juce::Component
{
public:
    explicit Page (const juce::String& g) : group (g) {}

    juce::Slider& slider (Proc& p, const char* id, const juce::String& label)
    {
        auto s = std::make_unique<juce::Slider> (juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight);
        s->setTextBoxStyle (juce::Slider::TextBoxRight, false, 130, 36);
        attachments.push_back (std::make_shared<SA> (p.apvts, id, *s));
        auto& ref = *s;
        add (label, std::move (s), id);
        return ref;
    }
    juce::ComboBox& combo (Proc& p, const char* id, const juce::String& label)
    {
        auto c = std::make_unique<juce::ComboBox>();
        if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (p.apvts.getParameter (id))) c->addItemList (choice->choices, 1);
        attachments.push_back (std::make_shared<CA> (p.apvts, id, *c));
        auto& ref = *c;
        add (label, std::move (c), id);
        return ref;
    }
    juce::ToggleButton& toggle (Proc& p, const char* id, const juce::String& label)
    {
        auto t = std::make_unique<juce::ToggleButton> (label);
        attachments.push_back (std::make_shared<BA> (p.apvts, id, *t));
        auto& ref = *t;
        add ({}, std::move (t), id);
        return ref;
    }
    template <typename C> C& custom (const juce::String& label, std::unique_ptr<C> c)
    {
        auto& ref = *c;
        add (label, std::move (c), {});
        return ref;
    }

    // Grey out controls that do nothing for the current algorithm.
    void updateRelevance (irx::Algorithm a)
    {
        for (auto& r : rows)
            if (r.id.isNotEmpty()) {
                const bool on = P::isRelevant (a, r.id);
                r.control->setEnabled (on);
                if (r.label) r.label->setEnabled (on);
                if (auto* tc = dynamic_cast<juce::SettableTooltipClient*> (r.control.get()))
                    tc->setTooltip (on ? juce::String() : P::irrelevantReason (a, r.id));
            }
    }

    void paint (juce::Graphics& g) override { XP::drawGroup (g, getLocalBounds().reduced (16, 10), group, 23.0f); }
    void resized() override
    {
        int y = 54;
        for (auto& r : rows) {
            const int h = r.control->getProperties().getWithDefault ("rowHeight", 38);
            if (r.label) r.label->setBounds (40, y, 300, 38);
            r.control->setBounds (r.label ? 350 : 40, y, getWidth() - (r.label ? 390 : 80), h);
            y += h + 12;
        }
    }

private:
    void add (const juce::String& label, std::unique_ptr<juce::Component> c, const juce::String& id)
    {
        Row r;
        if (label.isNotEmpty()) {
            r.label = std::make_unique<juce::Label> (juce::String(), label);
            r.label->setFont (XP::font (22.0f));
            addAndMakeVisible (*r.label);
        }
        addAndMakeVisible (*c);
        r.control = std::move (c);
        r.id = id;
        rows.push_back (std::move (r));
    }
    struct Row { std::unique_ptr<juce::Label> label; std::unique_ptr<juce::Component> control; juce::String id; };
    juce::String group;
    std::vector<std::shared_ptr<void>> attachments;
    std::vector<Row> rows;
public:
    ~Page() override { attachments.clear(); }   // rows are destroyed first otherwise: detach before the controls die
};

class Diagnostics final : public juce::Component, private juce::Timer
{
public:
    explicit Diagnostics (Proc& p) : proc (p) { startTimerHz (4); setSize (100, 150); }
    void timerCallback() override { repaint(); }
    void paint (juce::Graphics& g) override
    {
        g.setColour (juce::Colours::white); g.fillRect (getLocalBounds());
        g.setColour (XP::C::fieldBorder); g.drawRect (getLocalBounds(), 2);
        g.setColour (XP::C::text); g.setFont (XP::font (19.0f));
        const juce::String lines =
            "Sample rate: " + juce::String (proc.getRate(), 0) + " Hz     Host block: " + juce::String (proc.getBlockSize()) + " samples     Latency: 0\n"
            "Active engine: " + irx::algorithmName (static_cast<irx::Algorithm> (proc.getActiveAlgorithm()))
            + (proc.isTransitioning() ? "  (crossfading)" : "") + "     Algorithm switches: " + juce::String (proc.getTransitions()) + "\n"
            "Measured DSP load: " + juce::String (proc.getCpuLoad(), 1) + " % of the audio budget\n"
            "Safety resets (non-finite output caught): " + juce::String (proc.getNanResets());
        g.drawFittedText (lines, getLocalBounds().reduced (10, 6), juce::Justification::topLeft, 5);
    }
private:
    Proc& proc;
};

class OptionsBody final : public juce::Component, private juce::Timer
{
public:
    OptionsBody (Proc& p, std::function<void (float)> setScaleFn, float currentScale)
        : proc (p), setScale (std::move (setScaleFn)), tabs (juce::TabbedButtonBar::TabsAtTop)
    {
        // General
        auto general = std::make_unique<Page> ("Home page and appearance");
        auto home = std::make_unique<juce::ComboBox>();
        for (int i = 0; i < 8; ++i) home->addItem (juce::String ("reverb://") + irx::algorithmSlug (static_cast<irx::Algorithm> (i)), i + 1);
        home->setSelectedId (proc.defaultAlgorithm + 1, juce::dontSendNotification);
        homeBox = &general->custom ("Home page:", std::move (home));
        auto scale = std::make_unique<juce::ComboBox>();
        for (int s : IRXUI::scalePercents) scale->addItem (juce::String (s) + " %", s);
        scale->setSelectedId (juce::roundToInt (currentScale * 100.0f), juce::dontSendNotification);
        scaleBox = &general->custom ("Text size (GUI scale):", std::move (scale));
        general->combo (proc, P::quality, "Quality:");
        auto keep = std::make_unique<juce::ToggleButton> ("Keep Mix and Output when loading presets");
        keep->setToggleState (proc.presets.keepMixOnLoad, juce::dontSendNotification);
        keepBox = &general->custom ({}, std::move (keep));
        add ("General", std::move (general));

        // Reverb
        auto reverb = std::make_unique<Page> ("Reverb");
        reverb->slider (proc, P::early, "Early reflections:");
        reverb->slider (proc, P::late, "Late reflections:");
        reverb->slider (proc, P::damping, "Damping:");
        reverb->slider (proc, P::diffusion, "Diffusion:");
        reverb->slider (proc, P::feedback, "Feedback:");
        reverb->slider (proc, P::lowcut, "Low cut:");
        reverb->slider (proc, P::highcut, "High cut:");
        reverb->slider (proc, P::output, "Output gain:");
        add ("Reverb", std::move (reverb));

        // Modulation
        auto mod = std::make_unique<Page> ("Modulation and pitch");
        mod->toggle (proc, P::modulation, "Modulate delay lines");
        mod->slider (proc, P::modrate, "Rate:");
        mod->slider (proc, P::moddepth, "Depth:");
        mod->slider (proc, P::stereomod, "Stereo spread / motion:");
        mod->combo (proc, P::modshape, "Shape:");
        mod->slider (proc, P::shimmer, "Shimmer amount:");
        mod->slider (proc, P::pitch, "Pitch interval:");
        add ("Modulation", std::move (mod));

        // Advanced
        auto adv = std::make_unique<Page> ("Advanced");
        adv->combo (proc, P::freezefade, "Freeze fade:");
        adv->combo (proc, P::tailmode, "Tail on bypass:");
        adv->combo (proc, P::quality, "DSP quality:");
        adv->combo (proc, P::vintagemode, "Vintage colour:");
        adv->slider (proc, P::grain, "Vintage digital grain:");
        adv->custom ("Diagnostics:", std::make_unique<Diagnostics> (proc)).getProperties().set ("rowHeight", 130);
        add ("Advanced", std::move (adv));

        addAndMakeVisible (tabs);
        tabs.setTabBarDepth (44);
        tabs.setOutline (0);
        setSize (980, 620);
        startTimerHz (4);
        timerCallback();
    }

    ~OptionsBody() override { tabs.clearTabs(); }

    void timerCallback() override
    {
        const auto a = proc.getAlgorithm();
        for (auto* pg : pages) pg->updateRelevance (a);
    }

    void resized() override { tabs.setBounds (getLocalBounds().reduced (14, 10)); }

    void applyGeneral()
    {
        proc.defaultAlgorithm = homeBox->getSelectedId() - 1;
        proc.presets.keepMixOnLoad = keepBox->getToggleState();
        const float scale = static_cast<float> (scaleBox->getSelectedId()) * 0.01f;
        proc.saveGlobalSettings();
        if (setScale) setScale (scale);
    }

private:
    void add (const juce::String& name, std::unique_ptr<Page> page)
    {
        pages.add (page.get());
        tabs.addTab (name, XP::C::face, page.release(), true);
    }
    Proc& proc;
    std::function<void (float)> setScale;
    juce::TabbedComponent tabs;
    juce::Array<Page*> pages;
    juce::ComboBox* homeBox = nullptr;
    juce::ComboBox* scaleBox = nullptr;
    juce::ToggleButton* keepBox = nullptr;
};
}

void showInternetOptions (XP::DialogHost& host, Proc& p, std::function<void (float)> setScale, float currentScale)
{
    auto snapshot = std::make_shared<juce::ValueTree> (p.snapshot());
    auto body = std::make_unique<OptionsBody> (p, std::move (setScale), currentScale);
    auto* b = body.get();
    auto w = std::make_unique<XP::DialogWindow> ("Internet Options", std::move (body), juce::StringArray { "OK", "Cancel", "Apply" }, nullptr);
    w->escapeResult = 1;
    w->canClose = [b, &p, snapshot] (int r) {
        if (r == 1) { p.restoreSnapshot (*snapshot); return true; }   // Cancel: undo everything since opening / last Apply
        b->applyGeneral();
        if (! (snapshot->isEquivalentTo (p.snapshot()))) p.recordPage ("Internet Options");
        *snapshot = p.snapshot();
        return r == 0;                                               // Apply keeps the window open
    };
    host.show (std::move (w));
}
}
