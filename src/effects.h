#pragma once
#include "config.h"

struct FxInputs {
  float progress = 0;    // print progress 0..1
  float heat = 0;        // heat-up progress 0..1 (1 = at temperature)
  bool heating = false;  // printer is currently heating
  float sound = 0;       // mic level 0..1
  bool soundMod = false; // brightness follows sound
};

void fxBegin();
// Pick what to show. A change starts a short transition (the lightsaber retracts).
void fxSetLook(const Look &look);
// Render one frame and push it to the strip.
void fxFrame(const FxInputs &in);
