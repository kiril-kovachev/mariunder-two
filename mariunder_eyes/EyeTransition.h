/***************************************************
 * EyeTransition.h - Smooth transitions between eye presets
 * Based on esp32-eyes by Luis Llamas and Alastair Aitchison
 ****************************************************/

#ifndef _EYETRANSITION_h
#define _EYETRANSITION_h

#include <Arduino.h>
#include "Animations.h"
#include "EyeConfig.h"

// Morphs the eye's base shape from where it is now to a new preset.
// The starting shape is saved when the transition begins and every frame is blended
// from that snapshot with an eased curve, so the morph is smooth and finishes exactly
// on time (no compounding rounding, no stalls).
class EyeTransition {
public:
    EyeTransition();

    EyeConfig* Output;   // The eye's base config, written every frame
    EyeConfig Start;     // Shape when the current transition began
    EyeConfig Destin;    // Shape being transitioned to

    RampAnimation Animation;

    // Start morphing from the current shape towards destin. Safe to call mid-transition:
    // the new morph starts from wherever the eye is right now.
    void Begin(const EyeConfig& destin);
    // Jump straight to a shape with no animation
    void Snap(const EyeConfig& config);

    void Update();
    void Apply(float t);
};

#endif
