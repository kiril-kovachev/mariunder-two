/***************************************************
 * EyeTransformation.h - Eye movement transformations (look around)
 * Based on esp32-eyes by Luis Llamas and Alastair Aitchison
 ****************************************************/

#ifndef _EYETRANSFORMATION_h
#define _EYETRANSFORMATION_h

#include <Arduino.h>
#include "Animations.h"
#include "EyeConfig.h"

struct Transformation {
    float MoveX = 0.0;
    float MoveY = 0.0;
    float ScaleX = 1.0;
    float ScaleY = 1.0;
};

class EyeTransformation {
public:
    EyeTransformation();

    EyeConfig* Input;
    EyeConfig Output;

    Transformation Origin;
    Transformation Current;
    Transformation Destin;

    RampAnimation Animation;

    // Springiness of movements: 0 = plain ease-out, ~1.7 = ~10% overshoot then settle
    float Overshoot = 1.7f;

    void Update();
    void Apply();
    void SetDestin(Transformation transformation);
};

#endif
