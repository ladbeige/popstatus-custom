#pragma once
#include "config.h"

struct FxInputs {
  float progress = 0;    // print progress 0..1
  float heat = 0;        // heat-up progress 0..1 (1 = at temperature)
  bool heating = false;  // printer is currently heating
  float sound = 0;       // mic level 0..1
  uint8_t live = 0;      // what the printer is doing, for effects that follow a print: 0 nothing, 1 heating, 2 printing, 3 done
  bool soundMod = false; // brightness follows sound
  float bass = 0, mid = 0, high = 0; // drums / instruments / cymbals, 0..1 (microphone or a song sent from the music page)
};

void fxBegin();
// Pick what to show. A change starts a short transition (the lightsaber retracts).
void fxSetLook(const Look &look, uint8_t nowLive = 0);
// Three in one: the bar is split in three and each third runs its own look.
void fxSetTriple(const Look *looks);
// Render one frame and push it to the strip.
void fxFrame(const FxInputs &in);
// Copy of what the bar is showing right now (for the live view on the settings page): n * 3 bytes RGB, returns n.
int fxLastFrame(uint8_t *dst);
