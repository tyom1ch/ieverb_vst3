#pragma once
#include <JuceHeader.h>
#include "DSP/ReverbEngine.h"

// Parameter IDs are part of saved projects and automation: never rename,
// only append new ones.
namespace IRXParams
{
#define IRX_ID(name) inline constexpr const char* name = #name;
IRX_ID (algorithm) IRX_ID (decay) IRX_ID (predelay) IRX_ID (size) IRX_ID (diffusion) IRX_ID (damping)
IRX_ID (width) IRX_ID (mix) IRX_ID (lowcut) IRX_ID (highcut) IRX_ID (early) IRX_ID (late)
IRX_ID (modrate) IRX_ID (moddepth) IRX_ID (feedback) IRX_ID (shimmer) IRX_ID (pitch) IRX_ID (stereomod)
IRX_ID (freeze) IRX_ID (reverse) IRX_ID (quality) IRX_ID (output) IRX_ID (modulation) IRX_ID (shimmeron)
IRX_ID (vintagemode) IRX_ID (modshape) IRX_ID (grain) IRX_ID (tailmode) IRX_ID (freezefade) IRX_ID (bypass)
#undef IRX_ID

// Labels in display order (see displayOrder).
inline juce::StringArray displayNames()
{
    return { "Room", "Hall", "Plate", "Vintage (1998)", "Shimmer", "Ambient", "Infinite", "Experimental" };
}
// Display order (explorer bar, combo) vs engine enum order.
inline constexpr std::array<irx::Algorithm, 8> displayOrder {
    irx::Algorithm::room, irx::Algorithm::hall, irx::Algorithm::plate, irx::Algorithm::vintage,
    irx::Algorithm::shimmer, irx::Algorithm::ambient, irx::Algorithm::infinite, irx::Algorithm::experimental };

inline juce::StringArray engineAlgorithmNames()
{
    juce::StringArray s;
    for (int i = 0; i < irx::numAlgorithms; ++i) s.add (irx::algorithmName (static_cast<irx::Algorithm> (i)));
    return s;
}

inline juce::String secondsText (float v) { return v >= 10.0f ? juce::String (v, 1) + " s" : juce::String (v, 2) + " s"; }
inline juce::String msText (float v)      { return juce::String (juce::roundToInt (v)) + " ms"; }
inline juce::String pctText (float v)     { return juce::String (juce::roundToInt (v)) + " %"; }
inline juce::String hzText (float v)      { return v >= 1000.0f ? juce::String (v / 1000.0f, 1) + " kHz" : juce::String (juce::roundToInt (v)) + " Hz"; }
inline juce::String dbText (float v)      { return v <= -59.9f ? juce::String ("-inf dB") : juce::String (v, 1) + " dB"; }
inline juce::String rateText (float v)    { return juce::String (v, 2) + " Hz"; }
inline juce::String semiText (float v)
{
    const int s = juce::roundToInt (v);
    return (s > 0 ? "+" : "") + juce::String (s) + " st";
}

inline juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    using APF = juce::AudioParameterFloat;
    using APB = juce::AudioParameterBool;
    using APC = juce::AudioParameterChoice;
    using Attr = juce::AudioParameterFloatAttributes;
    const auto attr = [] (juce::String (*fn) (float), const char* label) {
        return Attr().withLabel (label).withStringFromValueFunction ([fn] (float v, int) { return fn (v); });
    };
    const auto range = [] (float lo, float hi, float step, float centre) {
        juce::NormalisableRange<float> r { lo, hi, step };
        if (centre > lo && centre < hi) r.setSkewForCentre (centre);
        return r;
    };

