#pragma once
#include <vector>

// Built-in presets in real parameter units. Fields not listed in a preset
// keep the defaults below (designated initialisers, declaration order).
namespace IRXPresets
{
enum Alg { Room = 0, Hall, Plate, Vintage, Shimmer, Infinite, Ambient, Experimental };

struct Factory
{
    const char* name = "";
    const char* category = "";
    const char* tags = "";
    int algorithm = Hall;
    float decay = 2.5f, predelay = 20.0f, size = 100.0f, diffusion = 80.0f, damping = 7000.0f, width = 100.0f, mix = 35.0f;
    float lowcut = 20.0f, highcut = 20000.0f, early = 0.0f, late = 0.0f;
    float modrate = 0.6f, moddepth = 35.0f, feedback = 40.0f, shimmer = 50.0f, pitch = 12.0f, stereomod = 30.0f;
    bool modulation = true, shimmeron = false, reverse = false;
    int vintagemode = 1, modshape = 0;
    float grain = 30.0f;
};

const std::vector<Factory>& factory();
const char* const* categories(); // nullptr-terminated, display order
}
