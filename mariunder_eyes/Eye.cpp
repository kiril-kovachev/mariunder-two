/***************************************************
 * Eye.cpp
 ****************************************************/

#include "Eye.h"
#include "Face.h"

Eye::Eye(Face& face) : _face(face) {
    this->IsMirrored = false;

    ChainOperators();
    
    // Set short animation interval for inertia transformation (50ms for quick response)
    InertiaTransformation.Animation.Interval = 50;
    InertiaTransformation.Overshoot = 0.0f;  // inertia runs its own physics
    
    Variation1.Animation._t0 = 200;
    Variation1.Animation._t1 = 200;
    Variation1.Animation._t2 = 200;
    Variation1.Animation._t3 = 200;
    Variation1.Animation._t4 = 0;
    Variation1.Animation.Interval = 800;

    Variation2.Animation._t0 = 0;
    Variation2.Animation._t1 = 200;
    Variation2.Animation._t2 = 200;
    Variation2.Animation._t3 = 200;
    Variation2.Animation._t4 = 200;
    Variation2.Animation.Interval = 800;
}

void Eye::ChainOperators() {
    Transition.Output = &Config;
    Transformation.Input = &Config;
    InertiaTransformation.Input = &(Transformation.Output);  // Inertia comes after regular transformation
    Variation1.Input = &(InertiaTransformation.Output);
    Variation2.Input = &(Variation1.Output);
    BlinkTransformation.Input = &(Variation2.Output);
    FinalConfig = &(BlinkTransformation.Output);
}

void Eye::Update() {
    Transition.Update();
    Transformation.Update();
    InertiaTransformation.Update();  // Update inertia transformation
    Variation1.Update();
    Variation2.Update();
    BlinkTransformation.Update();
}

void Eye::Draw() {
    Update();
    // Final face-wide touches (petting squint, music pulse) on a copy of the shape
    Drawn = *FinalConfig;
    _face.ApplyModifiers(Drawn);
    if (_face.SpecialEyes == Face::EYES_DIZZY) {
        EyeDrawer::DrawDizzy(CenterX, CenterY, &Drawn, millis() - _face.SpecialEyesStart, IsMirrored);
    } else {
        EyeDrawer::Draw(CenterX, CenterY, &Drawn);
    }
}

// Convert a preset (written for the right eye, +Y = up) into this eye's screen space:
// flip Y, and mirror X offset and slopes for the left eye
EyeConfig Eye::ToEyeSpace(const EyeConfig& config) const {
    EyeConfig c = config;
    c.OffsetX = IsMirrored ? -config.OffsetX : config.OffsetX;
    c.OffsetY = -config.OffsetY;
    c.Slope_Top = IsMirrored ? config.Slope_Top : -config.Slope_Top;
    c.Slope_Bottom = IsMirrored ? config.Slope_Bottom : -config.Slope_Bottom;
    return c;
}

void Eye::ApplyPreset(const EyeConfig config) {
    // Instant change. (Previously this set Config but left the transition's target alone,
    // so the eye animated straight back to the old shape.)
    Transition.Snap(ToEyeSpace(config));
}

void Eye::TransitionTo(const EyeConfig config) {
    Transition.Begin(ToEyeSpace(config));
}