    std::vector<std::unique_ptr<juce::RangedAudioParameter>> p;
    p.push_back (std::make_unique<APC> (juce::ParameterID { algorithm, 1 }, "Algorithm", engineAlgorithmNames(), 1));
    p.push_back (std::make_unique<APF> (juce::ParameterID { decay, 1 }, "Decay", range (0.1f, 60.0f, 0.01f, 3.0f), 4.5f, attr (secondsText, "s")));
    p.push_back (std::make_unique<APF> (juce::ParameterID { predelay, 1 }, "Pre-Delay", range (0.0f, 500.0f, 0.1f, 60.0f), 30.0f, attr (msText, "ms")));
    p.push_back (std::make_unique<APF> (juce::ParameterID { size, 1 }, "Size", range (0.0f, 200.0f, 0.1f, 0.0f), 100.0f, attr (pctText, "%")));
    p.push_back (std::make_unique<APF> (juce::ParameterID { diffusion, 1 }, "Diffusion", range (0.0f, 100.0f, 0.1f, 0.0f), 85.0f, attr (pctText, "%")));
    p.push_back (std::make_unique<APF> (juce::ParameterID { damping, 1 }, "Damping", range (500.0f, 20000.0f, 1.0f, 3200.0f), 6000.0f, attr (hzText, "Hz")));
    p.push_back (std::make_unique<APF> (juce::ParameterID { width, 1 }, "Width", range (0.0f, 200.0f, 0.1f, 0.0f), 120.0f, attr (pctText, "%")));
    p.push_back (std::make_unique<APF> (juce::ParameterID { mix, 1 }, "Mix", range (0.0f, 100.0f, 0.1f, 0.0f), 50.0f, attr (pctText, "%")));
    p.push_back (std::make_unique<APF> (juce::ParameterID { lowcut, 1 }, "Low Cut", range (20.0f, 1000.0f, 1.0f, 150.0f), 20.0f, attr (hzText, "Hz")));
    p.push_back (std::make_unique<APF> (juce::ParameterID { highcut, 1 }, "High Cut", range (1000.0f, 20000.0f, 1.0f, 6000.0f), 20000.0f, attr (hzText, "Hz")));
    p.push_back (std::make_unique<APF> (juce::ParameterID { early, 1 }, "Early Reflections", range (-60.0f, 6.0f, 0.1f, 0.0f), 0.0f, attr (dbText, "dB")));
    p.push_back (std::make_unique<APF> (juce::ParameterID { late, 1 }, "Late Reflections", range (-60.0f, 6.0f, 0.1f, 0.0f), 0.0f, attr (dbText, "dB")));
    p.push_back (std::make_unique<APF> (juce::ParameterID { modrate, 1 }, "Modulation Rate", range (0.05f, 5.0f, 0.01f, 0.8f), 0.6f, attr (rateText, "Hz")));
    p.push_back (std::make_unique<APF> (juce::ParameterID { moddepth, 1 }, "Modulation Depth", range (0.0f, 100.0f, 0.1f, 0.0f), 35.0f, attr (pctText, "%")));
    p.push_back (std::make_unique<APF> (juce::ParameterID { feedback, 1 }, "Feedback", range (0.0f, 100.0f, 0.1f, 0.0f), 40.0f, attr (pctText, "%")));
    p.push_back (std::make_unique<APF> (juce::ParameterID { shimmer, 1 }, "Shimmer Amount", range (0.0f, 100.0f, 0.1f, 0.0f), 50.0f, attr (pctText, "%")));
    p.push_back (std::make_unique<APF> (juce::ParameterID { pitch, 1 }, "Pitch Interval", range (-24.0f, 24.0f, 1.0f, 0.0f), 12.0f, attr (semiText, "st")));
    p.push_back (std::make_unique<APF> (juce::ParameterID { stereomod, 1 }, "Stereo Modulation", range (0.0f, 100.0f, 0.1f, 0.0f), 30.0f, attr (pctText, "%")));
    p.push_back (std::make_unique<APB> (juce::ParameterID { freeze, 1 }, "Freeze", false));
    p.push_back (std::make_unique<APB> (juce::ParameterID { reverse, 1 }, "Reverse", false));
    p.push_back (std::make_unique<APC> (juce::ParameterID { quality, 1 }, "Quality", juce::StringArray { "Low", "Medium", "High" }, 2));
    p.push_back (std::make_unique<APF> (juce::ParameterID { output, 1 }, "Output Gain", range (-24.0f, 12.0f, 0.1f, 0.0f), 0.0f, attr (dbText, "dB")));
    p.push_back (std::make_unique<APB> (juce::ParameterID { modulation, 1 }, "Modulation", true));
    p.push_back (std::make_unique<APB> (juce::ParameterID { shimmeron, 1 }, "Shimmer", false));
    p.push_back (std::make_unique<APC> (juce::ParameterID { vintagemode, 1 }, "Vintage Colour", juce::StringArray { "1970s", "1980s", "1990s", "Modern" }, 1));
    p.push_back (std::make_unique<APC> (juce::ParameterID { modshape, 1 }, "Modulation Shape", juce::StringArray { "Sine", "Triangle", "Random" }, 0));
    p.push_back (std::make_unique<APF> (juce::ParameterID { grain, 1 }, "Digital Grain", range (0.0f, 100.0f, 0.1f, 0.0f), 30.0f, attr (pctText, "%")));
    p.push_back (std::make_unique<APC> (juce::ParameterID { tailmode, 1 }, "Bypass Tail", juce::StringArray { "Keep tail (spillover)", "Cut tail" }, 0));
    p.push_back (std::make_unique<APC> (juce::ParameterID { freezefade, 1 }, "Freeze Fade", juce::StringArray { "Fast (50 ms)", "Smooth (250 ms)", "Slow (1 s)" }, 1));
    p.push_back (std::make_unique<APB> (juce::ParameterID { bypass, 1 }, "Bypass", false));
    return { p.begin(), p.end() };
}

// Which parameters mean something for an algorithm (others are disabled in the UI with a tooltip).
inline bool isRelevant (irx::Algorithm a, const juce::String& id)
{
    using A = irx::Algorithm;
    if (id == feedback) return a == A::shimmer || a == A::ambient || a == A::experimental
                            || a == A::hall || a == A::infinite; // hall/infinite: pitch feedback when Shimmer is on
    if (id == shimmeron) return a == A::hall || a == A::infinite || a == A::ambient;  // shimmer engine always shimmers
    if (id == shimmer) return a == A::shimmer || a == A::hall || a == A::infinite || a == A::ambient;
    if (id == pitch) return a == A::shimmer || a == A::hall || a == A::infinite || a == A::ambient || a == A::experimental;
    if (id == stereomod) return a == A::infinite || a == A::ambient || a == A::experimental;
    if (id == grain || id == vintagemode) return a == A::vintage;
    return true;
}

inline juce::String irrelevantReason (irx::Algorithm a, const juce::String& id)
{
    juce::ignoreUnused (a);
    if (id == grain || id == vintagemode) return "Only used by the Vintage algorithm.";
    if (id == stereomod) return "Stereo modulation applies to Infinite, Ambient and Experimental.";
    if (id == feedback) return "Feedback drives echoes / pitch feedback; Room, Plate and Vintage have none.";
    if (id == shimmeron) return "Shimmer can be added to Hall, Infinite and Ambient; the Shimmer algorithm always shimmers.";
    return "Not used by this algorithm.";
}
}
