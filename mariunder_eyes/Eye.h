/***************************************************
 * Eye.h - Single eye with transformation pipeline
 * Based on esp32-eyes by Luis Llamas and Alastair Aitchison
 ****************************************************/

#ifndef EYE_H
#define EYE_H

#include <Arduino.h>
#include "EyeConfig.h"
#include "EyeDrawer.h"
#include "EyeTransition.h"
#include "EyeTransformation.h"
#include "EyeVariation.h"
#include "EyeBlink.h"

// Forward declaration
class Face;

// Represents a single eye with transformation pipeline
class Eye {
protected:
    Face& _face;

    void Update();
    void ChainOperators();
    EyeConfig ToEyeSpace(const EyeConfig& config) const;

public:
    Eye(Face& face);

    uint16_t CenterX;
    uint16_t CenterY;
    bool IsMirrored = false;

    EyeConfig Config;
    EyeConfig* FinalConfig;
    EyeConfig Drawn;        // FinalConfig plus face-wide modifiers, as last drawn

    EyeTransition Transition;
    EyeTransformation Transformation;
    EyeTransformation InertiaTransformation;  // Separate transformation for inertia effects
    EyeVariation Variation1;
    EyeVariation Variation2;
    EyeBlink BlinkTransformation;

    void ApplyPreset(const EyeConfig preset);
    void TransitionTo(const EyeConfig preset);
    void Draw();
};

#endif // EYE_H
