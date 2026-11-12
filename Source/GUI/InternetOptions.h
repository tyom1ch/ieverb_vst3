#pragma once
#include "Dialogs.h"

class InternetReverbExplorerProcessor;

// Tools > Internet Options: tabbed XP dialog (General / Reverb / Modulation /
// Advanced). Controls edit the real parameters live; Cancel restores the
// snapshot taken when the window opened, Apply commits (new history page),
// OK commits and closes.
namespace IRXDialogs
{
void showInternetOptions (XP::DialogHost&, InternetReverbExplorerProcessor&, std::function<void (float)> setScale, float currentScale);
}
